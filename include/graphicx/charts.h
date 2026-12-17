// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   include/graphicx/charts.h
//
//  What this file does
//  -------------------
//  More chart widgets, next to the Plot, Waterfall, Meter, Sparkline and
//  BarChart of widgets.h:
//
//    gfx::ui::Heatmap  a grid of values shown as colours (a colormap): two
//                      data rows per character cell (half blocks), optional
//                      row and column labels, a colour scale, a fixed or
//                      automatic value range, and callbacks with the data
//                      cell under the mouse (hover and click).  Use it for
//                      activity grids, band-occupancy charts, matrices,
//                      temperature maps ...
//    gfx::ui::Gauge    a round dial drawn with braille dots (2 x 4 dots per
//                      cell): an arc from min to max with good / warn / bad
//                      zones, either a needle or a filled arc for the value,
//                      and the value and a label written in the middle.
//    gfx::ui::Scatter  points on a plane in braille dots, coloured by how
//                      many fall on each dot (a colormap), with optional
//                      reference marks: constellation diagrams (I/Q), x-y
//                      plots of measurements, clusters.
//    gfx::ui::Timeline lanes of coloured spans along a time axis (what
//                      happened when), with labels, a cursor, and the span
//                      under a click selected (onSelect).
//    gfx::ui::LogicView a logic analyzer / multi-channel oscilloscope: one
//                      lane per channel along a shared time axis; digital
//                      channels as levels, edges and activity shading,
//                      analog ones as braille traces; a label column with
//                      per-channel measurements, a division grid, cursors,
//                      a selected channel (↑/↓, clicks) and the time under
//                      the pointer for clicks, drags and the wheel.
//
//  Example
//  -------
//      using namespace gfx::ui;
//      Heatmap usage;
//      usage.setData(24, 7, hoursByDay)            // 24 columns, 7 rows
//           .setRowLabels({"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"})
//           .setRange(0, 100)
//           .setColormap(gfx::Colormap::Inferno);
//      usage.onClick = [](int column, int row) { ... };
//
//      Gauge cpu;
//      cpu.setRange(0, 100).setZones(70, 90).setLabel("CPU").setUnits("%");
//      cpu.setValue(42);
//
//      app.setLayout(row().add(usage, flex()).add(cpu, fixed(20)));
//
//  How it fits in
//  --------------
//  Both are ordinary Widgets (widgets.h): put them in a layout (layout.h)
//  or place them by hand, the App draws them with its Theme.  Colours come
//  from the theme unless set (setColormap, the zone colours of the theme).
//  To get them as pictures, use export.h's screenshotWidget().
//
//  Contributing
//  ------------
//  C++11 only, no allocations in draw() beyond small temporaries.  Keep
//  every setter chainable (returns *this) and every public member
//  documented here: the documentation is written from these comments.
//  tests/test_export.cpp checks both widgets through a TestScreen.
// ============================================================================
#ifndef GRAPHICX_CHARTS_H
#define GRAPHICX_CHARTS_H

#include <functional>
#include <string>
#include <vector>

#include "widgets.h"

namespace gfx {
namespace ui {

// ----------------------------------------------------------------- Heatmap --

// A grid of numbers drawn as colours.  The data has dataColumns() x
// dataRows() values, stored row by row (the top row first).  Every
// character cell shows two data rows (the upper one as the "▀" foreground,
// the lower one as the background), so a 24 x 7 grid needs 24 x 4 cells
// plus the labels.  The grid is stretched to fill the widget (or each data
// column gets setCellWidth() cells).
//
// Layout inside the widget, left to right / top to bottom:
//   [row labels][the colour grid]
//               [column labels]        (when set)
//               [lo ▀▀scale▀▀ hi]      (when showScale)
class Heatmap : public Widget {
public:
    Heatmap();

    // ---- data
    // Replaces the whole grid: `values` has columns * rows numbers, row by
    // row, top row first (missing numbers count as NaN, extra ones are
    // ignored).  NaN values are drawn in the theme's panel colour ("no
    // data").
    Heatmap& setData(int columns, int rows, const std::vector<double>& values);
    // Changes the grid size, keeping the values that still fit (new cells
    // are NaN).
    Heatmap& resizeData(int columns, int rows);
    // One value (ignored outside the grid).
    Heatmap& setValue(int column, int row, double value);
    // One value, or NaN outside the grid.
    double value(int column, int row) const;
    // Size of the grid in data cells.
    int dataColumns() const { return columns_; }
    int dataRows() const { return rows_; }
    // All values, row by row (top row first).
    const std::vector<double>& values() const { return values_; }

    // ---- colours
    // The values mapped to the colormap's ends.  lo == hi (the default
    // 0, 0) means automatic: the smallest and largest value in the grid.
    Heatmap& setRange(double lo, double hi) {
        low = lo;
        high = hi;
        return *this;
    }
    // Automatic range again (same as setRange(0, 0)).
    Heatmap& setAutoRange() { return setRange(0, 0); }
    // A fixed colormap instead of the theme's (Theme::colormap).
    Heatmap& setColormap(Colormap m) {
        map = m;
        useThemeMap = false;
        return *this;
    }
    // Follow the theme's colormap again (the default).
    Heatmap& setThemeColormap() {
        useThemeMap = true;
        return *this;
    }
    // The range actually used to colour the grid (setRange, or the data's
    // minimum and maximum; lo < hi always).
    void range(double& lo, double& hi) const;
    // The colour a value gets with this theme (the colormap at the value's
    // place between the range ends; the panel colour for NaN).
    Rgb colorOf(double value, const Theme& theme) const;

    // ---- labels and scale
    // Text left of the rows (one per data row, top first).  The label of
    // a data row is written on the cell row that shows it; labels that
    // would share a cell row with the previous one are skipped.
    Heatmap& setRowLabels(const std::vector<std::string>& labels) {
        rowLabels = labels;
        return *this;
    }
    // Text below the grid (one per data column), centred under the column;
    // labels that would overlap the previous one are skipped.
    Heatmap& setColumnLabels(const std::vector<std::string>& labels) {
        columnLabels = labels;
        return *this;
    }
    // Shows (or hides) the colour scale row at the bottom: the low value,
    // a gradient of the colormap and the high value.
    Heatmap& setShowScale(bool on = true) {
        showScale = on;
        return *this;
    }
    // Cells per data column: 0 (default) stretches the grid over the whole
    // width; n gives every data column exactly n cells (left aligned).
    Heatmap& setCellWidth(int cells) {
        cellWidth = cells;
        return *this;
    }
    // How the numbers of the scale (and onHover users) are written;
    // default "%.4g".
    Heatmap& setFormat(std::function<std::string(double)> f) {
        format = f;
        return *this;
    }

    // ---- mouse
    // Called when the mouse moves over the widget (needs a terminal that
    // reports motion) with the data cell under it, or -1, -1 when over the
    // labels / scale.
    std::function<void(int column, int row)> onHover;
    // Called on a left click on a data cell.
    std::function<void(int column, int row)> onClick;
    // The data cell at a widget-local cell position (x, y).  Each cell
    // shows two data rows; `upperHalf` picks the upper one (the default) or
    // the lower one.  False when (x, y) is not on the grid.
    bool cellAt(int x, int y, int& column, int& row, bool upperHalf = true) const;
    // The last cell reported to onHover (-1, -1 before / outside).
    int hoverColumn() const { return hoverColumn_; }
    int hoverRow() const { return hoverRow_; }

    // ---- geometry
    // Where the colour grid is, in widget-local cells (without the labels
    // and the scale).
    Rect gridArea() const;
    // Width of the grid's natural size: one cell per data column (or
    // cellWidth), plus the row labels; height: data rows / 2 plus the
    // label and scale rows.
    Extent preferredSize(int availableWidth, int availableHeight) const;

    // ---- the fields behind the setters (may also be set directly)
    double low, high;                       // value range (equal = automatic)
    bool useThemeMap;                       // theme colormap (default) or `map`
    Colormap map;                           // used when !useThemeMap
    std::vector<std::string> rowLabels;     // one per data row (optional)
    std::vector<std::string> columnLabels;  // one per data column (optional)
    bool showScale;                         // colour scale row (default false)
    int cellWidth;                          // cells per data column (0 = stretch)
    std::function<std::string(double)> format;  // number format of the scale

    void draw(Painter& p, const Theme& t, bool focused);
    bool handle(const Event& e);

private:
    int labelWidth() const;
    int extraRows() const;
    int columns_, rows_;
    std::vector<double> values_;
    int hoverColumn_, hoverRow_;
};

// ------------------------------------------------------------------- Gauge --

// A round dial: an arc of braille dots from `min` (lower left) clockwise
// over the top to `max` (lower right), `sweep` degrees long (default 240).
// The arc is coloured by zones (theme good below warnAt, warn from warnAt,
// bad from badAt).  The value is shown either as a needle from the centre
// (Needle, default) or as the lit part of a thick arc (Arc).  The value
// (formatted, plus units) is written in the middle and the label below it;
// min and max are written under the ends of the arc when there is room.
//
// Braille dots are square (a cell is 2 dots wide, 4 dots tall), so the dial
// is round on screen.  A gauge looks best at 16 x 7 cells or larger
// (preferredSize asks for 20 x 8).
class Gauge : public Widget {
public:
    // How the value is shown.
    enum class Style {
        Needle,  // the arc shows the zones; a needle points at the value
        Arc      // a thick arc lit from min up to the value (dim beyond)
    };

    Gauge();

    // ---- value
    Gauge& setRange(double lo, double hi) {
        min = lo;
        max = hi;
        return *this;
    }
    // The current value (clamped to min..max when drawn; NaN shows no
    // needle / no lit arc and "-" as the text).
    Gauge& setValue(double v) {
        value = v;
        return *this;
    }
    // Zone starts (values): from warnAt on the arc is in the theme's warn
    // colour, from badAt in the bad colour.  NaN (default) = no such zone.
    // For "low is bad" dials (a battery) set reversed = true: then values
    // at or BELOW warnAt / badAt are warn / bad.
    Gauge& setZones(double warn, double bad) {
        warnAt = warn;
        badAt = bad;
        return *this;
    }
    Gauge& setReversed(bool on = true) {
        reversed = on;
        return *this;
    }

    // ---- text
    Gauge& setLabel(const std::string& s) {
        label = s;
        return *this;
    }
    // Written right after the number ("%", " dB", " rpm").
    Gauge& setUnits(const std::string& s) {
        units = s;
        return *this;
    }
    // How the value is written (default "%.4g"); also used for min / max.
    Gauge& setFormat(std::function<std::string(double)> f) {
        format = f;
        return *this;
    }
    // The text when the value is NaN (default "-"; e.g. "SWR -" when the
    // label has no room).
    Gauge& setNoValue(const std::string& s) {
        noValue = s;
        return *this;
    }
    // Shows min and max under the arc's ends (default true).
    Gauge& setShowLimits(bool on = true) {
        showLimits = on;
        return *this;
    }

    // ---- look
    Gauge& setStyle(Style s) {
        style = s;
        return *this;
    }
    // Arc length in degrees, 30..360 (default 240: open at the bottom).
    Gauge& setSweep(double degrees) {
        sweep = degrees;
        return *this;
    }
    // Tick marks inside the arc: `count` divisions (0 = none, default 0).
    Gauge& setTicks(int count) {
        ticks = count;
        return *this;
    }
    // A fixed colour for the needle / lit arc instead of the zone colour.
    Gauge& setColor(Rgb c) {
        useColor = true;
        color = c;
        return *this;
    }

    // ---- typing the value (D15; off by default: a gauge that shows a
    // measurement stays read-only)
    // A click on the value, Enter, or a digit typed while focused opens it
    // for editing; Enter takes it only when check() accepts it (then
    // `value` is set and onChange runs); a refused entry stays, in the bad
    // colour, its reason in the label's place; Esc cancels.
    Gauge& setEditable(bool on = true) {
        editable = on;
        if (!on) cancelEdit();
        return *this;
    }
    Gauge& setOnChange(std::function<void(double)> f) {
        onChange = f;
        return *this;
    }
    // The program's own check of a typed number already in range: why it
    // is refused ("only whole numbers"), or "" to accept it.
    Gauge& setValidator(std::function<std::string(double)> f) {
        validator = f;
        return *this;
    }
    // Checks `text` as a typed value: "" and the number in `out`, or why it
    // is refused ("not a number", "below 0", "above 100", the validator's
    // reason).  Accepted: an optional sign, digits with at most one point
    // ("." or ","), then optionally the units; spaces and the units' case
    // ignored; finite; min <= v <= max (whichever is larger).
    std::string check(const std::string& text, double& out) const;
    bool editing() const { return editing_; }
    const std::string& editText() const { return edit_; }
    const std::string& editError() const { return error_; }  // why the last Enter was refused ("" = none)
    void beginEdit();      // the current number filled in
    void cancelEdit();
    bool commitEdit();     // true: taken (value set, onChange run)

    // ---- helpers
    // The text drawn in the middle (formatted value + units).
    std::string valueText() const;
    // The zone colour a value gets with this theme (good / warn / bad).
    Rgb zoneColor(double v, const Theme& theme) const;
    // The value as a fraction 0..1 of the range (clamped; NaN stays NaN).
    double fraction() const;

    Extent preferredSize(int availableWidth, int availableHeight) const;
    bool focusable() const { return editable && enabled; }
    void draw(Painter& p, const Theme& t, bool focused);
    bool handle(const Event& e);

    // ---- the fields behind the setters (may also be set directly)
    double min, max, value;   // range and value (defaults 0, 100, 0)
    bool editable;            // the value can be typed (default false)
    std::function<void(double)> onChange;               // a typed value was taken
    std::function<std::string(double)> validator;       // the program's own check ("" = accept)
    double warnAt, badAt;     // zone starts (NaN = none)
    bool reversed;            // low values are the bad ones
    std::string label, units;
    std::string noValue;      // the text for a NaN value (default "-")
    std::function<std::string(double)> format;
    bool showLimits;
    Style style;
    double sweep;
    int ticks;
    bool useColor;
    Rgb color;

private:
    bool editing_;
    std::string edit_, error_;
    int valueRow_;  // the row the value was last drawn on (-1 = not yet)
    static const std::size_t kMaxEdit = 32;  // characters typed at most
    static const int kEditDecimals = 6;      // decimals in the number filled in at most
};

// ---------------------------------------------------------------- Scatter --

// Points on a plane, drawn with braille dots (2 x 4 per cell).  A dot hit
// by more points is drawn hotter (colormap), so clouds show their density.
//
//     Scatter iq;
//     iq.setTitle("16QAM").setRange(1.5).setReferences(ideal);
//     iq.points = received;            // or setPoints(...)
class Scatter : public Widget {
public:
    struct Point {
        double x, y;
    };
    Scatter();

    // A ring around (x, y): an accuracy circle (CEP, 2DRMS), a tolerance.
    struct Circle {
        Circle() : x(0), y(0), radius(0), color(rgb(255, 255, 255)), useColor(false) {}
        Circle(double cx, double cy, double r, const std::string& text = std::string())
            : x(cx), y(cy), radius(r), color(rgb(255, 255, 255)), useColor(false), label(text) {}
        double x, y, radius;
        Rgb color;          // default: the theme's dim colour
        bool useColor;
        std::string label;  // written just outside the ring, upper right
    };
    std::vector<Point> points;      // the data
    std::vector<Point> references;  // ideal positions, drawn as small crosses
    std::vector<Circle> circles;    // drawn under the points; count in range fitting
    double range;                   // half-width of the square shown around (0, 0); 0 = fitted to the points
    bool axes;                      // a dim cross through (0, 0)
    bool density;                   // colour by count (default); false: one colour
    Colormap colormap;              // for density (default Inferno)
    Rgb color;                      // single colour (density false); default: the theme's accent
    bool useColor;
    std::string title;              // written top-left (empty: none)

    Scatter& setPoints(const std::vector<Point>& p) { points = p; return *this; }
    Scatter& setReferences(const std::vector<Point>& r) { references = r; return *this; }
    Scatter& setCircles(const std::vector<Circle>& c) { circles = c; return *this; }
    Scatter& setRange(double halfWidth) { range = halfWidth; return *this; }
    Scatter& setAxes(bool on = true) { axes = on; return *this; }
    Scatter& setDensity(bool on = true) { density = on; return *this; }
    Scatter& setColormap(Colormap m) { colormap = m; return *this; }
    Scatter& setColor(Rgb c) { color = c; useColor = true; return *this; }
    Scatter& setTitle(const std::string& s) { title = s; return *this; }

    // The square drawn keeps its aspect: about 1 cell wide per 2 dots across
    // and 4 down (terminal cells are about twice as tall as wide).
    Extent preferredSize(int availableWidth, int availableHeight) const;
    void draw(Painter& p, const Theme& t, bool focused);
};

// -------------------------------------------------------------- PolarPlot --

// A sky plot: the half sphere seen from above, zenith in the middle, the
// horizon at the edge, north up and east right (as a map).  Rings at
// chosen elevations, a dim ring at the elevation mask, N E S W around.
// Markers are labels (a satellite's number) placed at their azimuth and
// elevation, each in its own colour; a marker may carry a trail (its path
// over the last minutes) drawn as braille dots.  A click on a marker
// selects it.
//
//     PolarPlot sky;
//     sky.setMask(10).setTitle("Sky");
//     sky.markers.push_back(PolarPlot::Marker(262, 41, "25", green));
//     sky.onSelect = [&](int i) { pick(sky.markers[i].label); };
class PolarPlot : public Widget {
public:
    struct Marker {
        Marker() : azimuth(0), elevation(0), color(rgb(255, 255, 255)), useColor(false), filled(true) {}
        Marker(double az, double el, const std::string& text, Rgb c)
            : azimuth(az), elevation(el), label(text), color(c), useColor(true), filled(true) {}
        double azimuth, elevation;  // degrees: azimuth from north through east, elevation above the horizon
        std::string label;
        Rgb color;                  // default: the theme's accent
        bool useColor;
        bool filled;                // false: drawn dim (a predicted, not received, position)
        struct Step {
            double azimuth, elevation;
        };
        std::vector<Step> trail;    // oldest first; dots
    };
    PolarPlot();

    std::vector<Marker> markers;
    std::vector<double> rings;  // elevations of the rings, degrees (default 30, 60)
    double mask;                // elevation mask, degrees (NaN or <= 0: none)
    int selected;               // index into markers (-1: none), drawn reversed
    std::string title;          // written top-left
    std::function<void(int)> onSelect;

    PolarPlot& setMask(double degrees) { mask = degrees; return *this; }
    PolarPlot& setTitle(const std::string& s) { title = s; return *this; }

    // Cell of a direction inside a widget of the current bounds (false:
    // below the horizon or not drawable).  Public for tests and tooltips.
    bool cellOf(double azimuth, double elevation, int& x, int& y) const;
    // The marker drawn at local cell (x, y), or -1.
    int markerAt(int x, int y) const;

    // Round on screen: about twice as many columns as rows.
    Extent preferredSize(int availableWidth, int availableHeight) const;
    void draw(Painter& p, const Theme& t, bool focused);
    bool handle(const Event& e);

private:
    struct Geometry {
        int x0, y0, cols, rows;  // the square of dots, in cells
        double cx, cy, radius;   // in dots
    };
    Geometry geometry(int width, int height) const;
    bool dotOf(const Geometry& g, double azimuth, double elevation, double& dx, double& dy) const;
};

// --------------------------------------------------------------- Timeline --

// What happened when: lanes (rows) of coloured spans along a time axis.
//
//     Timeline tl;
//     tl.lanes = {"data", "control", "tone"};
//     tl.spans.push_back(Timeline::Span(2.9, 4.1, 0, "L2 beacon"));
//     tl.onSelect = [](int i) { ... };     // a click on a span
class Timeline : public Widget {
public:
    struct Span {
        Span() : start(0), end(0), lane(0), color(rgb(0, 0, 0)), useColor(false) {}
        Span(double s, double e, int l, const std::string& text) : start(s), end(e), lane(l), color(rgb(0, 0, 0)), useColor(false), label(text) {}
        double start, end;  // in the axis's units (seconds, say)
        int lane;
        Rgb color;          // default: the theme's accent
        bool useColor;
        std::string label;  // written on the span when it fits
    };
    Timeline();

    std::vector<std::string> lanes;  // lane names, drawn in a column on the left
    std::vector<Span> spans;
    double from, to;                 // the axis; from == to: fitted to the spans
    double cursor;                   // a marker line (NaN: none), e.g. "now"
    int selected;                    // index into spans (-1: none), drawn highlighted
    std::string units;               // written after the axis numbers ("s")
    std::function<void(int)> onSelect;  // a click on a span (its index)

    Timeline& setRange(double a, double b) { from = a; to = b; return *this; }
    Timeline& setCursor(double c) { cursor = c; return *this; }
    Timeline& setUnits(const std::string& u) { units = u; return *this; }

    // Rows: one per lane and one for the axis.
    Extent preferredSize(int availableWidth, int availableHeight) const;
    bool focusable() const { return false; }
    void draw(Painter& p, const Theme& t, bool focused);
    bool handle(const Event& e);

private:
    int labelColumns() const;
    void axis(double& a, double& b) const;
    int spanAt(int x, int y) const;
};

// A logic analyzer / multi-channel oscilloscope view.  Every channel is a
// lane of `rows` cells along one time axis [from, to] (seconds, say),
// with its name and an info text (measurements) in a label column on the
// left.  The program gives each channel its samples, spread evenly over
// the axis (ideally traceColumns() of them, one per column; any number
// is resampled):
//
//   digital  values >= 0.5 are high, < 0.5 low, NaN no data.  A high
//            level is a raised bar (▀ on the lane's top row), a low one a
//            baseline (▁ on its bottom row), an edge │ across the lane,
//            and more changes than fit in a column (`changes` >= 3, or
//            several level flips among the samples of one column) the
//            shade ▒: activity faster than the time per column.
//   analog   a braille trace scaled into the lane between lo and hi
//            (lo == hi: fitted to the values), with the low and high
//            ends of every dot column joined (the envelope when the
//            samples are denser than the dots).
//
// Also: a grid of `divisions` (tinted columns), cursors (tinted columns
// with a ▲ and a label on the axis row), the selected channel highlighted
// (↑/↓ while focused, a click on a lane; onSelect), Enter or a click on
// the selected label (onActivate), and clicks / drags / wheel over the
// traces reported with the time under the pointer (onMouse: cursors,
// zoom, pan).  When the lanes do not fit, the view scrolls to keep the
// selected channel in sight (the wheel over the labels scrolls too).
//
//     LogicView scope;
//     scope.setRange(-0.001, 0).setUnits("s");
//     LogicView::Channel d6("D6");
//     d6.values = levels;              // 0 / 1 per column
//     d6.info = "976Hz 25%";
//     scope.channels.push_back(d6);
//     LogicView::Channel a0("A0", true);
//     a0.rows = 3;
//     a0.values = volts;
//     scope.channels.push_back(a0);
//     scope.cursors.push_back(LogicView::Cursor(-0.0005, theme.warn, "A"));
class LogicView : public Widget {
public:
    struct Channel {
        Channel() : analog(false), rows(1), lo(0), hi(0), color(rgb(255, 255, 255)), useColor(false), hidden(false) {}
        explicit Channel(const std::string& n, bool isAnalog = false)
            : name(n), analog(isAnalog), rows(isAnalog ? 2 : 1), lo(0), hi(0), color(rgb(255, 255, 255)), useColor(false), hidden(false) {}
        std::string name;                     // in the label column, bold
        std::string info;                     // after the name, dim, cut to fit (measurements)
        bool analog;                          // false: digital levels; true: a trace
        std::vector<float> values;            // samples spread evenly over [from, to]; NaN: no data
        std::vector<std::uint16_t> changes;   // digital, optional (same size as values): level
                                              // changes inside each sample (>= 3: activity)
        int rows;                             // lane height in cells (default 1; analog 2)
        double lo, hi;                        // analog range; lo == hi: fitted to the values
        Rgb color;                            // the trace colour when useColor
        bool useColor;                        // default false: the theme's accent
        bool hidden;                          // not drawn, takes no lane, not selectable
    };
    struct Cursor {                           // a time marked across every lane
        Cursor(double at = 0, Rgb c = rgb(255, 255, 255), const std::string& text = std::string())
            : t(at), color(c), label(text) {}
        double t;
        Rgb color;
        std::string label;                    // on the axis row, after a ▲
    };
    LogicView();

    std::vector<Channel> channels;
    std::vector<Cursor> cursors;
    double from, to;          // the time axis (default -1 .. 0); from >= to draws no traces
    int divisions;            // grid divisions across the traces (default 10; 0: no grid)
    std::string units;        // after the axis numbers ("s")
    std::function<std::string(double)> formatTime;  // axis labels (default: %g and units)
    int selected;             // highlighted channel, index into channels (-1: none)
    int labelWidth;           // label column in cells; 0: fitted to names and infos, at most 2/5 of the width
    bool showAxis;            // the time axis on the last row (default true)
    int top;                  // first channel shown when the lanes do not fit (kept up to date by draw)
    std::function<void(int)> onSelect;    // the selection moved (↑/↓, a click)
    std::function<void(int)> onActivate;  // Enter, or a click on the selected channel's label
    // Clicks, drags and wheel over the trace area: the time under the
    // pointer and the channel of the lane under it (-1: the axis row).
    std::function<void(double t, int channel, const Event& e)> onMouse;

    LogicView& setRange(double a, double b) { from = a; to = b; return *this; }
    LogicView& setUnits(const std::string& u) { units = u; return *this; }
    LogicView& setDivisions(int n) { divisions = n; return *this; }

    // Where the traces are, in widget-local cells (right of the labels,
    // above the axis), and how many columns that is now.
    Rect traceArea() const;
    int traceColumns() const { return traceArea().width; }
    double timeAt(int column) const;      // the time at the middle of a trace column
    int columnOf(double t) const;         // the trace column of a time (may be outside)
    int channelAt(int y) const;           // the channel of a local row (-1: none)

    // Every visible lane and the axis row; width as offered.
    Extent preferredSize(int availableWidth, int availableHeight) const;
    bool focusable() const { return enabled; }
    void draw(Painter& p, const Theme& t, bool focused);
    bool handle(const Event& e);

private:
    int labelColumns(int width) const;
    void keepSelectedVisible(int laneRows);
    void drawDigital(Painter& p, const Theme& t, const Channel& c, int x0, int y0, int w, Rgb color) const;
    void drawAnalog(Painter& p, const Channel& c, int x0, int y0, int w, Rgb color) const;
    void select(int index);
};

}  // namespace ui
}  // namespace gfx

#endif
