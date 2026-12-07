// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   src/charts.cpp
//
//  What this file does
//  -------------------
//  The chart widgets of charts.h: Heatmap (values -> colormap, two data
//  rows per cell with half blocks, labels, colour scale, hover / click with
//  the data cell) and Gauge (a braille-dot dial with zones, needle or
//  filled arc, value and label text).
//
//      gfx::ui::Gauge g;
//      g.setRange(0, 100).setZones(70, 90).setLabel("CPU").setUnits("%");
//      g.setValue(42);
//
//  How it fits in
//  --------------
//  Heatmap builds a small Image (one pixel per data value) and lets
//  Painter::image (ui.cpp) turn it into half blocks, so the stretching rule
//  is the Painter's: pixel p of n shows source value floor(p * values / n).
//  cellAt() uses the same rule, so clicks match what is drawn.  Gauge draws
//  on a DotCanvas (ui.h) and writes its text over it.
//
//  Contributing
//  ------------
//  Angles in Gauge are mathematical (0 = right, counter-clockwise, y up);
//  the dot canvas has y down, hence the minus signs.  Keep draw() free of
//  big allocations: it runs every frame.
// ============================================================================
#include "graphicx/charts.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>

namespace gfx {
namespace ui {

namespace {

const double kPi = 3.14159265358979323846;

double nanValue() { return std::numeric_limits<double>::quiet_NaN(); }

std::string formatNumber(double v) {
    char buf[48];
    std::snprintf(buf, sizeof(buf), "%.4g", v);
    return buf;
}

}  // namespace

// ----------------------------------------------------------------- Heatmap --

Heatmap::Heatmap()
    : low(0),
      high(0),
      useThemeMap(true),
      map(Colormap::Classic),
      showScale(false),
      cellWidth(0),
      columns_(0),
      rows_(0),
      hoverColumn_(-1),
      hoverRow_(-1) {}

Heatmap& Heatmap::setData(int columns, int rows, const std::vector<double>& values) {
    columns_ = std::max(0, columns);
    rows_ = std::max(0, rows);
    const size_t n = static_cast<size_t>(columns_) * static_cast<size_t>(rows_);
    values_.assign(n, nanValue());
    for (size_t i = 0; i < n && i < values.size(); ++i) values_[i] = values[i];
    return *this;
}

Heatmap& Heatmap::resizeData(int columns, int rows) {
    columns = std::max(0, columns);
    rows = std::max(0, rows);
    std::vector<double> next(static_cast<size_t>(columns) * static_cast<size_t>(rows), nanValue());
    for (int r = 0; r < std::min(rows, rows_); ++r)
        for (int c = 0; c < std::min(columns, columns_); ++c)
            next[static_cast<size_t>(r) * columns + c] = values_[static_cast<size_t>(r) * columns_ + c];
    values_.swap(next);
    columns_ = columns;
    rows_ = rows;
    return *this;
}

Heatmap& Heatmap::setValue(int column, int row, double v) {
    if (column >= 0 && row >= 0 && column < columns_ && row < rows_)
        values_[static_cast<size_t>(row) * columns_ + column] = v;
    return *this;
}

double Heatmap::value(int column, int row) const {
    if (column < 0 || row < 0 || column >= columns_ || row >= rows_) return nanValue();
    return values_[static_cast<size_t>(row) * columns_ + column];
}

void Heatmap::range(double& lo, double& hi) const {
    lo = low;
    hi = high;
    if (lo == hi) {
        bool any = false;
        for (size_t i = 0; i < values_.size(); ++i) {
            double v = values_[i];
            if (std::isnan(v)) continue;
            if (!any) lo = hi = v;
            lo = std::min(lo, v);
            hi = std::max(hi, v);
            any = true;
        }
    }
    if (lo > hi) std::swap(lo, hi);
    if (!(hi > lo)) hi = lo + 1;
}

Rgb Heatmap::colorOf(double v, const Theme& theme) const {
    if (std::isnan(v)) return theme.panel;
    double lo, hi;
    range(lo, hi);
    return colormap(useThemeMap ? theme.colormap : map, (v - lo) / (hi - lo));
}

int Heatmap::labelWidth() const {
    if (rowLabels.empty()) return 0;
    int w = 0;
    for (size_t i = 0; i < rowLabels.size(); ++i) w = std::max(w, columns(rowLabels[i]));
    return w + 1;
}

int Heatmap::extraRows() const { return (columnLabels.empty() ? 0 : 1) + (showScale ? 1 : 0); }

Rect Heatmap::gridArea() const {
    const int lw = std::min(labelWidth(), bounds.width);
    int w = bounds.width - lw;
    if (cellWidth > 0) w = std::min(w, columns_ * cellWidth);
    return rect(lw, 0, std::max(0, w), std::max(0, bounds.height - extraRows()));
}

Extent Heatmap::preferredSize(int, int) const {
    const int per = cellWidth > 0 ? cellWidth : 1;
    return extent(labelWidth() + columns_ * per, (rows_ + 1) / 2 + extraRows());
}

bool Heatmap::cellAt(int x, int y, int& column, int& row, bool upperHalf) const {
    column = row = -1;
    Rect a = gridArea();
    if (columns_ <= 0 || rows_ <= 0 || !a.contains(x, y)) return false;
    const int px = x - a.x, py = (y - a.y) * 2 + (upperHalf ? 0 : 1);
    column = static_cast<int>(static_cast<long long>(px) * columns_ / a.width);
    row = static_cast<int>(static_cast<long long>(py) * rows_ / (a.height * 2));
    column = std::min(column, columns_ - 1);
    row = std::min(row, rows_ - 1);
    return true;
}

void Heatmap::draw(Painter& p, const Theme& t, bool) {
    const Rect a = gridArea();
    if (a.empty() || columns_ <= 0 || rows_ <= 0) return;
    double lo, hi;
    range(lo, hi);
    const std::vector<Rgb> table = colormapTable(useThemeMap ? t.colormap : map, 256);

    // One pixel per value; Painter::image stretches it into half blocks.
    Image img(columns_, rows_, t.panel);
    for (int r = 0; r < rows_; ++r)
        for (int c = 0; c < columns_; ++c) {
            double v = values_[static_cast<size_t>(r) * columns_ + c];
            if (std::isnan(v)) continue;
            double f = std::max(0.0, std::min(1.0, (v - lo) / (hi - lo)));
            img.set(c, r, table[static_cast<size_t>(f * 255 + 0.5)]);
        }
    p.image(a, img, PixelMode::HalfBlocks, Filter::Nearest);

    // Row labels, on the cell row showing the middle of each data row.
    if (!rowLabels.empty()) {
        int used = -1;
        for (int r = 0; r < rows_ && r < static_cast<int>(rowLabels.size()); ++r) {
            int mid = static_cast<int>((r + 0.5) * a.height * 2 / rows_);
            int y = a.y + mid / 2;
            if (y <= used || y >= a.bottom()) continue;
            p.text(rect(0, y, a.x - 1, 1), rowLabels[static_cast<size_t>(r)], t.dim, Align::Right);
            used = y;
        }
    }
    int y = a.bottom();
    // Column labels, centred under their columns.
    if (!columnLabels.empty()) {
        int used = a.x - 1;
        for (int c = 0; c < columns_ && c < static_cast<int>(columnLabels.size()); ++c) {
            const std::string& s = columnLabels[static_cast<size_t>(c)];
            if (s.empty()) continue;  // an empty label takes no room
            int lw = columns(s);
            int cx = a.x + static_cast<int>((c + 0.5) * a.width / columns_);
            int lx = std::max(a.x, std::min(cx - lw / 2, a.right() - lw));
            if (lx <= used) continue;
            p.text(lx, y, s, t.dim);
            used = lx + lw;
        }
        ++y;
    }
    // Colour scale: lo, gradient, hi.
    if (showScale) {
        std::string ls = format ? format(lo) : formatNumber(lo);
        std::string hs = format ? format(hi) : formatNumber(hi);
        int x0 = p.text(a.x, y, ls, t.dim) + 1;
        int hx = a.right() - columns(hs);
        int x1 = hx - 1;  // one past the gradient
        for (int x = x0; x < x1; ++x) {
            double f = x1 - x0 > 1 ? static_cast<double>(x - x0) / (x1 - x0 - 1) : 0.0;
            p.put(x, y, ' ', t.text, table[static_cast<size_t>(f * 255 + 0.5)]);
        }
        if (hx >= x0) p.text(hx, y, hs, t.dim);
    }
}

bool Heatmap::handle(const Event& e) {
    if (e.type != terminal::EventType::Mouse) return false;
    int c, r;
    if (e.action == terminal::MouseAction::Move || e.action == terminal::MouseAction::Drag) {
        if (!cellAt(e.x, e.y, c, r)) c = r = -1;
        hoverColumn_ = c;
        hoverRow_ = r;
        if (onHover) onHover(c, r);
        return static_cast<bool>(onHover);
    }
    if (e.action == terminal::MouseAction::Press && e.button == terminal::MouseButton::Left) {
        if (!cellAt(e.x, e.y, c, r)) return false;
        if (onClick) onClick(c, r);
        return static_cast<bool>(onClick);
    }
    return false;
}

// ------------------------------------------------------------------- Gauge --

Gauge::Gauge()
    : min(0),
      max(100),
      value(0),
      warnAt(nanValue()),
      badAt(nanValue()),
      reversed(false),
      noValue("-"),
      showLimits(true),
      style(Style::Needle),
      sweep(240),
      ticks(0),
      useColor(false),
      color(rgb(255, 255, 255)) {}

std::string Gauge::valueText() const {
    if (std::isnan(value)) return noValue;
    return (format ? format(value) : formatNumber(value)) + units;
}

Rgb Gauge::zoneColor(double v, const Theme& t) const {
    if (!reversed) {
        if (!std::isnan(badAt) && v >= badAt) return t.bad;
        if (!std::isnan(warnAt) && v >= warnAt) return t.warn;
    } else {
        if (!std::isnan(badAt) && v <= badAt) return t.bad;
        if (!std::isnan(warnAt) && v <= warnAt) return t.warn;
    }
    return t.good;
}

double Gauge::fraction() const {
    if (std::isnan(value)) return value;
    if (!(max > min)) return 0;
    return std::max(0.0, std::min(1.0, (value - min) / (max - min)));
}

Extent Gauge::preferredSize(int, int) const { return extent(20, showLimits ? 9 : 8); }

void Gauge::draw(Painter& p, const Theme& t, bool) {
    const int W = p.width(), H = p.height();
    if (W < 3 || H < 2) return;
    const double s = std::max(30.0, std::min(360.0, sweep));
    const double a0 = 90 + s / 2;  // angle of min (degrees, counter-clockwise from right)
    // Extent of the arc around its centre, in radii.
    const double halfWidth = s >= 180 ? 1.0 : std::sin(s / 2 * kPi / 180);
    const double below = s >= 360 ? 1.0 : std::max(0.0, -std::cos(s / 2 * kPi / 180));

    DotCanvas dots(W, H);
    const int dw = dots.dotWidth();
    const bool limits = showLimits && H >= 4;
    const int dh = dots.dotHeight() - (limits ? 4 : 0);  // a text row for min / max
    double r = std::min((dw - 2) / (2 * halfWidth), (dh - 2) / (1 + below));
    if (r < 2) r = 2;
    const double cx = (dw - 1) / 2.0;
    const double top = std::max(0.0, (dh - 1 - r * (1 + below)) / 2);
    const double cy = top + r;

    const double range = max > min ? max - min : 1;
    const double frac = fraction();
    const int thickness = style == Style::Arc ? std::max(2, static_cast<int>(r / 4)) : 2;
    const Rgb track = lerp(t.background, t.dim, 0.5);
    const int steps = static_cast<int>(s / 360 * 2 * kPi * r * 3) + 2;
    for (int k = 0; k <= steps; ++k) {
        const double f = static_cast<double>(k) / steps;
        const double a = (a0 - f * s) * kPi / 180;
        Rgb c;
        if (style == Style::Needle) c = zoneColor(min + f * range, t);
        else if (!std::isnan(frac) && f <= frac) c = useColor ? color : zoneColor(min + f * range, t);
        else c = track;
        for (int d = 0; d < thickness; ++d) {
            const double rr = r - d;
            dots.set(static_cast<int>(std::floor(cx + rr * std::cos(a) + 0.5)),
                     static_cast<int>(std::floor(cy - rr * std::sin(a) + 0.5)), c);
        }
    }
    if (ticks > 0) {
        for (int i = 0; i <= ticks; ++i) {
            const double a = (a0 - s * i / ticks) * kPi / 180;
            const double r0 = r - thickness - 0.5, r1 = r - thickness - 2.5;
            dots.line(static_cast<int>(std::floor(cx + r0 * std::cos(a) + 0.5)),
                      static_cast<int>(std::floor(cy - r0 * std::sin(a) + 0.5)),
                      static_cast<int>(std::floor(cx + r1 * std::cos(a) + 0.5)),
                      static_cast<int>(std::floor(cy - r1 * std::sin(a) + 0.5)), t.dim);
        }
    }
    if (style == Style::Needle && !std::isnan(frac)) {
        const double a = (a0 - frac * s) * kPi / 180;
        const double len = r - thickness - (ticks > 0 ? 2.5 : 1.0);
        const Rgb nc = useColor ? color : t.accent;
        const int x0 = static_cast<int>(std::floor(cx + 0.5)), y0 = static_cast<int>(std::floor(cy + 0.5));
        dots.line(x0, y0, static_cast<int>(std::floor(cx + len * std::cos(a) + 0.5)),
                  static_cast<int>(std::floor(cy - len * std::sin(a) + 0.5)), nc);
        dots.set(x0 + 1, y0, nc);  // a small hub
        dots.set(x0, y0 + 1, nc);
    }
    dots.paint(p);

    // Text: the value in the middle (below the hub for a needle), the label
    // under it, min / max under the arc's ends.
    const int centreRow = static_cast<int>(cy) / 4;
    int valueRow = std::min(H - 1, centreRow + (style == Style::Needle ? 1 : 0));
    int labelRow = valueRow + 1;
    if (limits) {
        const int endRow = std::min(H - 1, static_cast<int>(cy + r * below) / 4 + 1);
        const std::string lo = format ? format(min) : formatNumber(min);
        const std::string hi = format ? format(max) : formatNumber(max);
        const int lx = static_cast<int>((cx - r * halfWidth) / 2);
        const int hx = static_cast<int>((cx + r * halfWidth) / 2);
        p.text(std::max(0, lx - columns(lo) / 2), endRow, lo, t.dim);
        p.text(std::min(W - columns(hi), hx - columns(hi) / 2 + 1), endRow, hi, t.dim);
    }
    p.text(rect(0, valueRow, W, 1), valueText(), useColor ? color : t.accent, Align::Center, Bold);
    if (!label.empty() && labelRow < H) p.text(rect(0, labelRow, W, 1), label, t.text, Align::Center);
}

// ---------------------------------------------------------------- Scatter --

Scatter::Scatter()
    : range(0), axes(true), density(true), colormap(Colormap::Inferno), color(rgb(0, 0, 0)), useColor(false) {}

Extent Scatter::preferredSize(int availableWidth, int availableHeight) const {
    // A square of dots: w cells across give 2w dots, h rows 4h dots.
    const int h = std::max(4, std::min(availableHeight > 0 ? availableHeight : 12, 16));
    return extent(std::min(availableWidth > 0 ? availableWidth : 2 * h, 2 * h), h);
}

void Scatter::draw(Painter& p, const Theme& t, bool) {
    const int W = p.width(), H = p.height();
    if (W < 2 || H < 2) return;
    // The square: as wide in dots as it is tall.
    const int side = std::min(W * 2, H * 4);
    const int cols = (side + 1) / 2, rows = (side + 3) / 4;
    const int x0 = (W - cols) / 2, y0 = (H - rows) / 2;
    double r = range;
    if (!(r > 0)) {
        r = 0;
        for (std::size_t i = 0; i < points.size(); ++i)
            if (std::isfinite(points[i].x) && std::isfinite(points[i].y))
                r = std::max(r, std::max(std::fabs(points[i].x), std::fabs(points[i].y)));
        for (std::size_t i = 0; i < references.size(); ++i)
            r = std::max(r, std::max(std::fabs(references[i].x), std::fabs(references[i].y)));
        r = r > 0 ? r * 1.1 : 1;
    }
    const int dw = cols * 2, dh = rows * 4;
    // Dot of a value: (0, 0) in the middle, y up.
    struct Map {
        static int at(double v, double r, int n) {
            const double f = (v / r + 1) / 2 * (n - 1);
            return f < 0 || f > n - 1 || !std::isfinite(f) ? -1 : static_cast<int>(std::floor(f + 0.5));
        }
    };
    std::vector<int> count(static_cast<std::size_t>(dw * dh), 0);
    int most = 0;
    for (std::size_t i = 0; i < points.size(); ++i) {
        const int x = Map::at(points[i].x, r, dw), y = Map::at(-points[i].y, r, dh);
        if (x < 0 || y < 0) continue;
        int& c = count[static_cast<std::size_t>(y * dw + x)];
        most = std::max(most, ++c);
    }
    DotCanvas dots(cols, rows);
    const Rgb axisColor = lerp(t.background, t.dim, 0.6);
    if (axes) {
        for (int x = 0; x < dw; ++x) dots.set(x, dh / 2, axisColor);
        for (int y = 0; y < dh; ++y) dots.set(dw / 2, y, axisColor);
    }
    const Rgb one = useColor ? color : t.accent;
    for (int y = 0; y < dh; ++y)
        for (int x = 0; x < dw; ++x) {
            const int c = count[static_cast<std::size_t>(y * dw + x)];
            if (!c) continue;
            // log scale: a single point stays visible next to a thousand
            const double f = most > 1 ? 0.25 + 0.75 * std::log(static_cast<double>(c)) / std::log(static_cast<double>(most)) : 1.0;
            dots.set(x, y, density ? gfx::colormap(colormap, f) : one);
        }
    for (std::size_t i = 0; i < references.size(); ++i) {
        const int x = Map::at(references[i].x, r, dw), y = Map::at(-references[i].y, r, dh);
        if (x < 0 || y < 0) continue;
        for (int d = -1; d <= 1; ++d) {
            if (x + d >= 0 && x + d < dw) dots.set(x + d, y, t.good);
            if (y + d >= 0 && y + d < dh) dots.set(x, y + d, t.good);
        }
    }
    dots.paint(p, x0, y0);
    if (!title.empty()) p.text(0, 0, title, t.text, Bold);
}

// --------------------------------------------------------------- Timeline --

Timeline::Timeline() : from(0), to(0), cursor(std::numeric_limits<double>::quiet_NaN()), selected(-1) {}

Extent Timeline::preferredSize(int availableWidth, int) const {
    return extent(availableWidth, static_cast<int>(std::max<std::size_t>(1, lanes.size())) + 1);
}

int Timeline::labelColumns() const {
    int w = 0;
    for (std::size_t i = 0; i < lanes.size(); ++i) w = std::max(w, columns(lanes[i]));
    return w ? w + 1 : 0;
}

void Timeline::axis(double& a, double& b) const {
    a = from;
    b = to;
    if (b > a) return;
    a = 0;
    b = 1;
    bool any = false;
    for (std::size_t i = 0; i < spans.size(); ++i) {
        if (!std::isfinite(spans[i].start) || !std::isfinite(spans[i].end)) continue;
        if (!any) {
            a = spans[i].start;
            b = spans[i].end;
            any = true;
        }
        a = std::min(a, spans[i].start);
        b = std::max(b, spans[i].end);
    }
    if (std::isfinite(cursor)) b = std::max(b, cursor);
    if (!(b > a)) b = a + 1;
}

void Timeline::draw(Painter& p, const Theme& t, bool) {
    const int W = p.width(), H = p.height();
    const int lw = std::min(labelColumns(), W / 3), plotW = W - lw;
    const int laneRows = std::max(0, H - 1);
    if (plotW < 4 || laneRows < 1) return;
    double a, b;
    axis(a, b);
    const double per = (b - a) / plotW;  // units per column
    const Rgb track = lerp(t.background, t.text, 0.08);
    for (int l = 0; l < laneRows; ++l) {
        if (static_cast<std::size_t>(l) < lanes.size()) p.text(rect(0, l, lw, 1), lanes[static_cast<std::size_t>(l)], t.dim, Align::Left);
        p.fill(rect(lw, l, plotW, 1), track);
    }
    for (std::size_t i = 0; i < spans.size(); ++i) {
        const Span& s = spans[i];
        if (s.lane < 0 || s.lane >= laneRows || !std::isfinite(s.start) || !std::isfinite(s.end)) continue;
        int c0 = static_cast<int>(std::floor((s.start - a) / per)), c1 = static_cast<int>(std::ceil((s.end - a) / per));
        c0 = std::max(0, c0);
        c1 = std::min(plotW, std::max(c0 + 1, c1));
        if (c0 >= plotW) continue;
        const bool sel = static_cast<int>(i) == selected;
        const Rgb bg = sel ? t.focus : (s.useColor ? s.color : t.accent);
        p.fill(rect(lw + c0, s.lane, c1 - c0, 1), bg);
        if (!s.label.empty() && c1 - c0 > 2) p.text(rect(lw + c0, s.lane, c1 - c0, 1), s.label, sel ? t.accentText : t.background, Align::Left, sel ? Bold : Plain);
    }
    if (std::isfinite(cursor) && cursor >= a && cursor <= b) {
        const int c = std::min(plotW - 1, static_cast<int>((cursor - a) / per));
        for (int l = 0; l < laneRows; ++l) p.put(lw + c, l, 0x2502, t.warn);
    }
    // The axis: a few round numbers.
    const int y = laneRows;
    double stepv = 1;
    const double span = b - a, target = span / std::max(1, plotW / 10);
    const double mag = std::pow(10.0, std::floor(std::log10(std::max(1e-12, target))));
    const double choices[] = {1, 2, 5, 10};
    for (int k = 0; k < 4; ++k)
        if (choices[k] * mag >= target) {
            stepv = choices[k] * mag;
            break;
        }
    for (double v = std::ceil(a / stepv) * stepv; v <= b; v += stepv) {
        const int c = static_cast<int>((v - a) / per);
        if (c < 0 || c >= plotW) continue;
        char buf[32];
        std::snprintf(buf, sizeof buf, stepv >= 1 ? "%.0f%s" : "%.1f%s", v, units.c_str());
        p.put(lw + c, y, 0x2575, t.dim);
        if (lw + c + 1 + columns(buf) <= W) p.text(lw + c + 1, y, buf, t.dim);
    }
}

int Timeline::spanAt(int x, int y) const {
    const int W = bounds.width, lw = std::min(labelColumns(), W / 3), plotW = W - lw;
    if (plotW < 4 || x < lw) return -1;
    double a, b;
    axis(a, b);
    const double v = a + (x - lw + 0.5) * (b - a) / plotW, slack = (b - a) / plotW;
    for (std::size_t i = spans.size(); i-- > 0;)
        if (spans[i].lane == y && v >= spans[i].start - slack && v <= spans[i].end + slack) return static_cast<int>(i);
    return -1;
}

bool Timeline::handle(const Event& e) {
    if (e.type != terminal::EventType::Mouse || e.button != terminal::MouseButton::Left || e.action != terminal::MouseAction::Press)
        return false;
    const int i = spanAt(e.x, e.y);
    if (i < 0) return false;
    selected = i;
    std::function<void(int)> cb = onSelect;  // (a copy: the callback may change the spans)
    if (cb) cb(i);
    return true;
}

}  // namespace ui
}  // namespace gfx
