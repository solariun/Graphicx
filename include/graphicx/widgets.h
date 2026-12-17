// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   include/graphicx/widgets.h
//
//  What this file does
//  -------------------
//  The widget layer of the user interface toolkit, on top of ui.h:
//
//    gfx::ui::App        owns the screen Surface and Display, the Theme, the
//                        widgets (in layers: normal, then popups/modals),
//                        keyboard focus (Tab / Shift+Tab, click), mouse
//                        routing (press, drag capture, wheel), global key
//                        bindings, and produces each frame's output.
//    gfx::ui::Widget     base class: bounds, visible, enabled, focusable,
//                        draw(), handle().
//
//  Controls (interactive)
//    Button, Toggle (check box), RadioGroup / segmented buttons, Slider,
//    TextInput, ListBox, Table, Tabs, Menu (popup), Dialog (modal message
//    with buttons)
//
//  Displays
//    Label, Panel (titled frame), Separator, Splitter (a bar the mouse
//    drags to share space between two panes: layout.h's split()), StatusBar, Led, Spinner,
//    ProgressBar, Meter (segmented level meter with peak hold, zones and a
//    scale: S-meters, VU meters), Sparkline, BarChart, Plot (line/area
//    chart with axes, grid, several series, vertical markers and shaded
//    bands: oscilloscopes, spectrum analysers), Waterfall (scrolling
//    spectrogram with a colormap), BigText (large text from the built-in
//    fonts), ImageView (any gfx::Image)
//
//  Example
//  -------
//      gfx::terminal::Session session;
//      session.enableMouse(true);
//      gfx::ui::App app(gfx::theme("amber"));
//      gfx::ui::Button quit("Quit");
//      quit.onPress = [&]() { app.quit(); };
//      gfx::ui::Slider volume("Volume", 0, 100, 50);
//      app.add(volume);
//      app.add(quit);
//      app.onLayout = [&](const gfx::Rect& screen) {
//          volume.bounds = gfx::rect(2, 2, 40, 1);
//          quit.bounds = gfx::rect(2, 4, 10, 1);
//      };
//      app.run(session);              // until app.quit() or Ctrl+C
//
//  How it fits in
//  --------------
//  Widgets are plain objects owned by the program; the App only keeps
//  pointers (add() / remove()).  Positions are set by the program (usually
//  in App::onLayout with the ui::split* helpers).  Programs with their own
//  main loop call App::dispatch(event) and App::frame(out) instead of run().
//
//  Lifetimes and callbacks
//  -----------------------
//  * A widget may be destroyed before or after its App: whichever goes
//    first detaches the other (Widget::~Widget removes it, App::~App
//    forgets every widget it was given).
//  * Callbacks (onPress, onPick, onClose, actions, timers, key bindings)
//    may replace themselves, open other dialogs, add or cancel timers,
//    replace actions or clear a Form / Toolbar: the library runs a copy of
//    the std::function and touches nothing of the caller after it.  Do not
//    destroy a widget from inside its own callback otherwise (defer it with
//    App::after(0, ...)).
//
//  Contributing
//  ------------
//  * Run a callback stored in an object as a copy (`std::function<...> f =
//    onX; f(...)`) and return right after it when the callback may destroy
//    or reconfigure that object.
//  * Every pointer the App keeps (focus, capture, popups, focusBefore_) is
//    cleared in remove(); keep that list complete when adding one.
//  * Text from outside is drawn through Painter, which never stores control
//    characters (ui.h): don't bypass it.
// ============================================================================
#ifndef GRAPHICX_WIDGETS_H
#define GRAPHICX_WIDGETS_H

#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <limits>
#include <string>
#include <vector>

#include "color.h"
#include "terminal.h"
#include "ui.h"

namespace gfx {
namespace ui {

using terminal::Event;

class App;
class Layout;       // layout.h
class Actions;      // actions.h
class InputDialog;  // dialogs.h
class Dialog;

// ------------------------------------------------------------------ Widget --

class Widget {
public:
    Widget();
    virtual ~Widget();

    Rect bounds;   // in screen cells (set by the program's layout)
    bool visible;  // hidden widgets are neither drawn nor get events
    bool enabled;  // disabled widgets are drawn dimmed and get no events
    std::string tooltip;  // shown at the right of a StatusBar while this widget has the keys (optional)

    virtual bool focusable() const { return false; }
    // Whether a click gives it the keyboard focus (default true).  Toolbars
    // say no, so clicking them leaves the keys where they were.
    virtual bool focusOnClick() const { return focusable(); }
    // The size this widget would like, in cells, given the space on offer
    // (layouts call it for fit() sizes).  0 in a dimension = no
    // preference.  The default: 0 x 0, except where a widget knows better
    // (a Label its text, a Button its label, a Toolbar its rows ...).
    virtual Extent preferredSize(int availableWidth, int availableHeight) const;
    // Draws inside `p` (local coordinates, clipped to bounds).
    virtual void draw(Painter& p, const Theme& theme, bool focused) = 0;
    // Mouse events arrive with x / y relative to bounds.  Return true when
    // the event was used.
    virtual bool handle(const Event& event) {
        (void)event;
        return false;
    }

    App* app() const { return app_; }

private:
    friend class App;
    App* app_;
};

// --------------------------------------------------------------------- App --

// How a notice looks (App::notify).
enum class Tone { Normal, Good, Warn, Bad };

class App {
public:
    explicit App(const Theme& theme = gfx::theme("amber"));
    ~App();

    void setTheme(const Theme& theme) { theme_ = theme; }
    const Theme& theme() const { return theme_; }
    void setColorMode(ColorMode mode) { display_.setColorMode(mode); }

    // Widgets, drawn in the order added (later ones on top).  The App does
    // not own them.
    void add(Widget& widget);
    void remove(Widget& widget);
    // Popups / modal widgets (menus, dialogs): drawn last; while one is
    // open, keys go to it and clicks outside it close it (unless modal).
    void openPopup(Widget& widget, bool modal = false);
    // Closes it; the keyboard focus goes back to where it was before the
    // popup opened (whether it closed by a pick, Esc or a click outside).
    void closePopup(Widget& widget);
    // For containers that draw and route events to widgets of their own
    // (Form, ScrollView ...): gives `widget` this App (focus, popups,
    // timers, theme) without adding it to the drawn list.
    void adopt(Widget& widget);
    bool popupOpen() const { return !popups_.empty(); }
    // True while `widget` is added, adopted or a popup of this App.  Only
    // compares the pointer: safe to ask about a widget that may be gone.
    bool attached(const Widget* widget) const;

    void focus(Widget& widget);
    // No widget focused: keys go straight to the bindings / onUnhandled
    // (programs whose main view is not a widget, like a radio's tuning).
    void clearFocus() { focus_ = 0; }
    Widget* focused() const { return focus_; }
    // When false (default true), add() does not give the focus to the first
    // focusable widget.
    bool autoFocus;
    void focusNext(bool backwards = false);

    // Global keys, checked after the focused widget declined the key.
    void bindKey(int key, std::function<void()> action, bool ctrl = false, bool alt = false);
    // Called on every event nobody used (optional).
    std::function<void(const Event&)> onUnhandled;

    // Recomputes the layout on the next frame (called on resize).
    void relayout() { needLayout_ = true; }
    // Called with the screen rectangle when the size changes.
    std::function<void(const Rect& screen)> onLayout;
    // Called before widgets are drawn each frame (paint backgrounds, update
    // values) and after (overlays).
    std::function<void(Painter& p)> onDrawBackground;
    std::function<void(Painter& p)> onDrawOverlay;

    // Routes one event (keys, mouse, resize).  Returns true if used.
    bool dispatch(const Event& event);
    // Draws everything into the surface and appends the terminal update.
    void frame(std::string& out);
    // Forget what is on the terminal (after something else wrote to it).
    void invalidate() { display_.invalidate(); }

    // Simple main loop: frames at `fps`, events in between; returns after
    // quit() or Ctrl+C.  `onTick` (optional) runs before every frame.
    void run(terminal::Session& session, int fps = 30, std::function<void()> onTick = std::function<void()>());
    // The same with a terminal session of its own (alternate screen, mouse
    // on, everything restored on return): the whole program can be
    //     gfx::ui::App app;  ...add widgets...  app.run();
    void run(int fps = 30, std::function<void()> onTick = std::function<void()>());
    // run() without a Session also reports the pointer's movement with no
    // button held (hover; default false).
    bool mouseMotion;

    // ---- layout (layout.h): the widgets' places, recomputed every frame
    // (so hidden widgets collapse and sizes follow the window).  Widgets in
    // the tree are added to the App in tree order if they are not already.
    void setLayout(const Layout& root);
    // The screen: the terminal's size, or a fixed size (offscreen use,
    // tests: TestScreen); 0 x 0 = the terminal's again.
    void setScreenSize(int columns, int rows);
    Rect screen() const;

    // ---- time and timers.  now() is monotonic seconds (or the source set
    // with setTimeSource, e.g. a test's clock).  Timers run before frames.
    double now() const;
    void setTimeSource(std::function<double()> source);
    int every(double seconds, std::function<void()> action);  // returns an id
    int after(double seconds, std::function<void()> action);  // once
    void cancelTimer(int id);

    // ---- notices: a short message for a few seconds.  A StatusBar shows
    // it at its left; without one, it is drawn as a toast, bottom right.
    void notify(const std::string& text, double seconds = 4, Tone tone = Tone::Normal);
    bool noticeActive() const;
    const std::string& notice() const { return notice_; }
    Tone noticeTone() const { return noticeTone_; }

    // ---- actions (actions.h): named commands with an optional key, shown
    // in menus and toolbars with that key.  trigger() runs one by id.
    Actions& actions();
    bool trigger(const std::string& id);

    // ---- ready-made dialogs (dialogs.h), modal, centred:
    //   message:  a text and an OK button;
    //   ask:      a one-line answer (Enter / OK, Esc / Cancel); `validate`
    //             (optional) returns an error text to keep the dialog open;
    //   confirm:  Yes / No (onYes runs on Yes).
    void message(const std::string& title, const std::string& text, std::function<void()> onClose = std::function<void()>());
    void ask(const std::string& title, const std::string& label, const std::string& initial,
             std::function<void(const std::string&)> onOk, const std::string& hint = std::string(),
             std::function<std::string(const std::string&)> validate = std::function<std::string(const std::string&)>());
    void confirm(const std::string& title, const std::string& text, std::function<void()> onYes,
                 const std::string& yes = "Yes", const std::string& no = "No");

    // ---- an event filter, before anything else sees an event: return true
    // to swallow it (key recorders, global shortcuts, debugging).
    std::function<bool(const Event&)> eventFilter;

    // Widgets in drawing order (normal layer).
    const std::vector<Widget*>& widgets() const { return widgets_; }
    // Set by a StatusBar that showed the notice this frame (no toast then).
    void noticeShown() { noticeShown_ = true; }
    void quit() { quit_ = true; }
    bool quitting() const { return quit_; }

    Surface& surface() { return surface_; }
    Display& display() { return display_; }
    // Text input fields put the terminal cursor here while focused.
    void setCursor(int x, int y) {
        cursorWanted_ = true;
        cursorX_ = x;
        cursorY_ = y;
    }

private:
    struct Binding {
        int key;
        bool ctrl, alt;
        std::function<void()> action;
    };
    Widget* widgetAt(int x, int y);
    std::vector<Widget*> focusables() const;
    void runTimers();
    void drawToast(Painter& screen);
    struct Timer {
        int id;
        double due, period;  // period 0 = once
        std::function<void()> action;
    };

    Theme theme_;
    Surface surface_;
    Display display_;
    std::vector<Widget*> widgets_;
    std::vector<Widget*> popups_;
    std::vector<bool> modal_;
    std::vector<Widget*> focusBefore_;  // the focus when each popup opened
    std::vector<Widget*> known_;        // every widget whose app_ is this (detached in ~App)
    std::vector<Binding> bindings_;
    Widget* focus_;
    Widget* capture_;  // receives drags / release after a press
    bool needLayout_;
    bool quit_;
    bool cursorWanted_;
    int cursorX_, cursorY_;
    int fixedColumns_, fixedRows_;
    std::function<double()> timeSource_;
    std::vector<Timer> timers_;
    int nextTimer_;
    std::string notice_;
    double noticeUntil_;
    Tone noticeTone_;
    bool noticeShown_;
    std::unique_ptr<Layout> layout_;
    std::unique_ptr<Actions> actions_;
    std::unique_ptr<InputDialog> askDialog_;
    std::unique_ptr<Dialog> messageDialog_, confirmDialog_;
};

// ------------------------------------------------------------- displays --

class Label : public Widget {
public:
    explicit Label(const std::string& text = std::string(), Align align = Align::Left);
    std::string text;
    Align align;
    bool wrap;            // word-wrap over several rows (default false)
    bool useColor;        // color below instead of the theme's text color
    Rgb color;
    std::uint8_t attrs;
    Label& setText(const std::string& s) { text = s; return *this; }
    Label& setAlign(Align a) { align = a; return *this; }
    Label& setWrap(bool on = true) { wrap = on; return *this; }
    Label& setColor(Rgb c) { useColor = true; color = c; return *this; }
    Label& setAttrs(std::uint8_t a) { attrs = a; return *this; }
    Extent preferredSize(int availableWidth, int availableHeight) const;
    void draw(Painter& p, const Theme& t, bool focused);
};

// A titled frame; place child widgets inside inner() (or use
// layout.h's framed(panel, content)).
class Panel : public Widget {
public:
    explicit Panel(const std::string& title = std::string(), Border border = Border::Rounded);
    std::string title;
    Border border;
    bool filled;  // paint the theme's panel color inside (default true)
    std::function<void()> onTitleClick;  // a click on the top border (optional)
    Rect inner() const { return inset(bounds, 1); }
    Panel& setTitle(const std::string& s) { title = s; return *this; }
    void draw(Painter& p, const Theme& t, bool focused);
    bool handle(const Event& e);
};

class Separator : public Widget {
public:
    explicit Separator(bool vertical = false) : vertical(vertical) {}
    bool vertical;
    Extent preferredSize(int, int) const { return vertical ? extent(1, 0) : extent(0, 1); }
    void draw(Painter& p, const Theme& t, bool focused);
};

// A bar between two panes that the mouse drags to share the space between
// them.  Placed by layout.h's split(), which gives it the area split.
//   vertical: the panes side by side and the bar a column (dragged left /
//             right); else one above the other and the bar a row (dragged
//             up / down).
//   onBorder: the bar takes no cell of its own but lies on the first pane's
//             last row (column), its frame's bottom (right) border, so two
//             framed panels share the line between them.
// It draws a line (or, on a border, only a grip in its middle) that lights
// up while dragged.  fraction is the first pane's share of the room (the
// area less the bar); minFirst / minSecond are the cells each pane keeps.
// onChange runs when a drag ends, with the new fraction (to save it).
class Splitter : public Widget {
public:
    explicit Splitter(bool vertical = false);
    bool vertical;
    bool onBorder;
    double fraction;
    int minFirst, minSecond;
    std::function<void(double fraction)> onChange;
    bool dragging() const { return dragging_; }
    // The first pane's length when `room` cells are shared.
    int firstLength(int room) const;
    // Set by the layout: the whole area split, in screen cells.
    void setArea(const Rect& area) { area_ = area; }
    const Rect& area() const { return area_; }
    Extent preferredSize(int, int) const;
    void draw(Painter& p, const Theme& t, bool focused);
    bool handle(const Event& e);

private:
    Rect area_;
    bool dragging_;
    double before_;  // fraction when the drag started
};

// One row of segments: left-aligned, then right-aligned ones.
class StatusBar : public Widget {
public:
    struct Segment {
        std::string text;
        Rgb fg, bg;
        bool useColors;  // false = theme colors
    };
    std::vector<Segment> left, right;
    bool showNotices;   // the App's notice (App::notify) at the left (default true)
    bool showTooltips;  // the focused widget's tooltip at the right (default true)
    StatusBar() : showNotices(true), showTooltips(true) {}
    Extent preferredSize(int availableWidth, int) const { return extent(availableWidth, 1); }
    void clear() {
        left.clear();
        right.clear();
    }
    void addLeft(const std::string& text);
    void addLeft(const std::string& text, Rgb fg, Rgb bg);
    void addRight(const std::string& text);
    void addRight(const std::string& text, Rgb fg, Rgb bg);
    void draw(Painter& p, const Theme& t, bool focused);
};

// ● label: on (colored) / off (dim).
class Led : public Widget {
public:
    explicit Led(const std::string& label = std::string());
    std::string label;
    bool on;
    bool useColor;
    Rgb color;  // when useColor (default: theme good)
    Led& setOn(bool b) { on = b; return *this; }
    Led& setColor(Rgb c) { useColor = true; color = c; return *this; }
    Extent preferredSize(int, int) const { return extent(columns(label) + (label.empty() ? 1 : 2), 1); }
    void draw(Painter& p, const Theme& t, bool focused);
};

class Spinner : public Widget {
public:
    Spinner() : active(true), step_(0) {}
    std::string label;
    bool active;
    void draw(Painter& p, const Theme& t, bool focused);

private:
    unsigned step_;
};

class ProgressBar : public Widget {
public:
    ProgressBar() : value(0), showPercent(true) {}
    double value;  // 0..1
    bool showPercent;
    std::string label;  // drawn left of the bar
    ProgressBar& setValue(double v) { value = v; return *this; }
    Extent preferredSize(int, int) const { return extent(0, 1); }
    void draw(Painter& p, const Theme& t, bool focused);
};

// Level meter: a horizontal bar with colored zones, peak hold and a scale.
class Meter : public Widget {
public:
    Meter();
    double min, max;          // value range
    double value;             // current level
    double peak;              // peak marker (NaN = none); see holdPeak()
    double warnAt, badAt;     // zone starts (values); above = warn / bad colors
    std::string label;        // left of the bar ("S", "dB" ...)
    std::string valueText;    // right of the bar (e.g. "S9+10")
    // Scale marks drawn on the row below the bar when height >= 2.
    std::vector<std::pair<double, std::string> > scale;
    bool segmented;           // ▮▮▮ blocks instead of a smooth bar
    // Peak hold with decay: call each frame with the new value.
    void update(double newValue, double decayPerCall = 0.5);
    Meter& setRange(double lo, double hi) { min = lo; max = hi; return *this; }
    Meter& setZones(double warn, double bad) { warnAt = warn; badAt = bad; return *this; }
    Meter& setLabel(const std::string& s) { label = s; return *this; }
    Extent preferredSize(int, int) const { return extent(0, scale.empty() ? 1 : 2); }
    void draw(Painter& p, const Theme& t, bool focused);
};

class Sparkline : public Widget {
public:
    Sparkline() : min(0), max(0), useColor(false), color(rgb(255, 255, 255)) {}
    std::vector<double> values;  // newest last; drawn right-aligned
    double min, max;             // min == max: automatic range
    bool useColor;
    Rgb color;
    void push(double v, size_t keep = 256);
    Extent preferredSize(int, int) const { return extent(0, 1); }
    void draw(Painter& p, const Theme& t, bool focused);
};

class BarChart : public Widget {
public:
    BarChart() : min(0), max(0), barWidth(2), gap(1), reference(std::numeric_limits<double>::quiet_NaN()) {}
    struct Bar {
        Bar() : value(0), color(rgb(255, 255, 255)), useColor(false) {}
        Bar(const std::string& text, double v) : label(text), value(v), color(rgb(255, 255, 255)), useColor(false) {}
        Bar(const std::string& text, double v, Rgb c) : label(text), value(v), color(c), useColor(true) {}
        std::string label;
        double value;
        Rgb color;      // this bar's colour (useColor), else the theme's accent
        bool useColor;
    };
    std::vector<Bar> bars;
    double min, max;  // equal: automatic
    int barWidth, gap;
    double reference;  // a dim mark across the bars at this value (NaN: none), e.g. a threshold
    void draw(Painter& p, const Theme& t, bool focused);
};

// Line / area chart.  Series are drawn with braille dots (2x4 per cell),
// with optional axes (labels left and bottom) and grid lines.
class Plot : public Widget {
public:
    Plot();
    struct Series {
        std::vector<double> y;   // evenly spread over [xMin, xMax]
        Rgb color;
        bool fill;               // dots from the line down to the bottom
        bool useColor;           // false = theme accent
        Series() : color(rgb(255, 255, 255)), fill(false), useColor(false) {}
        Series(const std::vector<double>& values, bool filled = false)
            : y(values), color(rgb(255, 255, 255)), fill(filled), useColor(false) {}
        Series(const std::vector<double>& values, Rgb c, bool filled = false)
            : y(values), color(c), fill(filled), useColor(true) {}
        // All four fields in order, as the brace form {y, color, fill, useColor}
        // that older code uses.
        Series(const std::vector<double>& values, Rgb c, bool filled, bool ownColor)
            : y(values), color(c), fill(filled), useColor(ownColor) {}
    };
    struct Marker {              // vertical line at x, optional label on top
        double x;
        Rgb color;
        std::string label;
        Marker(double atX = 0, Rgb c = rgb(255, 255, 255), const std::string& text = std::string())
            : x(atX), color(c), label(text) {}
    };
    struct BandArea {            // shaded background between x0 and x1
        double x0, x1;
        Rgb color;
        BandArea(double from = 0, double to = 0, Rgb c = rgb(64, 64, 64)) : x0(from), x1(to), color(c) {}
    };
    struct Span {                // a labelled stretch of x, drawn in one strip row
        double x0, x1;
        Rgb color;
        std::string label;       // centred in the span when it fits
        Span(double from = 0, double to = 0, Rgb c = rgb(64, 64, 64), const std::string& text = std::string())
            : x0(from), x1(to), color(c), label(text) {}
    };
    std::vector<Series> series;
    std::vector<Marker> markers;
    std::vector<BandArea> bands;
    // Spans: one row at the top of the plot area (or the bottom), each its
    // colour, its label in a readable text colour; later spans over earlier
    // ones (a band plan along a spectrum).
    std::vector<Span> spans;
    bool spansAtBottom;
    // How the series are drawn: as each Series says (its fill), or all as a
    // thin dotted line, or all filled down to the bottom with dots, or
    // Shaded: a thin dotted line over a soft glow of its own colour (the
    // cells' background, strongest under the line and fading to the
    // bottom, blended into the theme's background) for every series that
    // has fill; the others a thin line.  Ascii: the same, with the line in
    // plain ASCII instead of braille dots (' - _ by the height inside the
    // cell, | joining steep steps), for terminals and fonts without
    // braille; the glow is the cells' background as in Shaded.  AsciiLine:
    // the ASCII line alone, the background untouched (as Line for braille).
    // Dots: the thin dotted line over a halftone of braille dots for every
    // series that has fill (a 4 x 4 Bayer screen, denser and brighter
    // higher up, as a fastfetch logo), the background untouched.
    enum class Style { AsSeries, Line, Filled, Shaded, Ascii, AsciiLine, Dots };
    Style style;
    // Marker labels on the bottom row instead of the top one.  When labels
    // and spans would share a row, the labels move one row inwards.
    bool markerLabelsAtBottom;
    double xMin, xMax, yMin, yMax;  // yMin == yMax: automatic y range
    bool showAxes, showGrid;
    int xTicks, yTicks;             // grid divisions
    std::function<std::string(double)> formatX, formatY;  // axis labels
    // Peak-preserving: when there are more points than dots, each dot
    // column shows the maximum of its points (spectra) instead of a sample.
    bool maxDecimation;
    // Automatic y range (yMin == yMax) options:
    //   symmetric  -m .. +m around 0 (oscilloscopes), with 15 % headroom;
    //   rangeFall  0 = follow the data at once; else the range grows at
    //              once and shrinks by this fraction per frame (0.05: calm);
    //   minSpan    the range never narrower than this (noise stays small).
    bool symmetric;
    double rangeFall;
    double minSpan;
    Plot& setXRange(double lo, double hi) { xMin = lo; xMax = hi; return *this; }
    Plot& setYRange(double lo, double hi) { yMin = lo; yMax = hi; return *this; }
    Plot& setAutoRange(bool symmetricAroundZero = false, double fall = 0.05, double minimumSpan = 0) {
        yMin = yMax = 0;
        symmetric = symmetricAroundZero;
        rangeFall = fall;
        minSpan = minimumSpan;
        return *this;
    }

    // Clicks / drags / wheel on the plot area, with the x value under the
    // pointer (and y value).
    std::function<void(double x, double y, const Event& e)> onMouse;

    // The plot area inside the axes, in widget-local cells.
    Rect plotArea() const;
    // x value at a local column (inverse of the drawing).
    double xAt(int column) const;
    int columnOf(double x) const;

    void draw(Painter& p, const Theme& t, bool focused);
    bool handle(const Event& e);

private:
    void drawAsciiSeries(Painter& p, const Rect& a, const Series& se, double lo, double hi, Rgb color,
                         std::vector<int>* top) const;
    double autoLo_, autoHi_;
    bool haveAuto_;
};

// Scrolling spectrogram: addRow() pushes a new line at the top (newest
// first); values are mapped through a colormap between low and high.
//
// Row marks: a horizontal line across a row (markRow) and short labels on
// a row (labelRow) belong to that row: they scroll down with it and drop
// off the bottom with it.  `rowsAgo` places them on an older row (0 = the
// newest), for things known a little after their moment.  Label text is
// drawn as it is (never parsed; control characters cannot reach a cell).
//
// Scale: with showScale the top cell row is a scale (scaleTicks divisions
// from scaleMin to scaleMax, labels from formatScale) and the picture is
// under it.
class Waterfall : public Widget {
public:
    Waterfall();
    double low, high;      // value range mapped to the colormap
    bool useThemeMap;      // theme colormap (default) or `map`
    Colormap map;
    std::vector<Plot::Marker> markers;  // vertical lines (x as a fraction 0..1)
    std::function<void(double fraction, const Event& e)> onMouse;  // x as 0..1
    bool showScale;        // the top cell row is a scale (default false)
    double scaleMin, scaleMax;
    int scaleTicks;        // divisions (default 4)
    std::function<std::string(double)> formatScale;  // a tick's label (default "%g")
    size_t maxMarks;       // row marks kept at most, oldest dropped (default 512)

    // A line across a row in `color`.  False (nothing kept) when that row
    // is not in the picture.
    bool markRow(Rgb color, int rowsAgo = 0);
    // `text` on a row, starting at x (a fraction 0..1 of the width), in
    // `color` over the theme's background.  False when the row is not in
    // the picture.
    bool labelRow(double x, const std::string& text, Rgb color, int rowsAgo = 0);
    void clearMarks();
    size_t markCount() const { return marks_.size(); }

    // values: any number of bins, spread over the width (max per pixel when
    // reducing).  Rows are 2 per cell (half blocks).
    void addRow(const std::vector<float>& values);
    void clear();
    // What is drawn: one pixel per column, two pixel rows per cell row,
    // newest at the top (the widget's own resolution).
    const Image& history() const { return history_; }
    // The raw rows as given to addRow(), newest first, when keepRows > 0
    // (default 0: none kept): for exports at any resolution (export.h).
    size_t keepRows;
    const std::deque<std::vector<float> >& rows() const { return rows_; }
    void draw(Painter& p, const Theme& t, bool focused);
    bool handle(const Event& e);

private:
    struct Mark {
        long long row;     // rowsAdded_ when its row was the newest, minus one
        bool line;         // a line across the row, else a label
        double x;
        std::string text;
        Rgb color;
    };
    void ensureSize();
    void ensureTable();
    void paintRow(int y, const std::vector<float>& values);  // into history_
    int pictureRows() const;                                 // cell rows under the scale
    bool addMark(const Mark& m, int rowsAgo);
    void dropOldMarks();
    std::deque<Mark> marks_;
    long long rowsAdded_;
    std::deque<std::vector<float> > rows_;
    Image history_;
    std::vector<Rgb> table_;
    Colormap tableMap_;
    bool hasTable_;
};

// Large text from the built-in bitmap fonts.  Font3x5 + Quadrants is 2
// cells per character and 3 rows; Font5x7 + HalfBlocks 6 x 4; scale n
// makes every font pixel n x n (1 ... kMaxScale; outside, the nearest).
class BigText : public Widget {
public:
    static const int kMaxScale = 8;
    explicit BigText(const std::string& text = std::string());
    std::string text;
    Font font;
    int scale;
    PixelMode mode;
    Align align;
    bool useColor;
    Rgb color;
    // Size in cells this text needs.
    void measure(int& width, int& height) const;
    BigText& setText(const std::string& s) { text = s; return *this; }
    Extent preferredSize(int, int) const {
        int w, h;
        measure(w, h);
        return extent(w, h);
    }
    void draw(Painter& p, const Theme& t, bool focused);
};

// Digits as an old seven-segment LCD: dark segments on a grey-green glass,
// the unlit ones faintly visible ("ghosts"), decimal points between the
// digits.  Upper half blocks give two pixel rows per cell: a margin row on
// top, then the digit, its segments separate bars that never touch (the
// corners stay glass; digits under 5 columns join them, to stay legible).  Each digit is digitWidth columns by digitHeight
// rows plus a gap; a point is a dot in a gap of its own.  Big digits (7
// columns by 7 rows and more) get bars two thick.  Text: digits, '-', '.', and ' ' (an unlit
// digit); other characters are unlit digits too.
class SegmentDisplay : public Widget {
public:
    explicit SegmentDisplay(const std::string& text = std::string());
    std::string text;
    int digitWidth;   // columns per digit (at least 3; default 3)
    int digitHeight;  // rows (at least 3; default 3)
    std::string unit; // text on the glass after the digits, on the last row ("MHz"; default none)
    Rgb glass, lit, ghost;
    // Columns `s` takes (a margin each side and the unit included).
    int columnsFor(const std::string& s) const;
    // The segments a character lights: bit 0 = a (top) ... bit 6 = g (middle).
    static int segments(char c);
    Extent preferredSize(int, int) const { return extent(columnsFor(text), digitHeight < 3 ? 3 : digitHeight); }
    void draw(Painter& p, const Theme& t, bool focused);
};

class ImageView : public Widget {
public:
    ImageView() : mode(PixelMode::HalfBlocks), filter(Filter::Box), keepAspect(true) {}
    Image image;
    PixelMode mode;
    Filter filter;
    bool keepAspect;
    DotOptions dots;  // PixelMode::Dots: threshold, dithering, invert
    void draw(Painter& p, const Theme& t, bool focused);
};

// ------------------------------------------------------------- controls --

class Button : public Widget {
public:
    explicit Button(const std::string& label = std::string());
    std::string label;
    bool active;     // drawn highlighted (toggle buttons, mode selectors)
    bool brackets;   // "[ label ]" (default) or plain " label "
    bool padded;     // plain: a space each side (default true); false: the label alone ("[-]")
    bool solid;      // a button's colour even when idle (the accent, toned down; default false)
    std::function<void()> onPress;
    Button& setLabel(const std::string& s) { label = s; return *this; }
    Button& setOnPress(std::function<void()> f) { onPress = f; return *this; }
    Extent preferredSize(int, int) const { return extent(columns(label) + (brackets ? 4 : padded ? 2 : 0), 1); }
    bool focusable() const { return enabled; }
    void draw(Painter& p, const Theme& t, bool focused);
    bool handle(const Event& e);
};

class Toggle : public Widget {
public:
    explicit Toggle(const std::string& label = std::string(), bool checked = false);
    std::string label;
    bool checked;
    std::function<void(bool)> onChange;
    Toggle& setChecked(bool b) { checked = b; return *this; }
    Toggle& setOnChange(std::function<void(bool)> f) { onChange = f; return *this; }
    Extent preferredSize(int, int) const { return extent(columns(label) + 4, 1); }
    bool focusable() const { return enabled; }
    void draw(Painter& p, const Theme& t, bool focused);
    bool handle(const Event& e);
};

// One choice of several: horizontal segmented buttons (default) or a
// vertical list of (•) options.
class RadioGroup : public Widget {
public:
    RadioGroup();
    std::vector<std::string> options;
    std::vector<bool> disabled;   // per option (optional, same size)
    int selected;
    bool vertical;
    std::function<void(int)> onChange;
    RadioGroup& setOptions(const std::vector<std::string>& o) { options = o; return *this; }
    RadioGroup& setSelected(int i) { selected = i; return *this; }
    RadioGroup& setOnChange(std::function<void(int)> f) { onChange = f; return *this; }
    Extent preferredSize(int availableWidth, int availableHeight) const;
    bool focusable() const { return enabled; }
    void draw(Painter& p, const Theme& t, bool focused);
    bool handle(const Event& e);
    // Option under a local column/row (-1 none).
    int optionAt(int x, int y) const;

private:
    void select(int index);
};

class Slider : public Widget {
public:
    Slider(const std::string& label = std::string(), double min = 0, double max = 1, double value = 0);
    std::string label;
    double min, max, value, step;
    int labelWidth;  // columns reserved for the label (0 = its length + 1)
    std::function<std::string(double)> format;  // value text (default %g: 100, 0.75)
    std::function<void(double)> onChange;
    Slider& setRange(double lo, double hi) { min = lo; max = hi; return *this; }
    Slider& setValue(double v) { value = v; return *this; }
    Slider& setStep(double s) { step = s; return *this; }
    Slider& setFormat(std::function<std::string(double)> f) { format = f; return *this; }
    Slider& setOnChange(std::function<void(double)> f) { onChange = f; return *this; }
    Extent preferredSize(int, int) const { return extent(0, 1); }
    bool focusable() const { return enabled; }
    void draw(Painter& p, const Theme& t, bool focused);
    bool handle(const Event& e);
    void set(double v);

private:
    Rect track() const;  // local
};

class TextInput : public Widget {
public:
    explicit TextInput(const std::string& placeholder = std::string());
    std::string text;
    std::string placeholder;
    std::string label;      // drawn before the field
    size_t maxLength;       // code points (0 = no limit)
    bool masked;            // a password: drawn as • (default false)
    std::function<bool(std::uint32_t)> accept;  // filter typed characters (optional)
    std::function<void(const std::string&)> onSubmit;  // Enter
    std::function<void()> onCancel;                    // Esc
    std::function<void(const std::string&)> onChange;
    Extent preferredSize(int, int) const { return extent(0, 1); }
    bool focusable() const { return enabled; }
    void draw(Painter& p, const Theme& t, bool focused);
    bool handle(const Event& e);
    void setText(const std::string& s);
    size_t cursor() const { return cursor_; }

private:
    size_t cursor_;  // in code points
    size_t scroll_;
};

class ListBox : public Widget {
public:
    ListBox();
    struct Item {
        std::string text;
        std::string right;  // right-aligned extra text (shortcut, value)
        bool useColor;
        Rgb color;
    };
    std::vector<Item> items;
    int selected;          // -1 = none
    bool border;           // frame with title around the list (without: the rows lie on what is under the list)
    std::string title;
    std::function<void(int)> onSelect;    // selection moved
    std::function<void(int)> onActivate;  // Enter / double click / click on selected
    void setItems(const std::vector<std::string>& texts);
    bool focusable() const { return enabled; }
    void draw(Painter& p, const Theme& t, bool focused);
    bool handle(const Event& e);
    void ensureVisible();

private:
    Rect listArea() const;  // local
    int top_;
};

class Table : public Widget {
public:
    Table();
    struct Column {
        // Column("Name"), Column("Size", 8, Align::Right), Column("Path", -1).
        Column(const std::string& title = std::string(), int width = 0, Align align = Align::Left);
        std::string title;  // header text
        // Width in cells: > 0 fixed; 0 (default) a share of what the fixed
        // and fitted columns leave; -1 fit: the widest of the title (plus
        // room for the sort indicator) and the cells.
        int width;
        Align align;        // of the title and the cells (default Left)
        bool sortable;      // a header click sorts by this column (default true)
        // Order of two cells for sorting (optional).  Default: numbers by
        // value when both cells start with a number ("9 MHz" < "10 MHz"),
        // otherwise text without regard to case; numbers before text.
        std::function<bool(const std::string& a, const std::string& b)> less;
    };
    std::vector<Column> columns;
    std::vector<std::vector<std::string> > rows;
    int selected;         // selected row (-1 = none)
    bool border;          // rounded frame with the title (default true)
    // A scroll bar on the right when there are more rows than fit (default
    // true): in the frame's inner margin, or a column of its own without a
    // border; a click or drag on it scrolls there.
    bool scrollBar;
    std::string title;
    std::function<void(int)> onSelect;    // selection moved (row index)
    std::function<void(int)> onActivate;  // Enter / Space / click on the selected row

    // ---- sorting.  Click a header (or press '<' / '>' to move the sort to
    // the previous / next column, '/' to reverse it): the rows are sorted
    // by that column; clicking the sorted column again reverses the order.
    // The sorted column's header shows ▲ (ascending) or ▼ (descending).
    // The selection follows its row.  While sortColumn >= 0 the rows are
    // kept sorted when drawn, so a program may refill `rows` at any time.
    bool sortable;        // header clicks / keys sort (default true)
    bool autoSort;        // the table reorders `rows` itself (default true);
                          // false: only sortColumn / sortAscending change and
                          // onSort is called (the program sorts, e.g. a query)
    int sortColumn;       // column the rows are sorted by (-1 = unsorted, default)
    bool sortAscending;   // true (default) = smallest first
    std::function<void(int column, bool ascending)> onSort;  // after a sort change

    void addColumn(const std::string& title, int width = 0, Align align = Align::Left);
    // Sorts by `column` (ignored when out of range; -1 = unsorted, rows stay
    // as they are) and calls onSort.
    void sortBy(int column, bool ascending = true);
    // Width of a column (see Column::width); out-of-range columns are ignored.
    Table& setColumnWidth(int column, int width);
    Table& setSortable(bool on = true) { sortable = on; return *this; }
    Table& setOnSort(std::function<void(int, bool)> f) { onSort = f; return *this; }
    // Where each column is (local cells, on the header row), as drawn.
    std::vector<Rect> columnRects() const;
    // Column under a local x (-1 = none, e.g. the gap between columns).
    int columnAt(int x) const;
    // Width: the columns' fixed / fitted widths (shared ones: their title);
    // height: header + every row (+ 2 with the border).
    Extent preferredSize(int availableWidth, int availableHeight) const;
    bool focusable() const { return enabled; }
    void draw(Painter& p, const Theme& t, bool focused);
    bool handle(const Event& e);

private:
    int fitWidth(size_t column) const;
    void applySort();
    bool rowLess(int column, const std::vector<std::string>& a, const std::vector<std::string>& b) const;
    int top_;
    int shownSelected_;  // the selection last brought into view (it is only then, so the wheel can scroll away)
    bool barDrag_;
    int visibleRows() const;
    bool barShown() const;
};

// A row of tabs.  ←/→ (or a click) select; with `closable`, every tab
// shows a × that closes it (also Delete or Ctrl+W on the selected tab).
class Tabs : public Widget {
public:
    Tabs() : selected(0), closable(false), removeOnClose(true) {}
    std::vector<std::string> tabs;  // the names
    int selected;                   // index of the selected tab
    bool closable;                  // a × on every tab (default false)
    // When a tab is closed: true (default) = it is removed from `tabs`
    // (the selection stays on the same tab, or its neighbour) before
    // onClose; false = only onClose is called (the program removes it).
    bool removeOnClose;
    std::function<void(int)> onChange;  // selected tab changed
    std::function<void(int)> onClose;   // tab `index` was closed (× / Delete / Ctrl+W)
    Tabs& setClosable(bool on = true) { closable = on; return *this; }
    Tabs& setOnClose(std::function<void(int)> f) { onClose = f; return *this; }
    // Closes tab `index` as if its × was clicked (ignored when out of range).
    void close(int index);
    // Every tab padded, one row (two when a line under the tabs is wanted:
    // give it a height of 2).
    Extent preferredSize(int availableWidth, int availableHeight) const;
    bool focusable() const { return enabled; }
    void draw(Painter& p, const Theme& t, bool focused);
    bool handle(const Event& e);

private:
    int tabAt(int x) const;
    int closeAt(int x) const;              // tab whose × is at x (-1 = none)
    int tabWidth(size_t i, int pad) const;
    int padding() const;  // 1, or 0 when the padded names do not fit
};

// Popup menu: open with App::openPopup after setting bounds via place().
class Menu : public Widget {
public:
    Menu();
    struct Item {
        std::string text;
        std::string shortcut;
        bool separator;
        bool disabled;
        bool checked;  // ✓ mark
    };
    std::vector<Item> items;
    int selected;
    std::string title;
    std::function<void(int)> onPick;  // item index; the menu closes itself
    void addItem(const std::string& text, const std::string& shortcut = std::string(), bool checked = false);
    void addSeparator();
    // Sets bounds to fit the items at (x, y), kept inside `screen`.
    void place(int x, int y, const Rect& screen);
    bool focusable() const { return true; }
    void draw(Painter& p, const Theme& t, bool focused);
    bool handle(const Event& e);

private:
    void move(int direction);
};

// Modal message box with buttons (←/→ or Tab to choose, Enter, Esc = last).
class Dialog : public Widget {
public:
    Dialog();
    std::string title, message;
    std::vector<std::string> buttons;  // default {"OK"}
    int selected;
    std::function<void(int)> onClose;  // button index (-1 = Esc)
    // Centers itself on `screen` with a width that fits the text.
    void place(const Rect& screen, int width = 50);
    bool focusable() const { return true; }
    void draw(Painter& p, const Theme& t, bool focused);
    bool handle(const Event& e);

private:
    int buttonAt(int x, int y) const;
};

}  // namespace ui
}  // namespace gfx

#endif
