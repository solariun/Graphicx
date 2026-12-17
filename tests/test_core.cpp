// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   tests/test_core.cpp
//
//  What this file does
//  -------------------
//  Self-test of the application core added for complete programs:
//  layouts (layout.h), actions, menus from actions and the Toolbar
//  (actions.h), the ready-made dialogs (dialogs.h), notices, timers, the
//  event filter, click focus, and TestScreen itself (testing.h).  Prints
//  PASS/FAIL per check and returns nonzero on failure.
//
//  How it fits in
//  --------------
//  `make test` builds and runs it; everything runs offscreen.
// ============================================================================
#include <cmath>
#include <cstdio>
#include <string>

#include "graphicx/actions.h"
#include "graphicx/charts.h"
#include "graphicx/controls.h"
#include "graphicx/views.h"
#include "graphicx/dialogs.h"
#include "graphicx/layout.h"
#include "graphicx/testing.h"

using namespace gfx;
using namespace gfx::ui;

namespace {

int checks = 0, failures = 0;

void check(bool ok, const std::string& what, const std::string& detail = std::string()) {
    ++checks;
    if (!ok) ++failures;
    std::printf("%s  %s%s%s\n", ok ? "PASS" : "FAIL", what.c_str(), detail.empty() ? "" : "  -- ", detail.c_str());
}

std::string r2s(const Rect& r) {
    char b[64];
    std::snprintf(b, sizeof(b), "(%d,%d %dx%d)", r.x, r.y, r.width, r.height);
    return b;
}

// A widget with a preferred size, to test fit().
class Box : public Widget {
public:
    Box(int w, int h) : w_(w), h_(h) {}
    Extent preferredSize(int, int) const { return extent(w_, h_); }
    void draw(Painter& p, const Theme& t, bool) { p.fill(t.accent); }

private:
    int w_, h_;
};

void testLayout() {
    Box a(10, 3), b(5, 2), c(7, 1);
    // Column: fixed, fit, flex; then hide b.
    Layout l = column().add(a, fixed(4)).add(b, fit()).add(c, flex());
    l.apply(rect(0, 0, 40, 20));
    check(a.bounds.height == 4 && b.bounds.y == 4 && b.bounds.height == 2 && c.bounds.y == 6 && c.bounds.height == 14,
          "column: fixed 4, fit 2, flex the rest", r2s(a.bounds) + r2s(b.bounds) + r2s(c.bounds));
    b.visible = false;
    l.apply(rect(0, 0, 40, 20));
    check(b.bounds.empty() && c.bounds.y == 4 && c.bounds.height == 16, "a hidden widget collapses", r2s(c.bounds));
    b.visible = true;
    // Row with gap, percent and limits.
    Layout r = row().gap(1).add(a, percent(50)).add(b, flex().atMost(6)).add(c, flex());
    r.apply(rect(0, 0, 41, 5));
    check(a.bounds.width == 19 && b.bounds.width == 6 && c.bounds.x == 27 && c.bounds.width == 14,
          "row: gap, percent, flex limited by atMost (the rest to the other flex)", r2s(a.bounds) + r2s(b.bounds) + r2s(c.bounds));
    // Padding and fit with atLeast.
    Layout p = column().padding(1).add(c, fit().atLeast(3));
    p.apply(rect(0, 0, 20, 10));
    check(c.bounds == rect(1, 1, 18, 3), "padding and fit().atLeast(3)", r2s(c.bounds));
    // Responsive: wide shows a row, narrow a single widget.
    Layout resp = responsive().when(60, row().add(a).add(b)).otherwise(column().add(a));
    resp.apply(rect(0, 0, 80, 10));
    check(!b.bounds.empty() && a.bounds.width == 40, "responsive: wide", r2s(a.bounds));
    resp.apply(rect(0, 0, 50, 10));
    check(b.bounds.empty() && a.bounds.width == 50, "responsive: narrow (other branch's widgets get no place)", r2s(b.bounds));
    // Stack: one page.
    int page = 1;
    Layout st = stack().add(a).add(b).page([&page]() { return page; });
    st.apply(rect(0, 0, 30, 6));
    check(a.bounds.empty() && b.bounds == rect(0, 0, 30, 6), "stack shows the chosen page");
    // Framed panel.
    Panel frame("Title");
    Layout f = framed(frame, column().add(a));
    f.apply(rect(2, 2, 20, 8));
    check(frame.bounds == rect(2, 2, 20, 8) && a.bounds == rect(3, 3, 18, 6), "framed: the panel around, the content inside",
          r2s(a.bounds));
    check(f.preferredSize(100, 100).width == 12 && f.preferredSize(100, 100).height == 5, "preferred size adds the frame");
    // Grid.
    Box g1(1, 1), g2(1, 1), g3(1, 1);
    grid(2).gap(1).add(g1).add(g2).add(g3).apply(rect(0, 0, 21, 9));
    check(g1.bounds == rect(0, 0, 10, 4) && g2.bounds == rect(11, 0, 10, 4) && g3.bounds == rect(0, 5, 10, 4), "grid 2 columns",
          r2s(g2.bounds) + r2s(g3.bounds));
    // showIf collapses a branch.
    bool show = false;
    Layout s = column().add(column().add(a).showIf([&show]() { return show; }), fixed(5)).add(b);
    s.apply(rect(0, 0, 10, 10));
    check(a.bounds.empty() && b.bounds == rect(0, 0, 10, 10), "showIf(false) collapses its branch");
}

void testAppLayoutAndToolbar() {
    App app;
    Toolbar bar;
    Label body("body");
    StatusBar status;
    int saved = 0, zoomed = 0;
    bool grid = false;
    app.actions().add("save", "Save", [&]() { ++saved; }).key('s').ctrlKey('s');
    app.actions().add("zoom", "Zoom in", [&]() { ++zoomed; }).key(terminal::KeyRight).group("View");
    app.actions().add("grid", "Grid", [&]() { grid = !grid; }).key('g').checked([&]() { return grid; }).group("View");
    app.actions().add("never", "Disabled", [&]() { saved = 100; }).key('x').enabled([]() { return false; });
    bar.action("save").menu("View", {"zoom", "-", "grid"}).button("Long button label", []() {});
    app.setLayout(column().add(bar, fit()).add(body, flex()).add(status, fixed(1)));
    TestScreen screen(app, 60, 12);
    check(screen.row(0).find("Save") != std::string::npos && screen.row(0).find("View \xE2\x96\xBE") != std::string::npos,
          "toolbar: action button and menu with its arrow", screen.row(0));
    check(body.bounds.y == 1, "toolbar takes one row when wide", r2s(body.bounds));
    screen.resize(20, 12);
    check(body.bounds.y >= 2, "toolbar wraps onto more rows when narrow", r2s(body.bounds));
    screen.resize(60, 12);
    screen.key('s');
    screen.key('s', false, true);
    check(saved == 2, "keys run actions (s and Ctrl+S)");
    screen.key('x');
    check(saved == 2, "a disabled action ignores its key");
    screen.key(terminal::KeyRight);
    screen.key(terminal::KeyRight, true);  // Shift+Right is not Right
    check(zoomed == 1, "Right runs it, Shift+Right does not", std::to_string(zoomed));
    screen.clickText("Save");
    check(saved == 3, "clicking a toolbar action runs it");
    check(app.focused() != &bar, "clicking the toolbar leaves the keyboard focus alone");
    screen.clickText("View");
    check(screen.contains("Zoom in") && screen.contains("\xE2\x86\x92"), "the menu opens with labels and keys", screen.text());
    screen.clickText("Grid");
    check(grid && !app.popupOpen(), "picking a menu item runs it and closes the menu");
    screen.clickText("View");
    check(screen.contains("\xE2\x9C\x93 Grid"), "a checked action shows its tick", screen.text());
    screen.key(terminal::KeyEscape);
    check(!app.popupOpen(), "Esc closes the menu");
    std::string help = app.actions().helpText();
    check(help.find("View") != std::string::npos && help.find("Ctrl+S") != std::string::npos && help.find("s") != std::string::npos,
          "help text lists keys under groups", help);
    check(app.trigger("save") && saved == 4 && !app.trigger("nope"), "trigger by id");
    // bar: one colour from side to side (the gaps and the end too), as a menu bar.
    int sx = 0, sy = 0;
    screen.find("Save", sx, sy);
    const Rgb item = screen.at(sx, 0).bg;
    check(!(screen.at(59, 0).bg == item), "toolbar: items on their own patches by default");
    bar.bar = true;
    screen.frame();
    check(screen.at(0, 0).bg == screen.at(59, 0).bg && screen.at(sx, 0).bg == screen.at(59, 0).bg, "toolbar bar: side to side, items included");
}

// Toolbar::alert: the theme's `bad` colour whatever the state, bold;
// inverted while its action is checked; it still runs its action.
void testToolbarAlert() {
    App app;
    Toolbar bar;
    Label body("body");
    bool on = false;
    app.actions().add("sos", "SOS", [&]() { on = !on; }).checked([&]() { return on; });
    app.actions().add("save", "Save", []() {});
    bar.alert("sos").action("save");
    app.setLayout(column().add(bar, fit()).add(body, flex()));
    TestScreen screen(app, 40, 6);
    const Theme t = theme("amber");
    int ax = 0, ay = 0, sx = 0, sy = 0;
    check(screen.find("SOS", ax, ay) && screen.find("Save", sx, sy), "alert: shown with the others", screen.row(0));
    check(screen.at(ax, ay).bg == t.bad && screen.at(ax, ay).fg == t.background && (screen.at(ax, ay).attrs & Bold),
          "alert: bold, on the theme's bad colour");
    check(!(screen.at(sx, sy).bg == t.bad), "alert: a plain action is not red");
    screen.clickText("SOS");
    screen.frame();
    check(on && screen.at(ax, ay).bg == t.text && screen.at(ax, ay).fg == t.bad, "alert: runs, then inverted while checked");
    screen.clickText("SOS");
    screen.frame();
    check(!on && screen.at(ax, ay).bg == t.bad, "alert: back to red when unchecked");
}

void testDialogsNoticesTimers() {
    App app;
    StatusBar status;
    Label body("hello");
    app.setLayout(column().add(body, flex()).add(status, fixed(1)));
    TestScreen screen(app, 60, 14);
    std::string answer;
    app.ask("Name", "Your name:", "Ann", [&](const std::string& s) { answer = s; }, "",
            [](const std::string& s) { return s.size() < 2 ? std::string("too short") : std::string(); });
    screen.frame();
    check(screen.contains("Your name:") && screen.contains("[ OK ]") && screen.contains("Ann"), "ask: the dialog shows", screen.text());
    screen.key(terminal::KeyBackspace);
    screen.key(terminal::KeyBackspace);
    screen.key(terminal::KeyEnter);
    check(screen.contains("too short") && app.popupOpen(), "validation keeps it open with the error");
    screen.type("lice");
    screen.clickText("[ OK ]");
    check(answer == "Alice" && !app.popupOpen(), "OK by mouse gives the text", answer);
    bool yes = false;
    app.confirm("Quit", "Really?", [&]() { yes = true; });
    screen.frame();
    screen.key(terminal::KeyEnter);  // the default is No
    check(!yes && !app.popupOpen(), "confirm: Enter on the default (No) does nothing");
    app.confirm("Quit", "Really?", [&]() { yes = true; });
    screen.frame();
    check(screen.clickText("Yes") && yes, "confirm: Yes by mouse");
    bool closed = false;
    app.message("Done", "All saved", [&]() { closed = true; });
    screen.frame();
    check(screen.contains("All saved"), "message shows");
    screen.key(terminal::KeyEnter);
    check(closed && !app.popupOpen(), "message closes with Enter");
    // Notices: in the status bar, then gone.
    app.notify("saved picture.png", 2, Tone::Good);
    screen.frame();
    check(screen.row(13).find("saved picture.png") != std::string::npos, "notice in the status bar", screen.row(13));
    screen.advance(2.5);
    check(screen.row(13).find("saved picture.png") == std::string::npos, "the notice goes after its time");
    // Without a status bar: a toast.
    App bare;
    Label l2("x");
    bare.setLayout(column().add(l2));
    TestScreen s2(bare, 40, 10);
    bare.notify("toast here");
    s2.frame();
    check(s2.contains("toast here"), "without a status bar the notice is a toast");
    // Timers.
    int ticks = 0, once = 0;
    int id = app.every(1.0, [&]() { ++ticks; });
    app.after(0.5, [&]() { ++once; });
    screen.advance(0.6);
    screen.advance(0.6);
    screen.advance(1.0);
    check(ticks == 2 && once == 1, "every(1 s) twice in 2.2 s, after() once", std::to_string(ticks));
    app.cancelTimer(id);
    screen.advance(3);
    check(ticks == 2, "a cancelled timer stops");
    // Event filter.
    int seen = 0;
    app.eventFilter = [&](const Event& e) { return e.type == terminal::EventType::Key && e.key == 'q' && ++seen; };
    app.actions().add("quit", "Quit", [&]() { seen = 99; }).key('q');
    screen.key('q');
    check(seen == 1, "the event filter sees keys first and can swallow them");
}


// Splitter / split(): a bar the mouse drags, in both directions, on its own
// cell or on a frame's border.
void testSplitter() {
    {   // one above the other, the bar on a row of its own
        App app;
        Box top(0, 0), bottom(0, 0);
        Splitter bar;
        int changes = 0;
        double last = -1;
        bar.onChange = [&](double f) {
            ++changes;
            last = f;
        };
        app.setLayout(split(bar, top, bottom));
        TestScreen screen(app, 30, 21);
        check(top.bounds.height == 10 && bar.bounds.y == 10 && bar.bounds.height == 1 && bottom.bounds.y == 11 && bottom.bounds.height == 10,
              "split, rows: half each, the bar between", r2s(top.bounds) + r2s(bar.bounds) + r2s(bottom.bounds));
        check(screen.row(10).find("\xE2\x95\x90") != std::string::npos, "the bar draws its grip", screen.row(10));
        screen.drag(5, 10, 5, 4);
        check(top.bounds.height == 4 && bar.bounds.y == 4 && bottom.bounds.y == 5 && bottom.bounds.height == 16,
              "dragged up: the top pane shrinks to the pointer", r2s(top.bounds) + r2s(bottom.bounds));
        check(changes == 1 && std::fabs(last - 4.0 / 20) < 1e-9 && !bar.dragging(), "onChange once, when the drag ends, with the fraction");
        screen.drag(5, 4, 5, 0);
        check(top.bounds.height == 3, "the top pane keeps minFirst", r2s(top.bounds));
        screen.drag(5, 3, 5, 20);
        check(bottom.bounds.height == 3 && top.bounds.height == 17, "the bottom pane keeps minSecond", r2s(bottom.bounds));
        screen.resize(30, 41);
        check(top.bounds.height == 34, "a resize keeps the share", r2s(top.bounds));
        const double before = bar.fraction;
        screen.click(5, bar.bounds.y, terminal::MouseButton::Right);
        screen.wheel(5, bar.bounds.y, true);
        check(bar.fraction == before && !bar.dragging(), "right button and wheel: nothing");
        bottom.visible = false;
        screen.frame();
        check(top.bounds.height == 41 && bar.bounds.width == 0, "a pane hidden: the other takes all, no bar", r2s(top.bounds) + r2s(bar.bounds));
        bar.fraction = 0.0 / 0.0;
        check(bar.firstLength(20) == 10, "a NaN fraction: half");
    }
    {   // side by side, the bar on the first panel's right border
        App app;
        Panel left("Left"), right("Right");
        Box a(0, 0), b(0, 0);
        Splitter bar(true);
        bar.onBorder = true;
        bar.fraction = 0.25;
        app.setLayout(split(bar, framed(left, Layout(a)), framed(right, Layout(b))));
        TestScreen screen(app, 40, 10);
        check(left.bounds.width == 10 && right.bounds.x == 10 && right.bounds.width == 30 && bar.bounds.x == 9 && bar.bounds.width == 1,
              "split, side by side on a border: no cell of its own, the bar on the left panel's right border",
              r2s(left.bounds) + r2s(bar.bounds) + r2s(right.bounds));
        check(screen.row(5).find("\xE2\x95\x91") != std::string::npos && screen.row(0).find("Left") != std::string::npos, "its grip on the border", screen.row(5));
        screen.drag(9, 5, 19, 5);
        check(left.bounds.width == 20 && bar.bounds.x == 19 && right.bounds.x == 20, "dragged right: the border follows the pointer",
              r2s(left.bounds) + r2s(right.bounds));
        check(std::fabs(bar.fraction - 0.5) < 1e-9, "the fraction is the left panel's share", std::to_string(bar.fraction));
        check(screen.row(5).find("\xE2\x95\x91") != std::string::npos, "the grip moved with it", screen.row(5));
    }
}

}  // namespace

void testRenderLines() {
    Surface s(4, 2, rgb(0, 0, 0));
    Painter p(s);
    p.text(0, 0, "ab", rgb(255, 0, 0));
    p.text(0, 1, "cd", rgb(0, 255, 0));
    check(renderLines(s, gfx::ColorMode::TrueColor, false) == "ab  \ncd  \n", "renderLines without colours: the characters, one line per row");
    std::string c = renderLines(s);
    check(c.find("38;2;255;0;0") != std::string::npos && c.find("38;2;0;255;0") != std::string::npos &&
              c.find("\x1b[H") == std::string::npos && c.find("\x1b[0m\n") != std::string::npos,
          "renderLines with colours: SGR per style, no cursor moves, reset at each line end");
}

// Fixes found while writing the documentation and examples.
void testDocFixes() {
    // Timers made before the test clock keep their time left.
    {
        App app;
        int n = 0;
        app.every(1.0, [&n]() { ++n; });
        TestScreen screen(app, 40, 10);
        for (int i = 0; i < 4; ++i) screen.advance(0.6);  // frames at +0.6 ... +2.4 s
        check(n == 2, "timers made before setTimeSource keep their time left", std::to_string(n));
    }
    // A second setLayout takes the old tree's widgets away.
    {
        App app;
        Label a("first tree"), b("second tree");
        app.setLayout(column().add(a, fixed(1)));
        TestScreen screen(app, 40, 5);
        app.setLayout(column().add(b, fixed(1)));
        screen.frame();
        check(!screen.contains("first tree") && screen.contains("second tree") && a.app() == 0,
              "setLayout again removes the old tree's widgets", screen.text());
    }
    // A disabled action lets a later one with the same key run.
    {
        App app;
        int which = 0;
        app.actions().add("one", "One", [&which]() { which = 1; }).key('x').enabled([]() { return false; });
        app.actions().add("two", "Two", [&which]() { which = 2; }).key('x');
        Label l("x");
        app.setLayout(column().add(l));
        TestScreen screen(app, 20, 3);
        screen.key('x');
        check(which == 2, "a disabled action does not hide a later one on the same key", std::to_string(which));
    }
    // Tooltip of the focused widget in the status bar.
    {
        App app;
        Slider vol("Volume", 0, 100, 100);
        vol.tooltip = "how loud";
        StatusBar status;
        app.setLayout(column().add(vol, fixed(1)).add(spacer(), flex()).add(status, fixed(1)));
        TestScreen screen(app, 60, 5);
        app.focus(vol);
        screen.frame();
        check(screen.row(4).find("how loud") != std::string::npos, "the focused widget's tooltip shows at the right of the status bar",
              screen.row(4));
        check(screen.row(0).find("100") != std::string::npos && screen.row(0).find("e+") == std::string::npos,
              "a slider shows 100, not 1e+02", screen.row(0));
    }
    // Plot structs are initialised; brace initialisation still works.
    {
        Plot::Series s;
        Plot::BandArea band = {1.0, 2.0, rgb(1, 2, 3)};
        Plot::Marker m = {5.0, rgb(9, 9, 9), "x"};
        Plot::Series old = {std::vector<double>(3, 1.0), rgb(1, 1, 1), true, true};  // the older brace form
        check(old.fill && old.useColor && old.y.size() == 3, "Plot::Series {y, color, fill, useColor} still compiles and works");
        check(!s.fill && !s.useColor && band.x1 == 2.0 && m.label == "x", "Plot::Series / BandArea / Marker initialised");
    }
    // Waterfall rows added before the first frame are not lost.
    {
        App app;
        Waterfall wf;
        wf.low = 0;
        wf.high = 1;
        for (int i = 0; i < 10; ++i) wf.addRow(std::vector<float>(64, (i % 2) ? 1.0f : 0.0f));
        app.setLayout(column().add(wf, fixed(5)));
        TestScreen screen(app, 32, 5);
        int lit = 0;
        for (int y = 0; y < 5; ++y)
            for (int x = 0; x < 32; ++x) {
                const Rgb a = screen.at(x, y).fg, b = screen.at(x, y).bg;
                if (a.r + a.g + a.b > 30 || b.r + b.g + b.b > 30) ++lit;
            }
        check(lit >= 32 * 4, "waterfall rows added before it had a size are drawn", std::to_string(lit));
    }
    // ScrollView gives its child the App (a dropdown inside opens).
    {
        App app;
        Dropdown mode("Mode", std::vector<std::string>(1, "Alpha"), 0);
        ScrollView sv("Settings");
        sv.setContent(mode, 3);
        app.setLayout(column().add(sv, fixed(8)));
        TestScreen screen(app, 40, 12);
        check(mode.app() == &app, "ScrollView adopts its child");
    }
    // Heatmap: empty column labels take no room.
    {
        App app;
        Heatmap h;
        std::vector<double> v(24, 1.0);
        h.setData(24, 1, v);
        std::vector<std::string> labels(24);
        labels[0] = "0h";
        labels[6] = "6h";
        labels[12] = "12h";
        labels[18] = "18h";
        h.setColumnLabels(labels);
        app.setLayout(column().add(h, fixed(3)));
        TestScreen screen(app, 40, 3);
        check(screen.contains("6h") && screen.contains("12h") && screen.contains("18h"), "heatmap: empty labels do not hide the others",
              screen.text());
    }
    // A focused widget the layout hides (a page switched away) takes no keys:
    // they reach the actions (the program's arrows), as with nothing focused.
    {
        App app;
        Tabs tabs;
        tabs.tabs.push_back("One");
        tabs.tabs.push_back("Two");
        tabs.tabs.push_back("Three");
        Label other("x");
        bool shown = true;
        int right = 0;
        app.actions().add("right", "Right", [&]() { ++right; }).key(terminal::KeyRight);
        app.setLayout(stack().add(Layout(tabs)).add(Layout(other)).page([&]() { return shown ? 0 : 1; }));
        TestScreen screen(app, 30, 3);
        app.focus(tabs);
        screen.key(terminal::KeyRight);
        const bool tabsTook = tabs.selected == 1 && right == 0;
        shown = false;
        screen.frame();
        screen.key(terminal::KeyRight);
        check(tabsTook && tabs.selected == 1 && right == 1, "a focused widget hidden by the layout takes no keys (they reach the actions)",
              std::to_string(tabs.selected) + " / " + std::to_string(right));
    }
    // CheckList: the first key starts on the first item.
    {
        App app;
        CheckList list;
        list.add("first").add("second");
        app.setLayout(column().add(list, fixed(3)));
        TestScreen screen(app, 30, 3);
        app.focus(list);
        screen.key(' ');
        check(list.isChecked(0), "check list: Space toggles the first item at once");
    }
    // Menu separators join the frame; bordered tables keep a space inside.
    {
        App app;
        Menu m;
        m.addItem("One");
        m.addSeparator();
        m.addItem("Two");
        Label l("x");
        app.setLayout(column().add(l));
        TestScreen screen(app, 30, 10);
        m.place(0, 0, app.screen());
        app.openPopup(m);
        screen.frame();
        check(screen.row(2).find("\xE2\x94\x9C") != std::string::npos, "menu separator joins the frame", screen.row(2));
    }
}

int main() {
    testDocFixes();
    testSplitter();
    testRenderLines();
    testLayout();
    testAppLayoutAndToolbar();
    testToolbarAlert();
    testDialogsNoticesTimers();
    std::printf("\n%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
