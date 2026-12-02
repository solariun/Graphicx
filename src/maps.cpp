// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   src/maps.cpp
//
//  What this file does
//  -------------------
//  MapView (maps.h): an equirectangular map in braille dots with lines,
//  markers, trails, range rings, a grid and a scale; pan and zoom by mouse
//  and keys.
//
//      MapView map;
//      map.setLines(coast).setCenter(52.3, 4.76).setSpanKm(300);
//      map.markers.push_back(MapView::Marker(52.5, 4.9, "KLM1023"));
//
//  How it fits in
//  --------------
//  A Widget (widgets.h) drawn through a DotCanvas (ui.h) and the Painter.
//
//  Contributing
//  ------------
//  Keep draw() bounded by what is in view: lines outside the view are
//  skipped by their boxes, segments are clipped before they are rastered
//  (a segment millions of dots long at a close zoom must cost nothing),
//  and points closer than a dot to the last one drawn are skipped.
// ============================================================================
#include "graphicx/maps.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>

namespace gfx {
namespace ui {

namespace {

const double kKmPerDegLat = 110.574;
const double kKmPerDegLon = 111.320;
const double kPi = 3.14159265358979323846;

double wrapLon(double d) {
    if (!std::isfinite(d)) return 0;
    d = std::fmod(d + 180.0, 360.0);
    if (d < 0) d += 360.0;
    return d - 180.0;
}

// Cohen-Sutherland clipping of a segment to [x0, x1] x [y0, y1].
int outCode(double x, double y, double x0, double y0, double x1, double y1) {
    int c = 0;
    if (x < x0) c |= 1;
    else if (x > x1) c |= 2;
    if (y < y0) c |= 4;
    else if (y > y1) c |= 8;
    return c;
}

bool clip(double& ax, double& ay, double& bx, double& by, double x0, double y0, double x1, double y1) {
    int ca = outCode(ax, ay, x0, y0, x1, y1), cb = outCode(bx, by, x0, y0, x1, y1);
    for (int guard = 0; guard < 8; ++guard) {
        if (!(ca | cb)) return true;
        if (ca & cb) return false;
        const int c = ca ? ca : cb;
        double x = 0, y = 0;
        if (c & 8) {
            x = ax + (bx - ax) * (y1 - ay) / (by - ay);
            y = y1;
        } else if (c & 4) {
            x = ax + (bx - ax) * (y0 - ay) / (by - ay);
            y = y0;
        } else if (c & 2) {
            y = ay + (by - ay) * (x1 - ax) / (bx - ax);
            x = x1;
        } else {
            y = ay + (by - ay) * (x0 - ax) / (bx - ax);
            x = x0;
        }
        if (c == ca) {
            ax = x;
            ay = y;
            ca = outCode(ax, ay, x0, y0, x1, y1);
        } else {
            bx = x;
            by = y;
            cb = outCode(bx, by, x0, y0, x1, y1);
        }
    }
    return !(ca | cb);
}

// 1, 2 or 5 times a power of ten, the nearest at or below v.
double niceStep(double v) {
    if (!(v > 0)) return 1;
    const double p = std::pow(10.0, std::floor(std::log10(v)));
    const double m = v / p;
    return (m >= 5 ? 5 : m >= 2 ? 2 : 1) * p;
}

std::string kmText(double km) {
    char b[32];
    if (km >= 1) std::snprintf(b, sizeof b, "%g km", km);
    else std::snprintf(b, sizeof b, "%g m", km * 1000);
    return b;
}

const char* const kArrows[8] = {"\xe2\x86\x91", "\xe2\x86\x97", "\xe2\x86\x92", "\xe2\x86\x98",
                                "\xe2\x86\x93", "\xe2\x86\x99", "\xe2\x86\x90", "\xe2\x86\x96"};  // ↑ ↗ → ↘ ↓ ↙ ← ↖

}  // namespace

MapView::Marker::Marker()
    : lat(0), lon(0), heading(std::numeric_limits<double>::quiet_NaN()), color(rgb(0, 0, 0)), useColor(false), highlight(false) {}

MapView::Marker::Marker(double latitude, double longitude, const std::string& text)
    : lat(latitude), lon(longitude), heading(std::numeric_limits<double>::quiet_NaN()), label(text), color(rgb(0, 0, 0)), useColor(false),
      highlight(false) {}

MapView::MapView()
    : selected(-1),
      homeLat(std::numeric_limits<double>::quiet_NaN()),
      homeLon(std::numeric_limits<double>::quiet_NaN()),
      ringKm(0),
      showLabels(true),
      showTrails(true),
      showGrid(true),
      centerLat_(0),
      centerLon_(0),
      spanKm_(20000),
      dragging_(false),
      dragX_(0),
      dragY_(0),
      width_(0),
      height_(0) {}

MapView& MapView::setLines(const std::vector<Line>& lines) {
    lines_ = lines;
    boxes_.assign(lines_.size(), Box());
    for (std::size_t i = 0; i < lines_.size(); ++i) {
        Box& b = boxes_[i];
        b.latMin = b.lonMin = 1e9;
        b.latMax = b.lonMax = -1e9;
        const std::vector<Point>& pts = lines_[i].points;
        for (std::size_t k = 0; k < pts.size(); ++k) {
            if (!std::isfinite(pts[k].lat) || !std::isfinite(pts[k].lon)) continue;
            b.latMin = std::min(b.latMin, pts[k].lat);
            b.latMax = std::max(b.latMax, pts[k].lat);
            b.lonMin = std::min(b.lonMin, pts[k].lon);
            b.lonMax = std::max(b.lonMax, pts[k].lon);
        }
    }
    return *this;
}

MapView& MapView::setCenter(double lat, double lon) {
    if (std::isfinite(lat)) centerLat_ = std::max(-85.0, std::min(85.0, lat));
    if (std::isfinite(lon)) centerLon_ = wrapLon(lon);
    return *this;
}

MapView& MapView::setSpanKm(double km) {
    if (std::isfinite(km)) spanKm_ = std::max(0.5, std::min(40000.0, km));
    return *this;
}

MapView& MapView::setHome(double lat, double lon) {
    homeLat = lat;
    homeLon = lon;
    return *this;
}

double MapView::kmPerDot() const {
    const int h = std::max(1, bounds.height) * 4;
    return spanKm_ / h;
}

void MapView::project(double lat, double lon, double& x, double& y) const {
    const double k = kmPerDot();
    const double c = std::max(0.01, std::cos(centerLat_ * kPi / 180));
    const double xk = wrapLon(lon - centerLon_) * c * kKmPerDegLon, yk = (lat - centerLat_) * kKmPerDegLat;
    x = std::max(1, bounds.width) * 2 / 2.0 + xk / k;
    y = std::max(1, bounds.height) * 4 / 2.0 - yk / k;
}

bool MapView::cellOf(double lat, double lon, double& x, double& y) const {
    if (!std::isfinite(lat) || !std::isfinite(lon)) return false;
    double dx, dy;
    project(lat, lon, dx, dy);
    x = dx / 2;
    y = dy / 4;
    return x >= 0 && y >= 0 && x < bounds.width && y < bounds.height;
}

void MapView::placeAt(double x, double y, double& lat, double& lon) const {
    const double k = kmPerDot();
    const double c = std::max(0.01, std::cos(centerLat_ * kPi / 180));
    const double xk = (x * 2 - std::max(1, bounds.width)) * k, yk = (std::max(1, bounds.height) * 2 - y * 4) * k;
    lat = centerLat_ + yk / kKmPerDegLat;
    lon = wrapLon(centerLon_ + xk / (c * kKmPerDegLon));
}

void MapView::pan(int dx, int dy) {
    const double k = kmPerDot();
    const double c = std::max(0.01, std::cos(centerLat_ * kPi / 180));
    setCenter(centerLat_ - dy * 4 * k / kKmPerDegLat, centerLon_ + dx * 2 * k / (c * kKmPerDegLon));
}

void MapView::zoom(double factor, int x, int y) {
    if (!(factor > 0) || !std::isfinite(factor)) return;
    if (x < 0 || y < 0 || x >= bounds.width || y >= bounds.height) {
        setSpanKm(spanKm_ / factor);
        return;
    }
    double lat, lon;
    placeAt(x + 0.5, y + 0.5, lat, lon);
    setSpanKm(spanKm_ / factor);
    // move the centre so that place is under the cell again (a few rounds:
    // the longitude scale follows the centre's latitude)
    for (int round = 0; round < 4; ++round) {
        double nx, ny;
        project(lat, lon, nx, ny);
        const double k = kmPerDot();
        const double c = std::max(0.01, std::cos(centerLat_ * kPi / 180));
        const double ddx = nx - (x + 0.5) * 2, ddy = ny - (y + 0.5) * 4;
        setCenter(centerLat_ - ddy * k / kKmPerDegLat, centerLon_ + ddx * k / (c * kKmPerDegLon));
    }
}

int MapView::markerAt(int x, int y) const {
    int best = -1;
    double bestD = 2.5 * 2.5;
    for (std::size_t i = 0; i < markers.size(); ++i) {
        double cx, cy;
        if (!cellOf(markers[i].lat, markers[i].lon, cx, cy)) continue;
        const double dx = std::floor(cx) - x, dy = (std::floor(cy) - y) * 2;  // (a cell is about twice as tall)
        const double d = dx * dx + dy * dy;
        if (d <= bestD) {
            bestD = d;
            best = static_cast<int>(i);
        }
    }
    return best;
}

Extent MapView::preferredSize(int availableWidth, int availableHeight) const { return extent(availableWidth, availableHeight); }

void MapView::draw(Painter& p, const Theme& t, bool focused) {
    (void)focused;
    const int W = p.width(), H = p.height();
    width_ = W;
    height_ = H;
    if (W < 2 || H < 2) return;
    const int dw = W * 2, dh = H * 4;
    const double k = kmPerDot();
    DotCanvas dots(W, H);
    const Rgb coast = t.dim, border = lerp(t.background, t.dim, 0.55), water = lerp(t.background, lerp(t.dim, t.accent, 0.35), 0.75),
              faint = lerp(t.background, t.dim, 0.3);
    const double c = std::max(0.01, std::cos(centerLat_ * kPi / 180));
    const double latHalf = dh / 2.0 * k / kKmPerDegLat * 1.05 + 0.01, lonHalf = dw / 2.0 * k / (c * kKmPerDegLon) * 1.05 + 0.01;
    const double worldDots = 360.0 * c * kKmPerDegLon / k;  // (a jump wider than half of this wraps round)

    // the grid: dotted meridians and parallels on wide views
    if (showGrid && spanKm_ > 2000) {
        const double step = spanKm_ > 8000 ? 30 : 10;
        for (double lon = -180; lon < 180; lon += step)
            for (double lat = -80; lat <= 80; lat += 0.5) {
                double x, y;
                project(lat, lon, x, y);
                if (static_cast<long>(std::floor(lat * 2)) % 3 == 0) dots.set(static_cast<int>(std::floor(x)), static_cast<int>(std::floor(y)), faint);
            }
        for (double lat = -60; lat <= 60; lat += step)
            for (double lon = -180; lon < 180; lon += 0.5) {
                double x, y;
                project(lat, lon, x, y);
                if (static_cast<long>(std::floor(lon * 2)) % 3 == 0) dots.set(static_cast<int>(std::floor(x)), static_cast<int>(std::floor(y)), faint);
            }
    }

    // the lines in view
    for (std::size_t i = 0; i < lines_.size(); ++i) {
        const Box& b = boxes_[i];
        if (b.latMax < centerLat_ - latHalf || b.latMin > centerLat_ + latHalf) continue;
        if (lonHalf < 180) {
            bool any = false;
            for (int s = -1; s <= 1 && !any; ++s)
                any = b.lonMax + 360.0 * s >= centerLon_ - lonHalf && b.lonMin + 360.0 * s <= centerLon_ + lonHalf;
            if (!any) continue;
        }
        const Line& ln = lines_[i];
        const Rgb col = ln.useColor ? ln.color
                        : ln.style == LineStyle::Border ? border
                        : ln.style == LineStyle::Water  ? water
                        : ln.style == LineStyle::Route  ? t.accent
                                                        : coast;
        double lx = 0, ly = 0;
        bool have = false;
        for (std::size_t q = 0; q < ln.points.size(); ++q) {
            double x, y;
            if (!std::isfinite(ln.points[q].lat) || !std::isfinite(ln.points[q].lon)) {
                have = false;
                continue;
            }
            project(ln.points[q].lat, ln.points[q].lon, x, y);
            if (!have) {
                lx = x;
                ly = y;
                have = true;
                if (ln.points.size() == 1) dots.set(static_cast<int>(std::floor(x)), static_cast<int>(std::floor(y)), col);
                continue;
            }
            if (std::fabs(x - lx) < 1 && std::fabs(y - ly) < 1 && q + 1 < ln.points.size()) continue;  // (less than a dot)
            if (std::fabs(x - lx) > worldDots / 2) {  // (round the back of the world)
                lx = x;
                ly = y;
                continue;
            }
            double ax = lx, ay = ly, bx = x, by = y;
            if (clip(ax, ay, bx, by, -1, -1, dw, dh))
                dots.line(static_cast<int>(std::floor(ax)), static_cast<int>(std::floor(ay)), static_cast<int>(std::floor(bx)),
                          static_cast<int>(std::floor(by)), col);
            lx = x;
            ly = y;
        }
    }

    // range rings around home
    const bool home = std::isfinite(homeLat) && std::isfinite(homeLon);
    double ring = ringKm;
    if (ring < 0) ring = niceStep(spanKm_ / 2 / 3);
    std::vector<std::pair<double, double> > ringLabels;  // (radius km, cell y of its top)
    if (home && ring > 0) {
        const Rgb rc = lerp(t.background, t.dim, 0.4);  // (fainter than any line: the land stays readable)
        double hx, hy;
        project(homeLat, homeLon, hx, hy);
        const double maxR = std::sqrt(static_cast<double>(dw) * dw + static_cast<double>(dh) * dh) * k + std::sqrt((hx - dw / 2.0) * (hx - dw / 2.0) + (hy - dh / 2.0) * (hy - dh / 2.0)) * k;
        for (int n = 1; n <= 8 && n * ring <= maxR; ++n) {
            const double rDots = n * ring / k;
            const int steps = std::max(48, std::min(8000, static_cast<int>(rDots * 2 * kPi)));
            for (int s = 0; s < steps; ++s) {
                if (s % 4) continue;  // dotted, one dot in four
                const double a = 2 * kPi * s / steps;
                dots.set(static_cast<int>(std::floor(hx + rDots * std::sin(a))), static_cast<int>(std::floor(hy - rDots * std::cos(a))), rc);
            }
            ringLabels.push_back(std::make_pair(n * ring, (hy - rDots) / 4));
        }
    }

    // trails
    if (showTrails) {
        for (std::size_t i = 0; i < markers.size(); ++i) {
            const Marker& m = markers[i];
            if (m.trail.empty()) continue;
            const Rgb base = m.highlight ? t.bad : m.useColor ? m.color : t.accent;
            const Rgb col = static_cast<int>(i) == selected ? base : lerp(t.background, base, 0.55);
            double lx = 0, ly = 0;
            bool have = false;
            for (std::size_t q = 0; q <= m.trail.size(); ++q) {
                const double la = q < m.trail.size() ? m.trail[q].lat : m.lat, lo = q < m.trail.size() ? m.trail[q].lon : m.lon;
                if (!std::isfinite(la) || !std::isfinite(lo)) continue;
                double x, y;
                project(la, lo, x, y);
                if (have && std::fabs(x - lx) < worldDots / 2) {
                    double ax = lx, ay = ly, bx = x, by = y;
                    if (clip(ax, ay, bx, by, -1, -1, dw, dh))
                        dots.line(static_cast<int>(std::floor(ax)), static_cast<int>(std::floor(ay)), static_cast<int>(std::floor(bx)),
                                  static_cast<int>(std::floor(by)), col);
                }
                lx = x;
                ly = y;
                have = true;
            }
        }
    }
    dots.paint(p, 0, 0);

    // text on top: ring distances, home, markers, labels
    std::vector<unsigned char> used(static_cast<std::size_t>(W * H), 0);
    struct Mark {
        static void use(std::vector<unsigned char>& u, int W, int H, int x, int y, int n) {
            for (int i = 0; i < n; ++i)
                if (x + i >= 0 && x + i < W && y >= 0 && y < H) u[static_cast<std::size_t>(y * W + x + i)] = 1;
        }
        static bool free(const std::vector<unsigned char>& u, int W, int H, int x, int y, int n) {
            if (y < 0 || y >= H || x < 0 || x + n > W) return false;
            for (int i = 0; i < n; ++i)
                if (u[static_cast<std::size_t>(y * W + x + i)]) return false;
            return true;
        }
    };
    if (home) {
        double hx, hy;
        if (cellOf(homeLat, homeLon, hx, hy)) {
            p.put(static_cast<int>(hx), static_cast<int>(hy), '+', t.text, Bold);
            Mark::use(used, W, H, static_cast<int>(hx), static_cast<int>(hy), 1);
            double cx = hx;
            for (std::size_t i = 0; i < ringLabels.size(); ++i) {
                const std::string s = kmText(ringLabels[i].first);
                const int x = static_cast<int>(cx) + 1, y = static_cast<int>(std::floor(ringLabels[i].second));
                if (Mark::free(used, W, H, x, y, static_cast<int>(s.size()))) {
                    p.text(x, y, s, lerp(t.background, t.dim, 0.8));
                    Mark::use(used, W, H, x, y, static_cast<int>(s.size()));
                }
            }
        }
    }
    // markers: the selected one last (on top)
    std::vector<std::size_t> order;
    for (std::size_t i = 0; i < markers.size(); ++i)
        if (static_cast<int>(i) != selected) order.push_back(i);
    if (selected >= 0 && selected < static_cast<int>(markers.size())) order.push_back(static_cast<std::size_t>(selected));
    for (std::size_t o = 0; o < order.size(); ++o) {
        const std::size_t i = order[o];
        const Marker& m = markers[i];
        double cx, cy;
        if (!cellOf(m.lat, m.lon, cx, cy)) continue;
        const int x = static_cast<int>(cx), y = static_cast<int>(cy);
        const bool sel = static_cast<int>(i) == selected;
        const Rgb col = m.highlight ? t.bad : m.useColor ? m.color : t.accent;
        std::string glyph = "\xe2\x80\xa2";  // •
        if (std::isfinite(m.heading)) {
            double h = std::fmod(m.heading, 360.0);
            if (h < 0) h += 360;
            glyph = kArrows[static_cast<int>(std::floor((h + 22.5) / 45.0)) % 8];
        }
        p.text(x, y, glyph, sel ? t.accentText : col, sel ? t.focus : t.background, Bold);
        Mark::use(used, W, H, x, y, 1);
        if (!showLabels && !sel) continue;
        if (!m.label.empty()) {
            const int n = static_cast<int>(std::min<std::size_t>(m.label.size(), 24));
            const std::string label = m.label.substr(0, static_cast<std::size_t>(n));
            int lx = x + 2;
            if (lx + n > W) lx = x - 1 - n;
            if (sel || Mark::free(used, W, H, lx, y, n)) {
                p.text(lx, y, label, sel ? t.text : col, (m.highlight || sel) ? Bold : Plain);
                Mark::use(used, W, H, lx, y, n);
                if (!m.detail.empty()) {
                    const int nd = static_cast<int>(std::min<std::size_t>(m.detail.size(), 24));
                    if (sel || Mark::free(used, W, H, lx, y + 1, nd)) {
                        p.text(lx, y + 1, m.detail.substr(0, static_cast<std::size_t>(nd)), lerp(t.background, sel ? t.text : col, 0.75));
                        Mark::use(used, W, H, lx, y + 1, nd);
                    }
                }
            }
        }
    }
    // the scale, bottom-left: a bar about 10 cells long
    {
        const double cellKm = k * 2;
        const double km = niceStep(cellKm * 10);
        const int n = std::max(2, static_cast<int>(std::floor(km / cellKm + 0.5)));
        if (n + 2 < W && H >= 2) {
            std::string bar = "\xe2\x94\x9c";  // ├
            for (int i = 0; i < n - 2; ++i) bar += "\xe2\x94\x80";  // ─
            bar += "\xe2\x94\xa4 ";  // ┤
            bar += kmText(km);
            p.text(0, H - 1, bar, t.dim);
        }
    }
    if (!title.empty()) p.text(0, 0, title, t.text, Bold);
}

bool MapView::handle(const Event& e) {
    using terminal::MouseAction;
    using terminal::MouseButton;
    if (e.type == terminal::EventType::Mouse) {
        if (e.button == MouseButton::WheelUp || e.button == MouseButton::WheelDown) {
            zoom(e.button == MouseButton::WheelUp ? 1.25 : 0.8, e.x, e.y);
            if (onViewChange) onViewChange();
            return true;
        }
        if (e.button == MouseButton::Left && e.action == MouseAction::Press) {
            const int i = markerAt(e.x, e.y);
            dragging_ = true;
            dragX_ = e.x;
            dragY_ = e.y;
            if (i >= 0) {
                selected = i;
                std::function<void(int)> cb = onSelect;  // (a copy: the callback may change the markers)
                if (cb) cb(i);
            }
            return true;
        }
        if (e.action == MouseAction::Drag && dragging_) {
            if (e.x != dragX_ || e.y != dragY_) {
                pan(dragX_ - e.x, dragY_ - e.y);
                dragX_ = e.x;
                dragY_ = e.y;
                if (onViewChange) onViewChange();
            }
            return true;
        }
        if (e.action == MouseAction::Release) {
            const bool was = dragging_;
            dragging_ = false;
            return was;
        }
        return false;
    }
    if (e.type != terminal::EventType::Key) return false;
    const int step = std::max(1, bounds.width / 8), vstep = std::max(1, bounds.height / 6);
    bool used = true;
    if (e.isKey(terminal::KeyLeft)) pan(-step, 0);
    else if (e.isKey(terminal::KeyRight)) pan(step, 0);
    else if (e.isKey(terminal::KeyUp)) pan(0, -vstep);
    else if (e.isKey(terminal::KeyDown)) pan(0, vstep);
    else if (e.isChar('+') || e.isChar('=')) zoom(1.5);
    else if (e.isChar('-') || e.isChar('_')) zoom(1 / 1.5);
    else if (e.isKey(terminal::KeyHome) && std::isfinite(homeLat) && std::isfinite(homeLon)) setCenter(homeLat, homeLon);
    else used = false;
    if (used && onViewChange) onViewChange();
    return used;
}

}  // namespace ui
}  // namespace gfx
