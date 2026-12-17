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
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <locale>
#include <sstream>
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
      color(rgb(255, 255, 255)),
      editing_(false),
      valueRow_(-1) {
    editable = false;
}

// ------------------------------------------------ typing the value (D15) --

namespace {

std::string lowerTrim(const std::string& s) {
    std::size_t a = 0, b = s.size();
    while (a < b && s[a] == ' ') ++a;
    while (b > a && s[b - 1] == ' ') --b;
    std::string o = s.substr(a, b - a);
    for (std::size_t i = 0; i < o.size(); ++i) o[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(o[i])));
    return o;
}

}  // namespace

std::string Gauge::check(const std::string& text, double& out) const {
    std::string t = lowerTrim(text);
    const std::string u = lowerTrim(units);
    if (!u.empty() && t.size() > u.size() && t.compare(t.size() - u.size(), u.size(), u) == 0) t = lowerTrim(t.substr(0, t.size() - u.size()));
    // An optional sign, digits with at most one point, nothing else.
    std::string n;
    std::size_t i = 0, digits = 0, points = 0;
    if (i < t.size() && (t[i] == '-' || t[i] == '+')) n += t[i++];
    for (; i < t.size(); ++i) {
        const char c = t[i];
        if (c >= '0' && c <= '9') {
            n += c;
            ++digits;
        } else if ((c == '.' || c == ',') && points == 0) {
            n += '.';
            ++points;
        } else {
            return "not a number";
        }
    }
    if (digits == 0) return "not a number";
    // The C locale whatever the program's: the point is always '.'.
    std::istringstream in(n);
    in.imbue(std::locale::classic());
    double v = 0;
    in >> v;
    if (in.fail() || in.peek() != std::char_traits<char>::eof() || !std::isfinite(v)) return "not a number";
    const double lo = std::min(min, max), hi = std::max(min, max);
    const auto bound = [this](double b) { return (format ? format(b) : formatNumber(b)) + units; };
    if (v < lo) return "below " + bound(lo);
    if (v > hi) return "above " + bound(hi);
    if (validator) {
        const std::string why = validator(v);
        if (!why.empty()) return why;
    }
    out = v;
    return std::string();
}

void Gauge::beginEdit() {
    if (!editable) return;
    editing_ = true;
    error_.clear();
    edit_.clear();
    if (std::isfinite(value)) {
        // Plain digits (never an exponent, which check() refuses), up to 6
        // decimals, trailing zeros dropped; the C locale's '.'.
        std::ostringstream out;
        out.imbue(std::locale::classic());
        out << std::fixed << std::setprecision(kEditDecimals) << value;
        edit_ = out.str();
        if (edit_.find('.') != std::string::npos) {
            while (edit_[edit_.size() - 1] == '0') edit_.erase(edit_.size() - 1);
            if (edit_[edit_.size() - 1] == '.') edit_.erase(edit_.size() - 1);
        }
        if (edit_ == "-0") edit_ = "0";
        if (edit_.size() > kMaxEdit) edit_.clear();
    }
}

void Gauge::cancelEdit() {
    editing_ = false;
    edit_.clear();
    error_.clear();
}

bool Gauge::commitEdit() {
    if (!editing_) return false;
    double v = 0;
    const std::string why = check(edit_, v);
    if (!why.empty()) {
        error_ = why;  // (stays open: the user sees why and fixes it)
        return false;
    }
    value = v;
    cancelEdit();
    if (onChange) onChange(v);
    return true;
}

bool Gauge::handle(const Event& e) {
    if (!editable || !enabled) return false;
    if (e.type == terminal::EventType::Mouse) {
        if (e.action != terminal::MouseAction::Press || e.button != terminal::MouseButton::Left) return e.action == terminal::MouseAction::Release;
        if (!editing_ && valueRow_ >= 0 && e.y == valueRow_) beginEdit();  // a click on the value
        return true;
    }
    if (e.type != terminal::EventType::Key || e.ctrl || e.alt) return false;
    if (!editing_) {
        if (e.isKey(terminal::KeyEnter)) {
            beginEdit();
            return true;
        }
        if ((e.key >= '0' && e.key <= '9') || e.key == '-' || e.key == '+' || e.key == '.' || e.key == ',') {
            beginEdit();
            edit_ = std::string(1, static_cast<char>(e.key));  // (a digit starts afresh)
            return true;
        }
        return false;
    }
    if (e.isKey(terminal::KeyEnter)) {
        commitEdit();
        return true;
    }
    if (e.isKey(terminal::KeyEscape)) {
        cancelEdit();
        return true;
    }
    if (e.isKey(terminal::KeyBackspace)) {
        if (!edit_.empty()) edit_.erase(edit_.size() - 1);
        error_.clear();
        return true;
    }
    if (e.isKey(terminal::KeyTab) || e.isKey(terminal::KeyBackTab)) {
        if (!commitEdit()) cancelEdit();  // (never a refused value)
        return false;                     // the focus moves on
    }
    if (e.key >= 0x20 && e.key < 0x7f) {  // printable ASCII: digits, sign, point, units
        if (edit_.size() < kMaxEdit) edit_ += static_cast<char>(e.key);
        error_.clear();
        return true;
    }
    return false;
}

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

void Gauge::draw(Painter& p, const Theme& t, bool focused) {
    if (editing_ && !focused && !commitEdit()) cancelEdit();  // left the field: a valid entry is taken, a refused one dropped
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
    valueRow_ = valueRow;
    if (editing_) {
        // The typed text in a field; refused: the bad colour, the reason below.
        const std::string shown = edit_ + units;
        const int fw = std::max(4, std::min(W, columns(shown) + 2));
        const Rect field = rect((W - fw) / 2, valueRow, fw, 1);
        const Rgb bg = error_.empty() ? lerp(t.panel, t.focus, 0.18) : lerp(t.panel, t.bad, 0.35);
        p.fill(field, bg);
        p.text(rect(field.x + 1, field.y, std::max(1, field.width - 1), 1), shown, error_.empty() ? t.text : t.bad, Align::Left, Bold);
        if (focused && app()) app()->setCursor(p.area().x + field.x + 1 + columns(edit_), p.area().y + valueRow);
        if (labelRow < H) p.text(rect(0, labelRow, W, 1), error_.empty() ? label : error_, error_.empty() ? t.text : t.bad, Align::Center);
        return;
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
        for (std::size_t i = 0; i < circles.size(); ++i) {
            const Circle& c = circles[i];
            const double e = std::max(std::fabs(c.x), std::fabs(c.y)) + std::fabs(c.radius);
            if (std::isfinite(e)) r = std::max(r, e);
        }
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
    // Circles: one dot per step along the ring, about one dot apart.
    std::vector<std::pair<int, int> > circleLabels;
    for (std::size_t i = 0; i < circles.size(); ++i) {
        const Circle& c = circles[i];
        if (!std::isfinite(c.x) || !std::isfinite(c.y) || !(c.radius > 0) || !std::isfinite(c.radius)) continue;
        const double rd = c.radius / r * (dw - 1) / 2;  // in dots
        if (rd > 4.0 * (dw + dh)) continue;               // far larger than the plot: nothing to draw
        const int steps = std::max(8, static_cast<int>(2 * kPi * rd));
        const Rgb ring = c.useColor ? c.color : t.dim;
        for (int k = 0; k < steps; ++k) {
            const double a = 2 * kPi * k / steps;
            const int x = Map::at(c.x + c.radius * std::cos(a), r, dw), y = Map::at(-(c.y + c.radius * std::sin(a)), r, dh);
            if (x >= 0 && y >= 0) dots.set(x, y, ring);
        }
        // the label's cell: just outside the ring at 45 degrees
        const double a = kPi / 4;
        const int lx = Map::at(c.x + c.radius * std::cos(a), r, dw), ly = Map::at(-(c.y + c.radius * std::sin(a)), r, dh);
        circleLabels.push_back(std::make_pair(lx < 0 ? -1 : lx / 2 + 1, ly < 0 ? -1 : ly / 4));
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
    for (std::size_t i = 0, k = 0; i < circles.size() && k < circleLabels.size(); ++i) {
        const Circle& c = circles[i];
        if (!std::isfinite(c.x) || !std::isfinite(c.y) || !(c.radius > 0) || !std::isfinite(c.radius)) continue;
        const double rd = c.radius / r * (dw - 1) / 2;
        if (rd > 4.0 * (dw + dh)) continue;
        const std::pair<int, int> at = circleLabels[k++];
        if (c.label.empty() || at.first < 0 || at.second < 0) continue;
        p.text(x0 + at.first, y0 + at.second, c.label, c.useColor ? c.color : t.dim);
    }
    if (!title.empty()) p.text(0, 0, title, t.text, Bold);
}

// -------------------------------------------------------------- PolarPlot --

PolarPlot::PolarPlot() : mask(0), selected(-1) {
    rings.push_back(30);
    rings.push_back(60);
}

Extent PolarPlot::preferredSize(int availableWidth, int availableHeight) const {
    // the circle plus a cell for N E S W on every side
    const int rows = std::max(5, std::min(availableHeight, availableWidth / 2));
    return extent(std::min(availableWidth, rows * 2), rows);
}

PolarPlot::Geometry PolarPlot::geometry(int width, int height) const {
    Geometry g;
    const int w = std::max(0, width - 2), h = std::max(0, height - 2);  // N E S W around
    const int side = std::min(w * 2, h * 4);
    g.cols = (side + 1) / 2;
    g.rows = (side + 3) / 4;
    g.x0 = (width - g.cols) / 2;
    g.y0 = (height - g.rows) / 2;
    g.cx = (g.cols * 2 - 1) / 2.0;
    g.cy = (g.rows * 4 - 1) / 2.0;
    g.radius = std::max(0.0, std::min(g.cx, g.cy));
    return g;
}

bool PolarPlot::dotOf(const Geometry& g, double azimuth, double elevation, double& dx, double& dy) const {
    if (!std::isfinite(azimuth) || !std::isfinite(elevation) || elevation < 0 || elevation > 90 || g.radius <= 0) return false;
    const double rr = g.radius * (90 - elevation) / 90, a = azimuth * kPi / 180;
    dx = g.cx + rr * std::sin(a);
    dy = g.cy - rr * std::cos(a);
    return true;
}

bool PolarPlot::cellOf(double azimuth, double elevation, int& x, int& y) const {
    const Geometry g = geometry(bounds.width, bounds.height);
    double dx, dy;
    if (!dotOf(g, azimuth, elevation, dx, dy)) return false;
    x = g.x0 + static_cast<int>(std::floor(dx / 2));
    y = g.y0 + static_cast<int>(std::floor(dy / 4));
    return true;
}

int PolarPlot::markerAt(int x, int y) const {
    for (int i = static_cast<int>(markers.size()) - 1; i >= 0; --i) {
        int cx, cy;
        if (!cellOf(markers[static_cast<std::size_t>(i)].azimuth, markers[static_cast<std::size_t>(i)].elevation, cx, cy)) continue;
        const int w = std::max(1, columns(markers[static_cast<std::size_t>(i)].label));
        const int left = cx - (w - 1) / 2;
        if (y == cy && x >= left && x < left + w) return i;
    }
    return -1;
}

void PolarPlot::draw(Painter& p, const Theme& t, bool) {
    const Geometry g = geometry(p.width(), p.height());
    if (g.cols < 3 || g.rows < 2) {
        if (!title.empty()) p.text(0, 0, title, t.text, Bold);
        return;
    }
    DotCanvas dots(g.cols, g.rows);
    const int dw = g.cols * 2, dh = g.rows * 4;
    struct Put {
        static void dot(DotCanvas& d, double x, double y, int dw, int dh, Rgb c) {
            const int ix = static_cast<int>(std::floor(x + 0.5)), iy = static_cast<int>(std::floor(y + 0.5));
            if (ix >= 0 && iy >= 0 && ix < dw && iy < dh) d.set(ix, iy, c);
        }
    };
    const Rgb gridColor = lerp(t.background, t.dim, 0.7);
    // rings: elevation 0 (the horizon), the chosen ones, the mask (dotted)
    std::vector<std::pair<double, int> > circles;  // elevation, style (0 solid, 1 dotted)
    circles.push_back(std::make_pair(0.0, 0));
    for (std::size_t i = 0; i < rings.size(); ++i)
        if (rings[i] > 0 && rings[i] < 90) circles.push_back(std::make_pair(rings[i], 0));
    if (mask > 0 && mask < 90) circles.push_back(std::make_pair(mask, 1));
    for (std::size_t i = 0; i < circles.size(); ++i) {
        const double rr = g.radius * (90 - circles[i].first) / 90;
        const int steps = std::max(12, static_cast<int>(2 * kPi * rr));
        const Rgb c = i == 0 ? t.border : (circles[i].second ? lerp(t.background, t.warn, 0.5) : gridColor);
        for (int k = 0; k < steps; ++k) {
            if (circles[i].second && (k & 1)) continue;
            const double a = 2 * kPi * k / steps;
            Put::dot(dots, g.cx + rr * std::sin(a), g.cy - rr * std::cos(a), dw, dh, c);
        }
    }
    // the north-south and east-west lines, dotted
    for (int k = -static_cast<int>(g.radius); k <= static_cast<int>(g.radius); k += 2) {
        Put::dot(dots, g.cx, g.cy + k, dw, dh, gridColor);
        Put::dot(dots, g.cx + k, g.cy, dw, dh, gridColor);
    }
    // trails
    for (std::size_t i = 0; i < markers.size(); ++i) {
        const Marker& m = markers[i];
        const Rgb c = lerp(t.background, m.useColor ? m.color : t.accent, m.filled ? 0.6 : 0.35);
        for (std::size_t k = 0; k < m.trail.size(); ++k) {
            double x, y;
            if (dotOf(g, m.trail[k].azimuth, m.trail[k].elevation, x, y)) Put::dot(dots, x, y, dw, dh, c);
        }
    }
    dots.paint(p, g.x0, g.y0);
    // compass letters just outside the horizon
    const int midX = g.x0 + static_cast<int>(std::floor(g.cx / 2)), midY = g.y0 + static_cast<int>(std::floor(g.cy / 4));
    const int top = g.y0 + static_cast<int>(std::floor((g.cy - g.radius) / 4)) - 1;
    const int bottom = g.y0 + static_cast<int>(std::floor((g.cy + g.radius) / 4)) + 1;
    const int left = g.x0 + static_cast<int>(std::floor((g.cx - g.radius) / 2)) - 1;
    const int right = g.x0 + static_cast<int>(std::floor((g.cx + g.radius) / 2)) + 1;
    p.text(midX, std::max(0, top), "N", t.text, Bold);
    p.text(midX, std::min(p.height() - 1, bottom), "S", t.dim);
    p.text(std::max(0, left), midY, "W", t.dim);
    p.text(std::min(p.width() - 1, right), midY, "E", t.dim);
    // ring labels, just right of the north line
    for (std::size_t i = 1; i < circles.size(); ++i) {
        if (circles[i].second) continue;
        const double rr = g.radius * (90 - circles[i].first) / 90;
        const int y = g.y0 + static_cast<int>(std::floor((g.cy - rr) / 4));
        char text[8];
        std::snprintf(text, sizeof text, "%.0f", circles[i].first);
        if (y > top && y < midY) p.text(midX + 1, y, text, gridColor);
    }
    // markers, the selected one last (on top)
    for (int pass = 0; pass < 2; ++pass)
        for (std::size_t i = 0; i < markers.size(); ++i) {
            const bool sel = static_cast<int>(i) == selected;
            if (sel != (pass == 1)) continue;
            int x, y;
            if (!cellOf(markers[i].azimuth, markers[i].elevation, x, y)) continue;
            const Marker& m = markers[i];
            const int w = std::max(1, columns(m.label));
            const Rgb c = m.useColor ? m.color : t.accent;
            p.text(x - (w - 1) / 2, y, m.label, m.filled ? c : lerp(t.background, c, 0.5),
                   static_cast<std::uint8_t>((sel ? Reverse : Plain) | (m.filled ? Bold : Plain)));
        }
    if (!title.empty()) p.text(0, 0, title, t.text, Bold);
}

bool PolarPlot::handle(const Event& e) {
    if (e.type != terminal::EventType::Mouse || e.button != terminal::MouseButton::Left || e.action != terminal::MouseAction::Press)
        return false;
    const int i = markerAt(e.x, e.y);
    if (i < 0) return false;
    selected = i;
    std::function<void(int)> cb = onSelect;  // (a copy: the callback may change the markers)
    if (cb) cb(i);
    return true;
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

// ----------------------------------------------------------------- LogicView --

LogicView::LogicView()
    : from(-1), to(0), divisions(10), selected(-1), labelWidth(0), showAxis(true), top(0) {}

int LogicView::labelColumns(int width) const {
    int w = labelWidth;
    if (w <= 0) {
        for (std::size_t i = 0; i < channels.size(); ++i) {
            if (channels[i].hidden) continue;
            const int c = columns(channels[i].name) + (channels[i].info.empty() ? 0 : 1 + columns(channels[i].info));
            w = std::max(w, c);
        }
        w = w ? std::min(w + 1, width * 2 / 5) : 0;
    }
    return std::max(0, std::min(w, width - 4));
}

Rect LogicView::traceArea() const {
    const int lw = labelColumns(bounds.width);
    const int h = std::max(0, bounds.height - (showAxis ? 1 : 0));
    return rect(lw, 0, std::max(0, bounds.width - lw), h);
}

double LogicView::timeAt(int column) const {
    const int w = std::max(1, traceColumns());
    return from + (column + 0.5) * (to - from) / w;
}

int LogicView::columnOf(double t) const {
    const int w = std::max(1, traceColumns());
    if (!(to > from) || !std::isfinite(t)) return -1;
    const double c = std::floor((t - from) / (to - from) * w);
    return static_cast<int>(std::max(-1e6, std::min(1e6, c)));
}

int LogicView::channelAt(int y) const {
    if (y < 0) return -1;
    int row = 0;
    for (std::size_t i = static_cast<std::size_t>(std::max(0, top)); i < channels.size(); ++i) {
        if (channels[i].hidden) continue;
        const int r = std::max(1, channels[i].rows);
        if (y < row + r) return static_cast<int>(i);
        row += r;
    }
    return -1;
}

Extent LogicView::preferredSize(int availableWidth, int) const {
    int h = showAxis ? 1 : 0;
    for (std::size_t i = 0; i < channels.size(); ++i)
        if (!channels[i].hidden) h += std::max(1, channels[i].rows);
    return extent(availableWidth, h);
}

void LogicView::keepSelectedVisible(int laneRows) {
    if (top < 0 || top >= static_cast<int>(channels.size())) top = 0;
    if (selected < 0 || selected >= static_cast<int>(channels.size()) || channels[static_cast<std::size_t>(selected)].hidden) return;
    if (selected < top) {
        top = selected;
        return;
    }
    // Move top down until the selected lane ends inside laneRows.
    for (;;) {
        int row = 0;
        for (int i = top; i <= selected; ++i)
            if (!channels[static_cast<std::size_t>(i)].hidden) row += std::max(1, channels[static_cast<std::size_t>(i)].rows);
        if (row <= laneRows || top >= selected) return;
        ++top;
    }
}

void LogicView::drawDigital(Painter& p, const Theme& t, const Channel& c, int x0, int y0, int w, Rgb color) const {
    const std::size_t n = c.values.size();
    if (!n || w <= 0) return;
    const int rows = std::max(1, c.rows);
    const Rgb low = lerp(t.panel, color, 0.55);
    for (int col = 0; col < w; ++col) {
        std::size_t i0 = static_cast<std::size_t>(static_cast<double>(col) * n / w);
        std::size_t i1 = static_cast<std::size_t>(static_cast<double>(col + 1) * n / w);
        i0 = std::min(i0, n - 1);
        i1 = std::max(i0 + 1, std::min(i1, n));
        const float v = c.values[i0];
        if (std::isnan(v)) continue;
        unsigned flips = 0;
        for (std::size_t i = i0; i < i1; ++i) {
            if (i < c.changes.size()) flips += c.changes[i];
            else if (i + 1 < i1 && !std::isnan(c.values[i + 1]) && ((c.values[i] >= 0.5f) != (c.values[i + 1] >= 0.5f))) ++flips;
        }
        // Without `changes`, a flip between this column's last sample and
        // the next column's first one is an edge at the end of this column.
        if (c.changes.empty() && i1 < n && !std::isnan(c.values[i1]) && ((c.values[i1 - 1] >= 0.5f) != (c.values[i1] >= 0.5f))) ++flips;
        const bool high = v >= 0.5f;
        const int x = x0 + col;
        if (flips >= 3) {
            for (int r = 0; r < rows; ++r) p.put(x, y0 + r, 0x2592, color);  // ▒
        } else if (flips) {
            for (int r = 0; r < rows; ++r) p.put(x, y0 + r, 0x2502, color, Bold);  // │
        } else if (high) {
            p.put(x, y0, 0x2580, color, Bold);  // ▀
        } else {
            p.put(x, y0 + rows - 1, 0x2581, low);  // ▁
        }
    }
}

void LogicView::drawAnalog(Painter& p, const Channel& c, int x0, int y0, int w, Rgb color) const {
    const std::size_t n = c.values.size();
    const int rows = std::max(1, c.rows);
    if (!n || w <= 0) return;
    double lo = c.lo, hi = c.hi;
    if (!(hi > lo)) {
        bool any = false;
        for (std::size_t i = 0; i < n; ++i) {
            const double v = c.values[i];
            if (!std::isfinite(v)) continue;
            if (!any) lo = hi = v;
            any = true;
            lo = std::min(lo, v);
            hi = std::max(hi, v);
        }
        if (!any) return;
        if (!(hi > lo)) {
            lo -= 0.5;
            hi += 0.5;
        }
    }
    DotCanvas dots(w, rows);
    const int dw = dots.dotWidth(), dh = dots.dotHeight();
    const double scale = (dh - 1) / (hi - lo);
    int prevTop = -1, prevBottom = -1;
    for (int x = 0; x < dw; ++x) {
        std::size_t i0 = static_cast<std::size_t>(static_cast<double>(x) * n / dw);
        std::size_t i1 = static_cast<std::size_t>(static_cast<double>(x + 1) * n / dw);
        i0 = std::min(i0, n - 1);
        i1 = std::max(i0 + 1, std::min(i1, n));
        double a = 0, b = 0;
        bool any = false;
        for (std::size_t i = i0; i < i1; ++i) {
            const double v = c.values[i];
            if (!std::isfinite(v)) continue;
            if (!any) a = b = v;
            any = true;
            a = std::min(a, v);
            b = std::max(b, v);
        }
        if (!any) {
            prevTop = prevBottom = -1;
            continue;
        }
        const int ya = dh - 1 - static_cast<int>(std::floor((std::max(lo, std::min(hi, a)) - lo) * scale + 0.5));
        const int yb = dh - 1 - static_cast<int>(std::floor((std::max(lo, std::min(hi, b)) - lo) * scale + 0.5));
        int yTop = std::min(ya, yb), yBottom = std::max(ya, yb);  // (dot rows grow downwards)
        // Join to the previous column so steps and slopes are continuous.
        if (prevTop >= 0) {
            if (yBottom < prevTop) yBottom = prevTop;
            if (yTop > prevBottom) yTop = prevBottom;
        }
        dots.column(x, yTop, yBottom, color);
        prevTop = std::min(ya, yb);
        prevBottom = std::max(ya, yb);
    }
    dots.paint(p, x0, y0);
}

void LogicView::draw(Painter& p, const Theme& t, bool focused) {
    const int W = p.width(), H = p.height();
    const int lw = labelColumns(W);
    const int traceW = W - lw;
    const int laneRows = std::max(0, H - (showAxis ? 1 : 0));
    if (traceW < 1 || H < 1) return;
    keepSelectedVisible(laneRows);
    const bool timed = to > from;
    const Rgb grid = lerp(t.background, t.text, 0.07);
    const Rgb selBg = lerp(t.background, focused ? t.focus : t.accent, 0.14);
    // Grid columns (the division lines), under everything.
    std::vector<int> gridCols;
    if (divisions > 0 && timed)
        for (int k = 1; k < divisions; ++k) gridCols.push_back(static_cast<int>(static_cast<double>(k) * traceW / divisions));
    int y = 0;
    for (std::size_t i = static_cast<std::size_t>(std::max(0, top)); i < channels.size() && y < laneRows; ++i) {
        const Channel& c = channels[i];
        if (c.hidden) continue;
        const int rows = std::min(std::max(1, c.rows), laneRows - y);
        const bool sel = static_cast<int>(i) == selected;
        const Rgb color = c.useColor ? c.color : t.accent;
        if (sel) p.fill(rect(lw, y, traceW, rows), selBg);
        for (std::size_t g = 0; g < gridCols.size(); ++g)
            p.tint(rect(lw + gridCols[g], y, 1, rows), sel ? lerp(selBg, t.text, 0.08) : grid);
        if (lw > 0) {
            if (sel) p.fill(rect(0, y, lw, rows), focused ? t.focus : lerp(t.panel, t.accent, 0.35));
            const Rgb nameColor = sel ? (focused ? t.accentText : t.text) : color;
            const int nx = p.text(0, y, truncate(c.name, lw - 1), nameColor, Bold);
            if (!c.info.empty() && nx + 1 < lw - 1) p.text(nx + 1, y, truncate(c.info, lw - 1 - (nx + 1)), sel ? nameColor : t.dim);
        }
        if (timed) {
            Channel lane = c;  // (the lane may be cut at the bottom)
            lane.rows = rows;
            Painter sub = p.sub(rect(lw, y, traceW, rows));
            if (c.analog) drawAnalog(sub, lane, 0, 0, traceW, color);
            else drawDigital(sub, t, lane, 0, 0, traceW, color);
        }
        y += rows;
    }
    // Cursors: tinted columns across the lanes, a ▲ and a label on the axis.
    if (timed)
        for (std::size_t k = 0; k < cursors.size(); ++k) {
            const int c = columnOf(cursors[k].t);
            if (c < 0 || c >= traceW) continue;
            p.tint(rect(lw + c, 0, 1, laneRows), lerp(t.background, cursors[k].color, 0.45));
        }
    if (!showAxis) return;
    const int ay = H - 1;
    if (lw > 0 && !units.empty()) p.text(rect(0, ay, lw, 1), "t/" + units, t.dim, Align::Left);
    if (!timed) return;
    // Labels at the division lines (or about every 10 columns without a
    // grid), their values exact (from the division, not the rounded
    // column), left out where they would run into a cursor's mark.
    std::vector<int> ticks(1, 0);
    std::vector<double> values(1, from);
    if (divisions > 0)
        for (int k = 1; k < divisions; ++k) {
            ticks.push_back(gridCols[static_cast<std::size_t>(k - 1)]);
            values.push_back(from + static_cast<double>(k) * (to - from) / divisions);
        }
    else
        for (int c = 10; c < traceW; c += 10) {
            ticks.push_back(c);
            values.push_back(from + static_cast<double>(c) * (to - from) / traceW);
        }
    std::vector<int> marks;
    for (std::size_t k = 0; k < cursors.size(); ++k) {
        const int c = columnOf(cursors[k].t);
        if (c >= 0 && c < traceW) marks.push_back(c);
    }
    int freeFrom = 0;
    for (std::size_t k = 0; k < ticks.size(); ++k) {
        const int c = ticks[k];
        if (c < freeFrom) continue;
        const double v = values[k];
        std::string label;
        if (formatTime) label = formatTime(v);
        else {
            char buf[48];
            std::snprintf(buf, sizeof buf, "%g%s", std::fabs(v) < 1e-15 * std::max(1.0, std::fabs(to - from)) ? 0.0 : v, units.c_str());
            label = buf;
        }
        const int end = c + 1 + columns(label);
        bool blocked = false;
        for (std::size_t m = 0; m < marks.size(); ++m) blocked |= marks[m] >= c && marks[m] <= end;
        p.put(lw + c, ay, 0x2575, t.dim);  // ╵
        if (!blocked && end <= traceW) {
            p.text(lw + c + 1, ay, label, t.dim);
            freeFrom = end + 1;
        }
    }
    for (std::size_t k = 0; k < cursors.size(); ++k) {
        const int c = columnOf(cursors[k].t);
        if (c < 0 || c >= traceW) continue;
        p.put(lw + c, ay, 0x25B2, cursors[k].color, Bold);  // ▲
        if (!cursors[k].label.empty() && c + 1 + columns(cursors[k].label) <= traceW)
            p.text(lw + c + 1, ay, cursors[k].label, cursors[k].color, t.background, Bold);
    }
}

void LogicView::select(int index) {
    if (index == selected) return;
    selected = index;
    std::function<void(int)> cb = onSelect;  // (a copy: the callback may change the channels)
    if (cb) cb(index);
}

bool LogicView::handle(const Event& e) {
    if (e.type == terminal::EventType::Key) {
        const int n = static_cast<int>(channels.size());
        if (e.key == terminal::KeyUp || e.key == terminal::KeyDown) {
            const int dir = e.key == terminal::KeyUp ? -1 : 1;
            int i = selected < 0 || selected >= n ? (dir > 0 ? -1 : n) : selected;
            for (i += dir; i >= 0 && i < n; i += dir)
                if (!channels[static_cast<std::size_t>(i)].hidden) {
                    select(i);
                    return true;
                }
            return selected >= 0;  // at an end: keep the key
        }
        if (e.key == terminal::KeyEnter && selected >= 0 && selected < n) {
            std::function<void(int)> cb = onActivate;
            if (cb) cb(selected);
            return static_cast<bool>(cb);
        }
        return false;
    }
    if (e.type != terminal::EventType::Mouse) return false;
    const Rect tr = traceArea();
    const bool wheel = e.button == terminal::MouseButton::WheelUp || e.button == terminal::MouseButton::WheelDown;
    if (e.x < tr.x) {  // the label column
        if (wheel) {
            const int n = static_cast<int>(channels.size());
            top = std::max(0, std::min(std::max(0, n - 1), top + (e.button == terminal::MouseButton::WheelUp ? -1 : 1)));
            return true;
        }
        if (e.button != terminal::MouseButton::Left || e.action != terminal::MouseAction::Press) return false;
        const int ch = channelAt(e.y);
        if (ch < 0 || e.y >= tr.height) return false;
        if (ch == selected) {
            std::function<void(int)> cb = onActivate;
            if (cb) cb(ch);
        } else
            select(ch);
        return true;
    }
    const int ch = e.y < tr.height ? channelAt(e.y) : -1;
    if (e.button == terminal::MouseButton::Left && e.action == terminal::MouseAction::Press && ch >= 0) select(ch);
    std::function<void(double, int, const Event&)> cb = onMouse;
    if (cb) {
        cb(timeAt(e.x - tr.x), ch, e);
        return true;
    }
    return ch >= 0 && e.button == terminal::MouseButton::Left;
}

}  // namespace ui
}  // namespace gfx
