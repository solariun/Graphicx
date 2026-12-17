// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   tests/test_export.cpp
//
//  What this file does
//  -------------------
//  Self-test of export.h and charts.h: screenshots (sizes, exact colours of
//  text and background, half blocks, quadrants, braille dots, box lines,
//  attributes), the high-resolution Plot and Waterfall exports (line pixels
//  at the expected rows, colormap colours, newest row on top), the
//  ImageComposer (section heights, PNG save and reload), and the Heatmap
//  and Gauge widgets drawn through a TestScreen.  Prints PASS/FAIL per
//  check and returns nonzero on failure.
//
//      ./bin/test-export
//      GFX_EXPORT_SAMPLES=/some/dir ./bin/test-export   # also writes sample PNGs
//
//  How it fits in
//  --------------
//  `make test` builds and runs it; everything runs offscreen.  The PNG
//  round trip writes one file to $TMPDIR (or /tmp) and removes it.
//
//  Contributing
//  ------------
//  Pixel checks follow the geometry documented in export.h (8 x 16 cells,
//  light lines 1 pixel at the cell centre, braille dot boxes ...).  When the
//  drawing changes on purpose, update the documentation and these checks
//  together.
// ============================================================================
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <string>
#include <vector>

#include "graphicx/charts.h"
#include "graphicx/export.h"
#include "graphicx/image_io.h"
#include "graphicx/layout.h"
#include "graphicx/png.h"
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

std::string c2s(Rgb c) {
    char b[32];
    std::snprintf(b, sizeof(b), "#%02x%02x%02x", c.r, c.g, c.b);
    return b;
}

std::string num(int v) {
    char s[32];
    std::snprintf(s, sizeof(s), "%d", v);
    return s;
}

std::string i2s(int a, int b) {
    char s[48];
    std::snprintf(s, sizeof(s), "%d x %d", a, b);
    return s;
}

bool near(Rgb a, Rgb b, int tolerance = 2) {
    return std::abs(a.r - b.r) <= tolerance && std::abs(a.g - b.g) <= tolerance && std::abs(a.b - b.b) <= tolerance;
}

const char* samplesDir() { return std::getenv("GFX_EXPORT_SAMPLES"); }

void saveSample(const Image& img, const std::string& name) {
    const char* dir = samplesDir();
    if (!dir) return;
    std::string error;
    if (!savePng(std::string(dir) + "/" + name, img, error)) std::printf("note: %s\n", error.c_str());
}

// Pixel (dx, dy) of cell (cx, cy) in an 8 x 16 screenshot.
Rgb px(const Image& img, int cx, int cy, int dx, int dy) { return img.get(cx * 8 + dx, cy * 16 + dy); }

// ------------------------------------------------------------- screenshot --

void testScreenshot() {
    const Rgb fg = hex(0xff2000), bg = hex(0x0020c0);
    App app;
    app.onDrawBackground = [fg, bg](Painter& p) {
        p.put(0, 0, 'A', fg, bg);
        p.put(1, 0, 0x2588, fg, bg);  // █
        p.put(2, 0, 0x2580, fg, bg);  // ▀
        p.put(3, 0, 0x2584, fg, bg);  // ▄
        p.put(4, 0, 0x259A, fg, bg);  // ▚
        p.put(5, 0, 0x2800 + 0x01 + 0x80, fg, bg);  // braille: dots (0,0) and (1,3)
        p.put(6, 0, 0x2500, fg, bg);  // ─
        p.put(7, 0, 0x2502, fg, bg);  // │
        p.put(0, 1, 0x250C, fg, bg);  // ┌
        p.put(1, 1, 0x2550, fg, bg);  // ═
        p.put(2, 1, 0x2551, fg, bg);  // ║
        p.put(3, 1, 0x2554, fg, bg);  // ╔
        p.put(4, 1, 0x256D, fg, bg);  // ╭
        p.put(5, 1, 0x25CF, fg, bg);  // ●
        p.put(6, 1, 0x25AE, fg, bg);  // ▮
        p.put(7, 1, ' ', fg, bg, Reverse);
        p.put(0, 2, ' ', fg, bg, Underline);
        p.put(1, 2, 0x2591, fg, bg);  // ░
        p.put(2, 2, 0x253C, fg, bg);  // ┼
        p.put(3, 2, 0x2501, fg, bg);  // ━
    };
    TestScreen screen(app, 10, 4);
    Image img = screenshot(app);
    check(img.width() == 80 && img.height() == 64, "screenshot is 8 x 16 pixels per cell", i2s(img.width(), img.height()));

    // Text: 'A' of the 5x7 font, stretched 1 x 2, at offset (1, 1).
    check(px(img, 0, 0, 0, 0) == bg, "text cell background exact", c2s(px(img, 0, 0, 0, 0)));
    check(px(img, 0, 0, 1, 3) == fg, "text pixel of 'A' (left stroke) in the foreground", c2s(px(img, 0, 0, 1, 3)));
    check(px(img, 0, 0, 1, 1) == bg, "top-left corner of 'A' is background");
    int lit = 0, other = 0;
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 8; ++x) {
            Rgb c = px(img, 0, 0, x, y);
            if (c == fg) ++lit;
            else if (c != bg) ++other;
        }
    check(lit > 20 && other == 0, "text cell has only exact fg / bg pixels", i2s(lit, other));

    // Blocks.
    check(px(img, 1, 0, 0, 0) == fg && px(img, 1, 0, 7, 15) == fg, "full block fills the cell");
    check(px(img, 2, 0, 3, 7) == fg && px(img, 2, 0, 3, 8) == bg, "upper half block: rows 0-7 fg, 8-15 bg");
    check(px(img, 3, 0, 3, 7) == bg && px(img, 3, 0, 3, 8) == fg, "lower half block: rows 8-15 fg");
    check(px(img, 4, 0, 1, 1) == fg && px(img, 4, 0, 6, 1) == bg && px(img, 4, 0, 1, 12) == bg && px(img, 4, 0, 6, 12) == fg,
          "quadrant ▚: top-left and bottom-right lit");

    // Braille: dot boxes 4 x 4, dots 3 x 3 at the box's top-left.
    check(px(img, 5, 0, 0, 0) == fg && px(img, 5, 0, 2, 2) == fg && px(img, 5, 0, 3, 3) == bg, "braille dot (0,0) is a 3x3 square");
    check(px(img, 5, 0, 5, 13) == fg && px(img, 5, 0, 7, 15) == bg, "braille dot (1,3) lit, gap after it");
    check(px(img, 5, 0, 1, 5) == bg && px(img, 5, 0, 5, 1) == bg, "braille dots not set stay background");

    // Box drawing: light lines 1 pixel through the centre (4, 8).
    bool hline = true;
    for (int x = 0; x < 8; ++x) hline = hline && px(img, 6, 0, x, 8) == fg && px(img, 6, 0, x, 7) == bg;
    check(hline, "─ is row 8 across the cell");
    bool vline = true;
    for (int y = 0; y < 16; ++y) vline = vline && px(img, 7, 0, 4, y) == fg && px(img, 7, 0, 3, y) == bg;
    check(vline, "│ is column 4 down the cell");
    check(px(img, 0, 1, 4, 15) == fg && px(img, 0, 1, 7, 8) == fg && px(img, 0, 1, 0, 8) == bg && px(img, 0, 1, 4, 0) == bg,
          "┌ has right and down arms only");
    check(px(img, 1, 1, 0, 7) == fg && px(img, 1, 1, 0, 9) == fg && px(img, 1, 1, 0, 8) == bg, "═ is two lines (rows 7 and 9)");
    check(px(img, 2, 1, 3, 0) == fg && px(img, 2, 1, 5, 0) == fg && px(img, 2, 1, 4, 0) == bg, "║ is two lines (columns 3 and 5)");
    check(px(img, 3, 1, 3, 7) == fg && px(img, 3, 1, 7, 7) == fg && px(img, 3, 1, 3, 15) == fg && px(img, 3, 1, 5, 9) == fg &&
              px(img, 3, 1, 4, 9) == bg && px(img, 3, 1, 2, 7) == bg,
          "╔ outer and inner corners");
    check(px(img, 4, 1, 4, 15) == fg && px(img, 4, 1, 7, 8) == fg && px(img, 4, 1, 4, 8) == bg && px(img, 4, 1, 0, 0) == bg,
          "╭ rounded: arms out, corner cut");
    check(px(img, 2, 2, 4, 0) == fg && px(img, 2, 2, 0, 8) == fg && px(img, 2, 2, 7, 8) == fg && px(img, 2, 2, 4, 15) == fg,
          "┼ has all four arms");
    check(px(img, 3, 2, 0, 7) == fg && px(img, 3, 2, 0, 8) == fg && px(img, 3, 2, 0, 6) == bg, "━ heavy is 2 pixels (rows 7-8)");

    // Shapes, shades, attributes.
    check(px(img, 5, 1, 4, 8) == fg && px(img, 5, 1, 0, 0) == bg, "● filled circle at the centre");
    check(px(img, 6, 1, 4, 8) == fg && px(img, 6, 1, 0, 0) == bg, "▮ segment inset from the edges");
    check(px(img, 7, 1, 3, 3) == fg, "Reverse swaps the colours", c2s(px(img, 7, 1, 3, 3)));
    check(px(img, 0, 2, 3, 14) == fg && px(img, 0, 2, 3, 13) == bg, "Underline is row 14");
    check(near(px(img, 1, 2, 3, 3), lerp(bg, fg, 0.25)), "░ shade is 25 % foreground", c2s(px(img, 1, 2, 3, 3)));

    // Parts and options.
    Image part = screenshot(app, rect(5, 0, 2, 1));
    check(part.width() == 16 && part.height() == 16 && part.get(0, 0) == img.get(40, 0) && part.get(13, 8) == img.get(53, 8),
          "screenshot of a rectangle matches the full one");
    check(screenshot(app, rect(8, 3, 10, 10)).width() == 16, "rectangle clipped to the screen");
    check(screenshot(app, rect(20, 20, 2, 2)).empty(), "rectangle outside the screen: empty image");
    ScreenshotOptions small;
    small.cellWidth = 4;
    small.cellHeight = 8;
    Image s2 = screenshot(app, small);
    check(s2.width() == 40 && s2.height() == 32 && s2.get(4, 0) == fg, "4 x 8 cells", i2s(s2.width(), s2.height()));
    saveSample(img, "glyphs.png");
}

void testScreenshotWidget() {
    App app;
    Label label("Hello");
    label.setColor(hex(0x00ff00));
    label.bounds = rect(2, 1, 6, 1);
    app.add(label);
    TestScreen screen(app, 12, 3);
    Image img = screenshotWidget(app, label);
    check(img.width() == 48 && img.height() == 16, "screenshotWidget has the widget's size", i2s(img.width(), img.height()));
    int green = 0;
    for (int y = 0; y < img.height(); ++y)
        for (int x = 0; x < img.width(); ++x) green += img.get(x, y) == hex(0x00ff00) ? 1 : 0;
    check(green > 40 && img.get(0, 0) == app.theme().background, "widget text in its colour on the background");
    label.visible = false;
    check(screenshotWidget(app, label).empty(), "hidden widget: empty image");
}

// ------------------------------------------------------------------ charts --

Plot sinePlot(int points) {
    Plot p;
    Plot::Series s;
    for (int i = 0; i < points; ++i) s.y.push_back(std::sin(2 * 3.14159265358979 * i / points));
    s.fill = false;
    s.useColor = false;
    s.color = rgb(255, 255, 255);
    p.series.push_back(s);
    p.setYRange(-1, 1);
    return p;
}

void testPlotExport() {
    const Theme t = theme("amber");
    Plot p = sinePlot(400);
    ChartImageOptions plain;
    plain.axes = false;
    plain.grid = false;
    Image img(200, 101, rgb(1, 2, 3));
    renderImage(p, img, rect(0, 0, 200, 101), t, plain);
    check(img.get(50, 0) == t.accent, "sine peak at the top row (column 50)", c2s(img.get(50, 0)));
    check(img.get(150, 100) == t.accent, "sine trough at the bottom row (column 150)", c2s(img.get(150, 100)));
    check(img.get(0, 49) == t.accent && img.get(100, 50) == t.accent, "zero crossings at the middle rows");
    check(img.get(50, 50) == t.background && img.get(150, 10) == t.background, "background elsewhere");
    double lo, hi;
    p.setAutoRange(true);
    plotRange(p, lo, hi);
    check(std::fabs(hi - 1.15) < 1e-9 && std::fabs(lo + 1.15) < 1e-9, "plotRange symmetric adds 15 % headroom");
    p.setYRange(-1, 1);

    // Fill, band and marker.
    p.series[0].fill = true;
    Plot::BandArea band = {0.1, 0.2, hex(0x203040)};
    p.bands.push_back(band);
    Plot::Marker mk = {0.75, hex(0xff00ff), std::string()};
    p.markers.push_back(mk);
    renderImage(p, img, rect(0, 0, 200, 101), t, plain);
    check(near(img.get(50, 80), lerp(t.background, t.accent, 0.35)), "filled area is accent at 35 %", c2s(img.get(50, 80)));
    check(img.get(70, 5) == t.background, "above the line stays background");
    check(img.get(30, 5) == hex(0x203040), "band colours its columns", c2s(img.get(30, 5)));
    check(img.get(150, 30) == hex(0xff00ff), "marker line at x = 0.75 (column 150)", c2s(img.get(150, 30)));

    // Few points: linear between them.
    Plot q;
    Plot::Series s;
    s.y.push_back(0);
    s.y.push_back(1);
    s.fill = false;
    s.useColor = true;
    s.color = hex(0x00ff00);
    q.series.push_back(s);
    q.setYRange(0, 1);
    Image line(100, 51, rgb(0, 0, 0));
    renderImage(q, line, rect(0, 0, 100, 51), t, plain);
    // Values sit at their column centres (25 and 75): flat before / after,
    // straight in between (column 49 -> v 0.49 -> row 25; column 50 -> row 24).
    check(line.get(0, 50) == hex(0x00ff00) && line.get(99, 0) == hex(0x00ff00) && line.get(49, 25) == hex(0x00ff00) &&
              line.get(50, 24) == hex(0x00ff00) && line.get(50, 25) == t.background,
          "two points: flat ends, a straight line between their centres");

    // Axes: labels in the dim colour on the left, data area inset.
    Plot r = sinePlot(400);
    Image axes(300, 150, rgb(0, 0, 0));
    renderImage(r, axes, rect(0, 0, 300, 150), t);
    int dim = 0;
    for (int y = 0; y < 150; ++y)
        for (int x = 0; x < 30; ++x) dim += axes.get(x, y) == t.dim ? 1 : 0;
    check(dim > 30, "axis labels drawn left of the data", i2s(dim, 0));
    saveSample(axes, "plot.png");
}

void testWaterfallExport() {
    const Theme t = theme("amber");
    Waterfall wf;
    wf.keepRows = 16;
    wf.low = 0;
    wf.high = 1;
    wf.useThemeMap = false;
    wf.map = Colormap::Grey;
    std::vector<float> zero(4, 0.0f), one(4, 1.0f), ramp;
    for (int i = 0; i < 4; ++i) ramp.push_back(i / 3.0f);
    wf.addRow(zero);
    wf.addRow(ramp);
    wf.addRow(one);  // newest
    check(waterfallRows(wf) == 3, "waterfallRows counts the kept rows");
    std::vector<Rgb> grey = colormapTable(Colormap::Grey, 256);
    Image img(40, 30, rgb(9, 9, 9));
    renderImage(wf, img, rect(0, 0, 40, 30), t);
    check(img.get(5, 0) == grey[255] && img.get(35, 9) == grey[255], "newest row (all 1) at the top", c2s(img.get(5, 0)));
    check(img.get(5, 29) == grey[0], "oldest row (all 0) at the bottom", c2s(img.get(5, 29)));
    check(img.get(0, 15) == grey[0] && img.get(39, 15) == grey[255] && img.get(15, 15) == grey[static_cast<size_t>(255 / 3.0 + 0.5)],
          "middle row follows the colormap left to right", c2s(img.get(15, 15)));
    wf.useThemeMap = true;
    renderImage(wf, img, rect(0, 0, 40, 30), t);
    check(img.get(5, 0) == colormapTable(t.colormap, 256)[255], "useThemeMap uses the theme's colormap");

    // Peak-preserving when there are more bins than columns.
    Waterfall peaks;
    peaks.keepRows = 1;
    peaks.low = 0;
    peaks.high = 1;
    peaks.useThemeMap = false;
    peaks.map = Colormap::Grey;
    std::vector<float> spiky(8, 0.0f);
    spiky[5] = 1.0f;
    peaks.addRow(spiky);
    Image two(4, 1, rgb(0, 0, 0));
    renderImage(peaks, two, rect(0, 0, 4, 1), t);
    check(two.get(2, 0) == grey[255] && two.get(1, 0) == grey[0], "8 bins in 4 columns keep the peak");

    Waterfall empty;
    Image bg(10, 10, rgb(1, 1, 1));
    renderImage(empty, bg, rect(0, 0, 10, 10), t);
    check(bg.get(5, 5) == t.background && waterfallRows(empty) == 0, "empty waterfall: background");
}

// ---------------------------------------------------------- ImageComposer --

void testComposer() {
    const Theme t = theme("cyan");
    Plot p = sinePlot(256);
    Waterfall wf;
    wf.keepRows = 50;
    wf.low = -1;
    wf.high = 1;
    for (int r = 0; r < 50; ++r) {
        std::vector<float> row;
        for (int i = 0; i < 256; ++i) row.push_back(static_cast<float>(std::sin(i * 0.05 + r * 0.2)));
        wf.addRow(row);
    }
    ImageComposer c(320, t);
    c.caption("14.074 MHz USB", 14, "2026-11-29 12:00 UTC").plot(p, 120).waterfall(wf).gap(6).text("line one\nline two");
    check(c.sections() == 5, "five sections");
    check(c.height() == 14 + 120 + 50 + 6 + 20, "heights add up (waterfall: one row per kept row)", i2s(c.height(), 0));
    check(c.section(2) == rect(0, 134, 320, 50), "section rectangle of the waterfall");
    const Image& img = c.result();
    check(img.width() == 320 && img.get(0, 0) == t.panel, "caption bar in the panel colour");
    int accent = 0;
    for (int y = 0; y < 14; ++y)
        for (int x = 0; x < 120; ++x) accent += img.get(x, y) == t.accent ? 1 : 0;
    check(accent > 30, "caption text in the accent colour");
    check(img.get(160, 134 + 49) != t.background, "waterfall drawn in its section");
    check(img.get(160, 185) == t.background, "gap is background");

    Image pic(100, 50, hex(0xff0000));
    ImageComposer d(300, t);
    d.image(pic).image(pic, 30, true).custom(10, [](Canvas& cv, const Rect& r) { cv.fillRect(r, hex(0x00ff00)); });
    check(d.section(0).height == 150, "image keeps its proportions (100x50 -> 300x150)");
    check(d.result().get(150, 165) == hex(0xff0000) && d.result().get(10, 165) == t.background, "fitted image centred");
    check(d.result().get(5, 185) == hex(0x00ff00), "custom section drawn");

    // PNG round trip.
    const char* tmp = std::getenv("TMPDIR");
    std::string path = std::string(tmp ? tmp : "/tmp") + "/graphicx-test-export.png";
    std::string error;
    bool saved = c.save(path, error);
    check(saved, "save as PNG", error);
    if (saved) {
        try {
            Image back = loadImage(path);
            check(back.width() == img.width() && back.height() == img.height() && back.get(10, 50) == img.get(10, 50) &&
                      back.get(300, 200) == img.get(300, 200),
                  "PNG reloads with the same size and pixels", i2s(back.width(), back.height()));
        } catch (const ImageError& e) {
            check(false, "PNG reloads", e.what());
        }
        std::remove(path.c_str());
    }
    ImageComposer none(10);
    check(!none.save(path, error) && !error.empty(), "empty composer refuses to save");
    check(c.png().size() > 100 && c.png().substr(1, 3) == "PNG", "png() gives PNG bytes");
    saveSample(img, "composer.png");
}

// ----------------------------------------------------------------- Heatmap --

void testHeatmap() {
    App app;
    Heatmap hm;
    std::vector<double> v;
    for (int i = 0; i < 16; ++i) v.push_back(i);
    hm.setData(4, 4, v).setRange(0, 15).setColormap(Colormap::Grey).setRowLabels(std::vector<std::string>{"a", "b", "c", "d"});
    hm.bounds = rect(0, 0, 6, 2);
    int clickedColumn = -1, clickedRow = -1, hoverColumn = -9, hoverRow = -9;
    hm.onClick = [&](int c, int r) {
        clickedColumn = c;
        clickedRow = r;
    };
    hm.onHover = [&](int c, int r) {
        hoverColumn = c;
        hoverRow = r;
    };
    app.add(hm);
    TestScreen screen(app, 10, 4);
    std::vector<Rgb> grey = colormapTable(Colormap::Grey, 256);
    const Cell& c0 = screen.at(2, 0);
    check(c0.ch == 0x2580 && c0.fg == grey[0] && c0.bg == grey[static_cast<size_t>(4 / 15.0 * 255 + 0.5)],
          "half block: data rows 0 and 1 of column 0", c2s(c0.fg) + " " + c2s(c0.bg));
    const Cell& c3 = screen.at(5, 1);
    check(c3.fg == grey[static_cast<size_t>(11 / 15.0 * 255 + 0.5)] && c3.bg == grey[255], "last cell shows values 11 and 15");
    check(screen.at(0, 0).ch == 'a' && screen.at(0, 1).ch == 'c', "row labels on the rows that show them");
    check(hm.gridArea() == rect(2, 0, 4, 2), "grid area right of the labels");
    check(hm.colorOf(15, app.theme()) == colormap(Colormap::Grey, 1.0), "colorOf the top of the range");
    screen.click(5, 1);
    check(clickedColumn == 3 && clickedRow == 2, "click gives the data cell", i2s(clickedColumn, clickedRow));
    Event move;
    move.type = terminal::EventType::Mouse;
    move.action = terminal::MouseAction::Move;
    move.button = terminal::MouseButton::None;
    move.x = 3;
    move.y = 0;
    app.dispatch(move);
    check(hoverColumn == 1 && hoverRow == 0 && hm.hoverColumn() == 1, "hover gives the data cell", i2s(hoverColumn, hoverRow));
    move.x = 0;
    app.dispatch(move);
    check(hoverColumn == -1 && hoverRow == -1, "hover over the labels: -1, -1");
    Extent pref = hm.preferredSize(0, 0);
    check(pref.width == 6 && pref.height == 2, "preferredSize: labels + one cell per column, two rows per cell",
          i2s(pref.width, pref.height));

    hm.setValue(0, 0, std::nan(""));
    hm.setShowScale(true);
    hm.bounds = rect(0, 0, 10, 3);
    screen.frame();
    check(screen.at(2, 0).fg == app.theme().panel, "NaN is drawn in the panel colour");
    check(screen.row(2).find("0") == 2 && screen.row(2).find("15") != std::string::npos && screen.at(4, 2).bg == grey[0],
          "scale row: low value, gradient, high value", screen.row(2));
    double lo, hi;
    hm.setAutoRange().range(lo, hi);
    check(lo == 1 && hi == 15, "automatic range skips NaN");
    hm.resizeData(2, 2);
    check(hm.dataColumns() == 2 && hm.value(1, 1) == 5 && std::isnan(hm.value(5, 5)), "resizeData keeps what fits");
}

// ------------------------------------------------------------------- Gauge --

int countCells(TestScreen& s, Rgb fg) {
    int n = 0;
    for (int y = 0; y < s.rows(); ++y)
        for (int x = 0; x < s.columns(); ++x) {
            const Cell& c = s.at(x, y);
            if (c.ch > 0x2800 && c.ch <= 0x28FF && c.fg == fg) ++n;
        }
    return n;
}

void testGauge() {
    App app;
    Gauge g;
    g.setRange(0, 100).setZones(60, 80).setValue(50).setLabel("CPU").setUnits("%");
    g.bounds = rect(0, 0, 20, 9);
    app.add(g);
    TestScreen screen(app, 20, 9);
    const Theme& t = app.theme();
    check(screen.contains("50%") && screen.contains("CPU"), "value and label in the middle");
    check(screen.contains("0") && screen.contains("100"), "min and max under the ends");
    check(countCells(screen, t.good) > 5 && countCells(screen, t.warn) > 0 && countCells(screen, t.bad) > 0,
          "arc in good / warn / bad zone colours");
    check(countCells(screen, t.accent) > 0, "needle in the accent colour");
    Image shot = screenshotWidget(app, g);
    saveSample(shot, "gauge-needle.png");

    g.setStyle(Gauge::Style::Arc).setValue(20);
    screen.frame();
    check(countCells(screen, t.bad) == 0 && countCells(screen, t.good) > 0, "filled arc: lit only up to the value");
    g.setValue(95);
    screen.frame();
    check(countCells(screen, t.bad) > 0 && screen.contains("95%"), "filled arc reaches the bad zone");
    saveSample(screenshotWidget(app, g), "gauge-arc.png");

    g.setValue(150);
    check(g.fraction() == 1.0, "fraction clamps to 1");
    g.setValue(std::nan(""));
    check(g.valueText() == "-", "NaN value shows -");
    g.setValue(std::nan("")).setNoValue("SWR -");
    screen.frame();
    check(g.valueText() == "SWR -" && screen.contains("SWR -"), "no value: the text set for it");
    g.setReversed(true).setZones(30, 10);
    check(g.zoneColor(5, t) == t.bad && g.zoneColor(20, t) == t.warn && g.zoneColor(50, t) == t.good, "reversed zones");
    check(g.preferredSize(0, 0).width == 20 && g.preferredSize(0, 0).height == 9, "preferredSize 20 x 9");
}

// A whole screen with charts, saved as a sample "what you see".
void sampleScreen() {
    if (!samplesDir()) return;
    App app(theme("amber"));
    Panel frame(" Graphicx export ");
    frame.bounds = rect(0, 0, 60, 22);
    Plot plot = sinePlot(240);
    plot.series[0].fill = true;
    plot.bounds = rect(1, 1, 38, 10);
    Waterfall wf;
    wf.bounds = rect(1, 12, 38, 9);
    wf.low = -1;
    wf.high = 1;
    Gauge gauge;
    gauge.setZones(60, 80).setValue(72).setLabel("LOAD").setUnits("%");
    gauge.bounds = rect(40, 1, 19, 9);
    Heatmap hm;
    std::vector<double> v;
    for (int i = 0; i < 18 * 8; ++i) v.push_back(std::sin(i * 0.3) * std::cos(i * 0.05));
    hm.setData(18, 8, v).setShowScale(true);
    hm.bounds = rect(40, 12, 19, 6);
    Meter meter;
    meter.value = 0.7;
    meter.bounds = rect(40, 19, 19, 1);
    app.add(frame);
    app.add(plot);
    app.add(wf);
    app.add(gauge);
    app.add(hm);
    app.add(meter);
    TestScreen screen(app, 60, 22);
    for (int r = 0; r < 30; ++r) {
        std::vector<float> row;
        for (int i = 0; i < 76; ++i) row.push_back(static_cast<float>(std::sin(i * 0.15 + r * 0.3)));
        wf.addRow(row);
    }
    screen.frame();
    std::string error;
    if (!saveScreenshot(app, std::string(samplesDir()) + "/screen.png", error)) std::printf("note: %s\n", error.c_str());
}

}  // namespace

void testScatter() {
    App app;
    Scatter s;
    // QPSK: four clouds and their ideal points.
    std::vector<Scatter::Point> pts, ideal;
    const double c[4][2] = {{1, 1}, {-1, 1}, {-1, -1}, {1, -1}};
    for (int k = 0; k < 4; ++k) {
        Scatter::Point q = {c[k][0] * 0.7071, c[k][1] * 0.7071};
        ideal.push_back(q);
        for (int i = 0; i < 200; ++i) {
            Scatter::Point v = {q.x + 0.05 * std::sin(i * 1.7 + k), q.y + 0.05 * std::cos(i * 2.3 + k)};
            pts.push_back(v);
        }
    }
    s.setPoints(pts).setReferences(ideal).setRange(1.2).setTitle("QPSK");
    s.bounds = rect(0, 0, 24, 12);
    app.add(s);
    TestScreen screen(app, 24, 12);
    const Theme& t = app.theme();
    int braille = 0;
    for (int y = 0; y < 12; ++y)
        for (int x = 0; x < 24; ++x) {
            const std::string r = screen.row(y);
            (void)r;
        }
    const std::string all = screen.text();
    for (std::size_t i = 0; i + 2 < all.size(); ++i)
        if (static_cast<unsigned char>(all[i]) == 0xE2 && (static_cast<unsigned char>(all[i + 1]) & 0xFC) == 0xA0) ++braille;
    check(braille > 10, "scatter: the points drawn as braille dots");
    check(screen.contains("QPSK"), "scatter: the title");
    check(countCells(screen, t.good) > 0, "scatter: the ideal points as crosses (good colour)");
    s.points.clear();
    s.references.clear();
    Scatter::Point nan = {std::nan(""), 1.0}, far = {1e300, -1e300};
    s.points.push_back(nan);
    s.points.push_back(far);
    s.range = 0;
    screen.frame();
    check(true, "scatter: NaN and huge values are drawn without trouble");
    saveSample(screenshotWidget(app, s), "scatter.png");
}

void testScatterCircles() {
    App app;
    Scatter s;
    std::vector<Scatter::Point> pts;
    for (int i = 0; i < 300; ++i) {
        Scatter::Point q = {1.5 * std::sin(i * 1.3), 1.5 * std::cos(i * 0.7)};
        pts.push_back(q);
    }
    Rgb ring = rgb(10, 200, 30);
    std::vector<Scatter::Circle> c;
    c.push_back(Scatter::Circle(0, 0, 2, "CEP"));
    Scatter::Circle big(0, 0, 4, "2DRMS");
    big.color = ring;
    big.useColor = true;
    c.push_back(big);
    s.setPoints(pts).setCircles(c).setAxes();
    s.bounds = rect(0, 0, 30, 15);
    app.add(s);
    TestScreen screen(app, 30, 15);
    check(screen.contains("CEP") && screen.contains("2DRMS"), "scatter circles: labels written", screen.text());
    check(countCells(screen, ring) > 8, "scatter circles: a ring in its own colour");
    // the range fits the largest circle: its dots reach the edge columns of the square
    int leftmost = 99, rightmost = -1;
    for (int y = 0; y < 15; ++y)
        for (int x = 0; x < 30; ++x)
            if (screen.at(x, y).fg == ring && screen.at(x, y).ch > 0x2800 && screen.at(x, y).ch <= 0x28FF) {
                leftmost = std::min(leftmost, x);
                rightmost = std::max(rightmost, x);
            }
    check(rightmost - leftmost >= 20, "scatter circles: the fitted range takes the circle in", std::to_string(rightmost - leftmost));
    s.circles.push_back(Scatter::Circle(std::nan(""), 0, 1, "nan"));
    s.circles.push_back(Scatter::Circle(0, 0, 1e300, "huge"));
    s.circles.push_back(Scatter::Circle(0, 0, -1, "negative"));
    s.range = 5;
    screen.frame();
    check(!screen.contains("nan") && !screen.contains("huge") && !screen.contains("negative"),
          "scatter circles: NaN, huge and negative circles are skipped");
    saveSample(screenshotWidget(app, s), "scatter-circles.png");
}

void testBarColors() {
    App app;
    BarChart b;
    Rgb green = rgb(20, 220, 40), red = rgb(230, 30, 30);
    b.bars.push_back(BarChart::Bar("01", 45, green));
    b.bars.push_back(BarChart::Bar("02", 20, red));
    BarChart::Bar plain = {"03", 30};
    b.bars.push_back(plain);
    b.min = 0;
    b.max = 50;
    b.reference = 25;
    b.bounds = rect(0, 0, 12, 8);
    app.add(b);
    TestScreen screen(app, 12, 8);
    const Theme& t = app.theme();
    int g = 0, r = 0, a = 0, ticks = 0;
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 12; ++x) {
            const Cell& c = screen.at(x, y);
            if (c.ch == ' ' || c.ch == 0) continue;
            if (c.fg == green || c.bg == green) ++g;
            if (c.fg == red || c.bg == red) ++r;
            if (c.fg == t.accent || c.bg == t.accent) ++a;
            if (c.ch == 0x2508) ++ticks;
        }
    check(g > 0 && r > 0 && a > 0, "bar chart: each bar in its own colour, the plain one in the accent");
    check(ticks >= 3, "bar chart: the reference drawn in the gaps", std::to_string(ticks));
    check(screen.contains("01") && screen.contains("03"), "bar chart: labels");
}

void testPolarPlot() {
    App app;
    PolarPlot sky;
    sky.setMask(10).setTitle("Sky");
    Rgb green = rgb(20, 220, 40);
    sky.markers.push_back(PolarPlot::Marker(0, 90, "Z", green));     // zenith
    sky.markers.push_back(PolarPlot::Marker(90, 0, "E1", green));    // east horizon
    sky.markers.push_back(PolarPlot::Marker(180, 45, "S45", green)); // south, half way
    PolarPlot::Marker pred(270, 30, "P", green);
    pred.filled = false;
    for (int k = 0; k < 20; ++k) {
        PolarPlot::Marker::Step st = {270.0 - k, 30 - k * 0.5};
        pred.trail.push_back(st);
    }
    sky.markers.push_back(pred);
    sky.markers.push_back(PolarPlot::Marker(45, -5, "below", green));  // under the horizon: not drawn
    int picked = -1;
    sky.onSelect = [&](int i) { picked = i; };
    sky.bounds = rect(0, 0, 40, 20);
    app.add(sky);
    TestScreen screen(app, 40, 20);
    int x, y;
    check(screen.contains("N") && screen.contains("S") && screen.contains("E") && screen.contains("W"), "polar plot: compass letters");
    check(screen.find("Z", x, y) && std::abs(x - 20) <= 1 && std::abs(y - 10) <= 1, "polar plot: the zenith in the middle",
          std::to_string(x) + "," + std::to_string(y));
    int ex = -1, ey = -1, sx = -1, sy = -1;
    check(screen.find("E1", ex, ey) && ex > 30 && std::abs(ey - 10) <= 1, "polar plot: azimuth 90 on the right edge (east)");
    check(screen.find("S45", sx, sy) && sy > 12 && sy < 18 && std::abs(sx - 19) <= 2, "polar plot: azimuth 180 below, half way out");
    check(!screen.contains("below"), "polar plot: a marker under the horizon is not drawn");
    check(screen.find("S45", sx, sy) && (screen.click(sx + 1, sy), picked == 2) && sky.selected == 2,
          "polar plot: a click on a marker selects it (onSelect)");
    check(screen.find("S45", sx, sy) && (screen.at(sx, sy).attrs & Reverse) != 0, "polar plot: the selected marker reversed");
    picked = -1;
    screen.click(1, 18);
    check(picked == -1, "polar plot: a click on empty sky selects nothing");
    check(screen.find("P", x, y) && screen.at(x, y).fg != green, "polar plot: a predicted (not filled) marker drawn dim");
    int dots = 0;
    for (int yy = 0; yy < 20; ++yy)
        for (int xx = 0; xx < 40; ++xx)
            if (screen.at(xx, yy).ch > 0x2800 && screen.at(xx, yy).ch <= 0x28FF) ++dots;
    check(dots > 40, "polar plot: rings and trail as braille dots");
    sky.markers.push_back(PolarPlot::Marker(std::nan(""), 40, "nan", green));
    sky.bounds = rect(0, 0, 3, 2);
    screen.frame();
    check(true, "polar plot: NaN directions and a tiny area are drawn without trouble");
    sky.bounds = rect(0, 0, 40, 20);
    screen.frame();
    check(!screen.contains("nan"), "polar plot: a NaN direction is not drawn");
    saveSample(screenshotWidget(app, sky), "polar-plot.png");
}

void testTimeline() {
    App app;
    Timeline tl;
    tl.lanes.push_back("data");
    tl.lanes.push_back("control");
    tl.spans.push_back(Timeline::Span(2.9, 14.1, 0, "L2 beacon"));
    tl.spans.push_back(Timeline::Span(16.0, 21.0, 1, "CQ"));
    tl.spans.push_back(Timeline::Span(24.2, 25.4, 0, "L2"));
    tl.setRange(0, 42).setUnits("s").setCursor(30);
    int picked = -1;
    tl.onSelect = [&](int i) { picked = i; };
    tl.bounds = rect(0, 0, 60, 3);
    app.add(tl);
    TestScreen screen(app, 60, 3);
    check(screen.contains("data") && screen.contains("control"), "timeline: lane names");
    check(screen.contains("L2 beacon") && screen.contains("CQ") && screen.contains("10s") && screen.contains("20s"), "timeline: span labels and a round-number axis", screen.text());
    int x, y;
    check(screen.find("L2 beacon", x, y) && (screen.click(x + 1, y), picked == 0) && tl.selected == 0, "timeline: a click on a span selects it (onSelect)");
    check(screen.find("CQ", x, y) && (screen.click(x, y), picked == 1), "timeline: the span on the other lane");
    picked = -1;
    screen.click(50, 1);
    check(picked == -1, "timeline: a click on empty track selects nothing");
    tl.from = tl.to = 0;  // fitted
    screen.frame();
    check(screen.contains("L2"), "timeline: fitted to its spans");
}

// LogicView: digital levels / edges / activity, an analog trace, labels
// and infos, grid, cursors, axis, selection by keys and clicks, onMouse
// with the time under the pointer, scrolling to the selected lane.
void testLogicView() {
    App app;
    const Theme& t = app.theme();
    LogicView lv;
    lv.setRange(-10, 0).setUnits("s").setDivisions(5);
    LogicView::Channel d("D6");
    d.info = "1kHz";
    for (int i = 0; i < 40; ++i) d.values.push_back(i < 10 ? 0.f : i < 20 ? 1.f : 0.f);  // low, high, low
    d.changes.assign(40, 0);
    d.changes[9] = 1;   // rise at the end of sample 9
    d.changes[19] = 1;  // fall at the end of sample 19
    for (int i = 30; i < 35; ++i) d.changes[i] = 4;  // fast activity
    lv.channels.push_back(d);
    LogicView::Channel a("A0", true);
    a.rows = 2;
    for (int i = 0; i < 40; ++i) a.values.push_back(static_cast<float>(i));  // a ramp
    lv.channels.push_back(a);
    LogicView::Channel h("hidden");
    h.hidden = true;
    lv.channels.push_back(h);
    LogicView::Channel v("var", true);
    v.rows = 1;
    v.values.assign(40, std::numeric_limits<float>::quiet_NaN());
    lv.channels.push_back(v);
    lv.cursors.push_back(LogicView::Cursor(-5, t.warn, "A"));
    int selectedCb = -2, activated = -1, mouseCh = -9;
    double mouseT = 1e9;
    lv.onSelect = [&](int i) { selectedCb = i; };
    lv.onActivate = [&](int i) { activated = i; };
    lv.onMouse = [&](double tt, int ch, const Event&) { mouseT = tt; mouseCh = ch; };
    app.setLayout(column().add(lv, flex()));
    TestScreen screen(app, 50, 5);
    check(lv.traceArea().x == 8, "logicview: label column fitted to the longest name + info", num(lv.traceArea().x));
    lv.labelWidth = 10;
    screen.frame();
    const Rect tr = lv.traceArea();
    check(tr.x == 10 && tr.width == 40 && tr.height == 4 && lv.traceColumns() == 40, "logicview: a fixed label column", i2s(tr.x, tr.width));
    check(screen.row(0).find("D6 1kHz") == 0 && screen.row(1).find("A0") == 0 && screen.text().find("hidden") == std::string::npos,
          "logicview: names, infos, hidden channel left out", screen.text());
    const int x0 = tr.x;
    check(screen.at(x0 + 2, 0).ch == 0x2581 && screen.at(x0 + 15, 0).ch == 0x2580 && screen.at(x0 + 9, 0).ch == 0x2502 &&
              screen.at(x0 + 19, 0).ch == 0x2502 && screen.at(x0 + 31, 0).ch == 0x2592,
          "logicview: low ▁, high ▀, edges │, activity ▒", screen.row(0));
    check(screen.at(x0 + 15, 0).fg == t.accent, "logicview: theme accent by default");
    // The ramp: the left end low in the lane, the right end high.
    bool leftLow = screen.at(x0, 2).ch != ' ' && screen.at(x0, 1).ch == ' ';
    bool rightHigh = screen.at(x0 + 39, 1).ch != ' ';
    check(leftLow && rightHigh, "logicview: analog trace rises across a two-row lane", screen.row(1) + "|" + screen.row(2));
    check(screen.row(3).find("var") == 0 && (screen.row(3).size() <= 10 || screen.row(3).substr(10).find_first_not_of(' ') == std::string::npos),
          "logicview: NaN samples draw nothing", screen.row(3));
    check(screen.row(4).find("-10s") != std::string::npos && screen.row(4).find("-2s") != std::string::npos && screen.row(4).find("t/s") == 0,
          "logicview: axis labels at the divisions", screen.row(4));
    const int cc = lv.columnOf(-5);
    check(cc == 20 && screen.at(x0 + cc, 4).ch == 0x25B2 && screen.at(x0 + cc + 1, 4).ch == 'A', "logicview: cursor ▲ and label on the axis",
          screen.row(4));
    check(screen.at(x0 + cc, 0).bg != screen.at(x0 + cc + 2, 0).bg, "logicview: cursor column tinted");
    check(screen.row(4).find("-8s") != std::string::npos && screen.row(4).find("-6s") == std::string::npos,
          "logicview: an axis label that would run into a cursor's mark is left out", screen.row(4));
    check(screen.at(x0 + 8, 3).bg != screen.at(x0 + 7, 3).bg, "logicview: grid division tinted");
    // Selection: keys skip the hidden channel.
    app.focus(lv);
    screen.key(terminal::KeyDown);
    check(lv.selected == 0 && selectedCb == 0, "logicview: ↓ selects the first channel");
    screen.key(terminal::KeyDown);
    screen.key(terminal::KeyDown);
    check(lv.selected == 3 && selectedCb == 3, "logicview: ↓ skips a hidden channel");
    check(screen.at(0, 3).bg == t.focus, "logicview: selected label highlighted while focused");
    screen.key(terminal::KeyEnter);
    check(activated == 3, "logicview: Enter activates the selected channel");
    screen.click(1, 0);
    check(lv.selected == 0 && selectedCb == 0, "logicview: a click on a label selects");
    screen.click(1, 0);
    check(activated == 0, "logicview: a click on the selected label activates");
    screen.click(x0 + 30, 1);
    check(lv.selected == 1 && mouseCh == 1 && std::fabs(mouseT - lv.timeAt(30)) < 1e-9 && std::fabs(mouseT - (-2.375)) < 1e-9,
          "logicview: a click on a trace selects it and reports the time under it");
    screen.wheel(x0 + 5, 4, true);
    check(mouseCh == -1, "logicview: wheel over the axis reports no channel");
    // Scrolling: lanes that do not fit follow the selection.
    screen.resize(50, 3);
    lv.selected = 3;
    screen.frame();
    check(lv.top > 0 && screen.row(0).find("var") == 0 && lv.channelAt(0) == 3 && screen.row(1).find("A0") == std::string::npos,
          "logicview: scrolls to keep the selected lane in sight", screen.text());
    // Resampling: more samples than columns still shows the activity.
    LogicView::Channel dense("fast");
    for (int i = 0; i < 4000; ++i) dense.values.push_back(i % 2 ? 1.f : 0.f);
    lv.channels.assign(1, dense);
    lv.selected = -1;
    lv.top = 0;
    screen.frame();
    check(screen.at(lv.traceArea().x + 5, 0).ch == 0x2592, "logicview: dense samples become activity shading", screen.row(0));
    check(lv.preferredSize(50, 10).height == 2, "logicview: preferred height is lanes plus axis");
}

int main() {
    testScreenshot();
    testScreenshotWidget();
    testPlotExport();
    testWaterfallExport();
    testComposer();
    testHeatmap();
    testGauge();
    testScatter();
    testScatterCircles();
    testBarColors();
    testPolarPlot();
    testTimeline();
    testLogicView();
    sampleScreen();
    std::printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
