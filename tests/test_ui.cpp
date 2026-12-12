// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   tests/test_ui.cpp
//
//  What this file does
//  -------------------
//  Unit tests for the drawing and interface layers: color.h, canvas.h,
//  ui.h, widgets.h and the input parser in terminal.h.  No terminal is
//  needed: widgets are drawn into a Surface and checked cell by cell, and
//  input is fed to gfx::terminal::parseEvent as raw bytes.
//
//      make test        (runs test-graphicx and test-ui)
// ============================================================================
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "graphicx/canvas.h"
#include "graphicx/image_io.h"
#include "graphicx/png.h"
#include "graphicx/color.h"
#include "graphicx/terminal.h"
#include "graphicx/ui.h"
#include "graphicx/views.h"
#include "graphicx/widgets.h"

namespace {

int failures = 0;
int checks = 0;

#define CHECK(cond)                                                    \
    do {                                                               \
        ++checks;                                                      \
        if (!(cond)) {                                                 \
            ++failures;                                                \
            std::printf("FAIL  %s:%d  %s\n", __FILE__, __LINE__, #cond); \
        }                                                              \
    } while (0)

using gfx::Rgb;
using gfx::rect;

const Rgb kBlack = gfx::rgb(0, 0, 0);
const Rgb kWhite = gfx::rgb(255, 255, 255);
const Rgb kRed = gfx::rgb(255, 0, 0);

int countColor(const gfx::Image& img, Rgb c) {
    int n = 0;
    for (int y = 0; y < img.height(); ++y)
        for (int x = 0; x < img.width(); ++x)
            if (img.get(x, y) == c) ++n;
    return n;
}

void testColor() {
    CHECK(gfx::hex(0x123456) == gfx::rgb(0x12, 0x34, 0x56));
    CHECK(gfx::hsv(0, 1, 1) == kRed);
    CHECK(gfx::hsv(120, 1, 1) == gfx::rgb(0, 255, 0));
    CHECK(gfx::lerp(kBlack, kWhite, 0.5) == gfx::rgb(128, 128, 128));
    CHECK(gfx::lerp(kBlack, kWhite, 2) == kWhite);  // clamped
    CHECK(gfx::colormap(gfx::Colormap::Grey, 0) == kBlack);
    CHECK(gfx::colormap(gfx::Colormap::Grey, 1) == kWhite);
    CHECK(gfx::colormap(gfx::Colormap::Grey, std::nan("")) == kBlack);
    CHECK(gfx::colormapTable(gfx::Colormap::Turbo).size() == 256);
    gfx::Colormap m;
    CHECK(gfx::parseColormap("inferno", m) && m == gfx::Colormap::Inferno);
    CHECK(!gfx::parseColormap("nope", m));
    CHECK(gfx::allColormaps().size() == 9);
    for (size_t i = 0; i < gfx::allColormaps().size(); ++i) {
        gfx::Colormap back;
        CHECK(gfx::parseColormap(gfx::colormapName(gfx::allColormaps()[i]), back) && back == gfx::allColormaps()[i]);
    }
    CHECK(gfx::theme("cyan").name == "cyan");
    CHECK(gfx::theme("unknown").name == "amber");
    CHECK(gfx::themeNames().size() == 11);
}

void testCanvasShapes() {
    gfx::Image img(20, 10, kBlack);
    gfx::Canvas c(img);
    c.pixel(-1, 0, kWhite);  // clipped silently
    c.pixel(25, 3, kWhite);
    CHECK(countColor(img, kWhite) == 0);

    c.line(0, 0, 19, 0, kWhite);
    CHECK(countColor(img, kWhite) == 20);
    c.clear(kBlack);
    c.line(0, 0, 9, 9, kWhite);  // diagonal: one pixel per row
    CHECK(countColor(img, kWhite) == 10);

    c.clear(kBlack);
    c.rect(rect(2, 2, 5, 4), kWhite);
    CHECK(countColor(img, kWhite) == 2 * 5 + 2 * 2);
    c.fillRect(rect(2, 2, 5, 4), kRed);
    CHECK(countColor(img, kRed) == 20);

    c.clear(kBlack);
    c.setClip(rect(0, 0, 10, 10));
    c.fillRect(rect(0, 0, 20, 10), kWhite);
    CHECK(countColor(img, kWhite) == 100);  // right half clipped
    c.resetClip();

    gfx::Image big(41, 41, kBlack);
    gfx::Canvas d(big);
    d.fillCircle(20, 20, 10, kWhite);
    int area = countColor(big, kWhite);
    CHECK(area > 300 && area < 360);  // pi * 10.5^2 = 346 (pixel centres within r + 0.5)
    d.clear(kBlack);
    d.circle(20, 20, 10, kWhite);
    CHECK(big.get(30, 20) == kWhite && big.get(10, 20) == kWhite && big.get(20, 10) == kWhite);
    CHECK(big.get(20, 20) == kBlack);

    d.clear(kBlack);
    std::vector<gfx::Point> tri;
    tri.push_back(gfx::point(0, 0));
    tri.push_back(gfx::point(40, 0));
    tri.push_back(gfx::point(0, 40));
    d.fillPolygon(tri, kWhite);
    int t = countColor(big, kWhite);
    CHECK(t > 780 && t < 900);  // ~ 40*40/2 + edges
    CHECK(big.get(5, 5) == kWhite && big.get(35, 35) == kBlack);

    d.clear(kBlack);
    d.fillEllipse(20, 20, 15, 5, kWhite);
    CHECK(big.get(34, 20) == kWhite && big.get(20, 26) == kBlack);

    d.clear(kBlack);
    d.pie(20, 20, 15, 0, 90, kWhite);  // top-right quarter
    CHECK(big.get(28, 12) == kWhite && big.get(12, 28) == kBlack);

    d.clear(kBlack);
    d.lineAA(0, 0.5, 40, 0.5, kWhite);  // half-covered rows: blended
    CHECK(big.get(20, 0).r > 60 && big.get(20, 0).r < 200);

    d.clear(kBlack);
    d.gradient(rect(0, 0, 41, 1), kBlack, kWhite);
    CHECK(big.get(0, 0) == kBlack && big.get(40, 0) == kWhite);

    d.clear(kBlack);
    d.thickLine(5, 20, 35, 20, 5, kWhite);
    CHECK(big.get(20, 18) == kWhite && big.get(20, 22) == kWhite && big.get(20, 25) == kBlack);
}

void testCanvasText() {
    CHECK(gfx::textWidth("AB") == 11);
    CHECK(gfx::textWidth("AB", gfx::Font::Font3x5, 2) == 14);
    CHECK(gfx::textHeight() == 7);
    gfx::Image img(60, 10, kBlack);
    gfx::Canvas c(img);
    int end = c.text(0, 0, "~", kWhite);  // last glyph of the table exists
    CHECK(end == 6);
    CHECK(countColor(img, kWhite) > 0);
    c.clear(kBlack);
    c.text(0, 0, "1", kWhite, gfx::Font::Font3x5);
    CHECK(countColor(img, kWhite) == 8);  // 010 110 010 010 111 = 1+2+1+1+3
}

void testCanvasImages() {
    gfx::Image src(2, 2, kWhite);
    src.set(0, 0, kRed);
    gfx::Image dst(10, 10, kBlack);
    gfx::Canvas c(dst);
    c.drawImage(src, 8, 8);
    CHECK(dst.get(8, 8) == kRed && dst.get(9, 9) == kWhite);
    c.drawImage(src, rect(0, 0, 4, 4), false);
    CHECK(dst.get(0, 0) == kRed && dst.get(1, 1) == kRed && dst.get(3, 3) == kWhite);
    c.clear(kBlack);
    c.drawSprite(src, 0, 0, kWhite);
    CHECK(dst.get(0, 0) == kRed && dst.get(1, 1) == kBlack);

    gfx::Image col(1, 4, kBlack);
    col.set(0, 0, kWhite);
    gfx::Canvas s(col);
    s.scroll(rect(0, 0, 1, 4), 0, 1, kRed);
    CHECK(col.get(0, 0) == kRed && col.get(0, 1) == kWhite && col.get(0, 2) == kBlack);
}

void testUtf8() {
    std::string s;
    gfx::ui::appendUtf8(s, 0x2580);
    CHECK(s == "\xE2\x96\x80");
    size_t pos = 0;
    CHECK(gfx::ui::nextCodePoint(s, pos) == 0x2580 && pos == 3);
    CHECK(gfx::ui::columns("a\xE2\x96\x80" "b") == 3);
    CHECK(gfx::ui::truncate("hello world", 5) == "hell\xE2\x80\xA6");
    CHECK(gfx::ui::truncate("hi", 5) == "hi");
    std::vector<std::string> lines = gfx::ui::wrap("the quick brown fox", 9);
    CHECK(lines.size() == 2 && lines[0] == "the quick" && lines[1] == "brown fox");
    lines = gfx::ui::wrap("abcdefghij", 4);
    CHECK(lines.size() == 3 && lines[0] == "abcd" && lines[2] == "ij");
    lines = gfx::ui::wrap("a\nb", 10);
    CHECK(lines.size() == 2 && lines[1] == "b");
}

void testPainter() {
    gfx::ui::Surface s(20, 6, kBlack);
    gfx::ui::Painter p(s);
    p.box(rect(0, 0, 20, 6), kWhite, gfx::ui::Border::Rounded, " T ");
    CHECK(s.at(0, 0).ch == 0x256D && s.at(19, 5).ch == 0x256F);
    CHECK(s.rowText(0).find(" T ") != std::string::npos);

    gfx::ui::Painter inner = p.sub(rect(1, 1, 5, 2));
    inner.text(0, 0, "abcdefgh", kRed);  // clipped at 5 columns
    CHECK(s.at(1, 1).ch == 'a' && s.at(5, 1).ch == 'e' && s.at(6, 1).ch == ' ');
    CHECK(s.at(1, 1).fg == kRed && s.at(1, 1).bg == kBlack);
    gfx::ui::Painter nested = inner.sub(rect(3, 0, 10, 1));  // can't escape its parent
    nested.text(0, 0, "XXXXXXXX", kWhite);
    CHECK(s.at(4, 1).ch == 'X' && s.at(5, 1).ch == 'X' && s.at(6, 1).ch == ' ');

    p.fill(rect(0, 0, 20, 6), kBlack);
    p.bar(rect(0, 0, 10, 1), 0.55, kWhite, kBlack);  // 5.5 cells
    CHECK(s.at(4, 0).ch == 0x2588 && s.at(5, 0).ch == 0x258C && s.at(6, 0).ch == ' ');
    p.columnBar(rect(0, 2, 1, 4), 0.5, kWhite, kBlack);  // two full cells from the bottom
    CHECK(s.at(0, 5).ch == 0x2588 && s.at(0, 4).ch == 0x2588 && s.at(0, 3).ch == ' ');

    p.text(rect(0, 1, 20, 1), "mid", kWhite, gfx::Align::Center);
    CHECK(s.rowText(1).substr(8, 3) == "mid");
}

void testPixelModes() {
    // A 2x4 image: left column white, right column black.
    gfx::Image img(2, 4, kBlack);
    for (int y = 0; y < 4; ++y) img.set(0, y, kWhite);
    gfx::ui::Surface s(1, 1, kBlack);
    gfx::ui::Painter p(s);
    p.image(rect(0, 0, 1, 1), img, gfx::ui::PixelMode::Braille, gfx::Filter::Nearest);
    CHECK(s.at(0, 0).ch == 0x2800 + 0x47);  // dots 1, 2, 3, 7 (left column)
    CHECK(s.at(0, 0).fg == kWhite && s.at(0, 0).bg == kBlack);
    p.image(rect(0, 0, 1, 1), img, gfx::ui::PixelMode::Quadrants, gfx::Filter::Box);
    CHECK(s.at(0, 0).ch == 0x258C);  // ▌ left half
    p.image(rect(0, 0, 1, 1), img, gfx::ui::PixelMode::HalfBlocks, gfx::Filter::Box);
    CHECK(s.at(0, 0).ch == ' ' || s.at(0, 0).ch == 0x2580);  // averaged: same gray top and bottom
    gfx::Image flat(2, 2, kRed);
    p.image(rect(0, 0, 1, 1), flat, gfx::ui::PixelMode::Quadrants);
    CHECK(s.at(0, 0).ch == ' ' && s.at(0, 0).bg == kRed);
}

void testDotsMode() {
    using gfx::ui::Dither;
    using gfx::ui::DotOptions;
    using gfx::ui::PixelMode;
    const gfx::Rgb blue = gfx::rgb(10, 20, 200), panel = gfx::rgb(30, 30, 30);
    // White left column, black right: dots on the left only, in white; the
    // background stays the panel's.
    gfx::Image img(2, 4, kBlack);
    for (int y = 0; y < 4; ++y) img.set(0, y, kWhite);
    gfx::ui::Surface s(2, 1, panel);
    gfx::ui::Painter p(s);
    DotOptions hard;
    hard.dither = Dither::None;
    p.image(rect(0, 0, 1, 1), img, PixelMode::Dots, gfx::Filter::Nearest, hard);
    CHECK(s.at(0, 0).ch == 0x2800 + 0x47);
    CHECK(s.at(0, 0).fg == kWhite && s.at(0, 0).bg == panel);
    // Inverted: the dark column lights.
    hard.invert = true;
    p.image(rect(0, 0, 1, 1), img, PixelMode::Dots, gfx::Filter::Nearest, hard);
    CHECK(s.at(0, 0).ch == 0x2800 + 0xB8 && s.at(0, 0).bg == panel);
    // All black: an empty cell over the panel (what was there is cleared).
    p.image(rect(0, 0, 1, 1), gfx::Image(2, 4, kBlack), PixelMode::Dots, gfx::Filter::Nearest);
    CHECK(s.at(0, 0).ch == ' ' && s.at(0, 0).bg == panel);
    // The dot colour is the lit pixels' own.
    p.image(rect(0, 0, 1, 1), gfx::Image(2, 4, blue), PixelMode::Dots, gfx::Filter::Nearest, DotOptions());
    CHECK(s.at(0, 0).fg == blue);
    // Mid grey: about half the dots, by either dither; white: all, black: none.
    const int kW = 16, kH = 8;
    for (int d = 0; d < 2; ++d) {
        DotOptions o;
        o.dither = d == 0 ? Dither::Ordered : Dither::Diffuse;
        gfx::ui::Surface g(kW, kH, panel);
        gfx::ui::Painter gp(g);
        gp.image(rect(0, 0, kW, kH), gfx::Image(kW * 2, kH * 4, gfx::rgb(128, 128, 128)), PixelMode::Dots, gfx::Filter::Nearest, o);
        int lit = 0;
        for (int y = 0; y < kH; ++y)
            for (int x = 0; x < kW; ++x) {
                const std::uint32_t c = g.at(x, y).ch;
                if (c >= 0x2800 && c <= 0x28FF)
                    for (unsigned b = c - 0x2800; b; b >>= 1) lit += static_cast<int>(b & 1);
            }
        const int all = kW * kH * 8;
        CHECK(lit > all * 2 / 5 && lit < all * 3 / 5);
        gp.image(rect(0, 0, kW, kH), gfx::Image(kW * 2, kH * 4, kWhite), PixelMode::Dots, gfx::Filter::Nearest, o);
        CHECK(g.at(3, 3).ch == 0x28FF);
        gp.image(rect(0, 0, kW, kH), gfx::Image(kW * 2, kH * 4, kBlack), PixelMode::Dots, gfx::Filter::Nearest, o);
        CHECK(g.at(3, 3).ch == ' ');
    }
    // Partly off the surface (and a huge r): only the visible cells drawn.
    gfx::ui::Surface small(4, 2, panel);
    gfx::ui::Painter sp(small);
    sp.image(rect(-100000, -3, 200000, 9), gfx::Image(64, 64, kWhite), PixelMode::Dots);
    CHECK(small.at(0, 0).ch == 0x28FF && small.at(3, 1).ch == 0x28FF);
}

void testDotCanvas() {
    gfx::ui::DotCanvas d(3, 2);
    CHECK(d.dotWidth() == 6 && d.dotHeight() == 8);
    d.set(0, 0, kRed);
    d.set(1, 3, kRed);
    CHECK(d.get(0, 0) && d.get(1, 3) && !d.get(1, 0));
    d.set(100, 100, kRed);  // ignored
    gfx::ui::Surface s(3, 2, kBlack);
    gfx::ui::Painter p(s);
    d.paint(p);
    CHECK(s.at(0, 0).ch == 0x2800 + 0x01 + 0x80 && s.at(0, 0).fg == kRed);
    CHECK(s.at(1, 0).ch == ' ');
    d.clear();
    d.line(0, 0, 5, 7, kWhite);
    CHECK(d.get(0, 0) && d.get(5, 7));
}

void testDisplay() {
    gfx::ui::Surface s(4, 2, kBlack);
    gfx::ui::Painter p(s);
    p.text(0, 0, "ab", kWhite);
    gfx::ui::Display d(gfx::ColorMode::TrueColor);
    std::string out;
    d.render(s, out);
    CHECK(out.find("\x1b[1;1H") != std::string::npos);
    CHECK(out.find("ab") != std::string::npos);
    CHECK(out.find("38;2;255;255;255") != std::string::npos);
    out.clear();
    d.render(s, out);  // nothing changed: no cell output
    CHECK(out.find('H') == std::string::npos || out.find("ab") == std::string::npos);
    CHECK(out.find("ab") == std::string::npos);
    p.put(3, 1, 'z', kRed, kBlack, gfx::ui::Bold);
    out.clear();
    d.render(s, out);
    CHECK(out.find("\x1b[2;4H") != std::string::npos && out.find('z') != std::string::npos);
    CHECK(out.find("\x1b[0;1;38;2;255;0;0;48;2;0;0;0m") != std::string::npos);
    gfx::ui::Display d256(gfx::ColorMode::Palette256);
    out.clear();
    d256.render(s, out);
    CHECK(out.find("38;5;196") != std::string::npos);
    // setOrigin: the same surface drawn from column 11, row 6 (1-based);
    // setSynchronized(false): no ?2026 wrapper.
    gfx::ui::Display placed(gfx::ColorMode::TrueColor);
    placed.setOrigin(10, 5);
    placed.setSynchronized(false);
    out.clear();
    placed.render(s, out);
    CHECK(out.find("\x1b[6;11H") != std::string::npos && out.find("\x1b[1;1H") == std::string::npos);
    CHECK(out.find("\x1b[7;11H") != std::string::npos && out.find('z') != std::string::npos);  // the second row starts at row 7, column 11
    CHECK(out.find("2026") == std::string::npos);
    out.clear();
    placed.setOrigin(10, 5);  // unchanged: nothing to redraw
    placed.render(s, out);
    CHECK(out.find("ab") == std::string::npos);
    placed.setOrigin(0, 0);  // moved: everything again, at the corner
    out.clear();
    placed.render(s, out);
    CHECK(out.find("\x1b[1;1H") != std::string::npos && out.find("ab") != std::string::npos);
}

void testLayout() {
    std::vector<gfx::ui::Size> sizes;
    sizes.push_back(gfx::ui::fixed(10));
    sizes.push_back(gfx::ui::flex(1));
    sizes.push_back(gfx::ui::flex(1));
    std::vector<gfx::Rect> r = gfx::ui::splitColumns(rect(0, 0, 31, 5), sizes, 1);
    CHECK(r.size() == 3 && r[0].width == 10 && r[1].x == 11 && r[1].width + r[2].width == 19);
    CHECK(r[2].right() == 31);
    sizes.clear();
    sizes.push_back(gfx::ui::percent(50));
    sizes.push_back(gfx::ui::flex());
    r = gfx::ui::splitRows(rect(0, 0, 10, 20), sizes);
    CHECK(r[0].height == 10 && r[1].y == 10 && r[1].height == 10);
    sizes.clear();
    sizes.push_back(gfx::ui::fixed(30));
    sizes.push_back(gfx::ui::fixed(30));
    r = gfx::ui::splitRows(rect(0, 0, 10, 40), sizes);  // too big: shrunk
    CHECK(r[0].height + r[1].height == 40);
    gfx::Rect c = gfx::ui::centered(rect(0, 0, 10, 10), 4, 2);
    CHECK(c.x == 3 && c.y == 4);
}

void testInputParser() {
    using namespace gfx::terminal;
    Event e;
    std::string in = "a\x1b[A\x1b[1;5C\x1b[5~\x1b[<0;10;5M\x1b[<0;10;5m\x1b[<64;3;3M\x03\xE2\x82\xAC\x1bx\x1b[Z\x1bOP";
    CHECK(parseEvent(in, e) && e.isChar('a'));
    CHECK(parseEvent(in, e) && e.isKey(KeyUp) && !e.ctrl);
    CHECK(parseEvent(in, e) && e.isKey(KeyRight) && e.ctrl);
    CHECK(parseEvent(in, e) && e.isKey(KeyPageUp));
    CHECK(parseEvent(in, e) && e.type == EventType::Mouse && e.button == MouseButton::Left &&
          e.action == MouseAction::Press && e.x == 9 && e.y == 4);
    CHECK(parseEvent(in, e) && e.type == EventType::Mouse && e.action == MouseAction::Release);
    CHECK(parseEvent(in, e) && e.type == EventType::Mouse && e.button == MouseButton::WheelUp);
    CHECK(parseEvent(in, e) && e.key == 'c' && e.ctrl);
    CHECK(parseEvent(in, e) && e.key == 0x20AC);
    CHECK(parseEvent(in, e) && e.key == 'x' && e.alt);
    CHECK(parseEvent(in, e) && e.isKey(KeyBackTab));
    CHECK(parseEvent(in, e) && e.isKey(KeyF1));
    CHECK(in.empty() && !parseEvent(in, e));
    std::string partial = "\x1b[1;";
    CHECK(!parseEvent(partial, e) && partial == "\x1b[1;");  // waits for the rest
    std::string esc = "\x1b";
    CHECK(parseEvent(esc, e) && e.isKey(KeyEscape));
    e = Event();
    e.type = EventType::Key;
    e.key = KeyF5;
    e.ctrl = true;
    CHECK(keyName(e) == "Ctrl+F5");
}

gfx::terminal::Event key(int k) {
    gfx::terminal::Event e;
    e.type = gfx::terminal::EventType::Key;
    e.key = k;
    return e;
}

gfx::terminal::Event click(int x, int y, gfx::terminal::MouseAction a = gfx::terminal::MouseAction::Press) {
    gfx::terminal::Event e;
    e.type = gfx::terminal::EventType::Mouse;
    e.button = gfx::terminal::MouseButton::Left;
    e.action = a;
    e.x = x;
    e.y = y;
    return e;
}

void testWidgets() {
    using namespace gfx::ui;
    App app(gfx::theme("amber"));
    int pressed = 0;
    Button b("Go");
    b.bounds = rect(0, 0, 8, 1);
    b.onPress = [&]() { ++pressed; };
    Slider sl("Vol", 0, 10, 5);
    sl.step = 1;
    sl.bounds = rect(0, 2, 30, 1);
    RadioGroup rg;
    rg.options.push_back("AM");
    rg.options.push_back("FM");
    rg.options.push_back("USB");
    rg.bounds = rect(0, 4, 30, 1);
    int mode = -1;
    rg.onChange = [&](int i) { mode = i; };
    TextInput ti("freq");
    ti.bounds = rect(0, 6, 20, 1);
    std::string submitted;
    ti.onSubmit = [&](const std::string& s) { submitted = s; };
    app.add(b);
    app.add(sl);
    app.add(rg);
    app.add(ti);

    CHECK(app.focused() == &b);
    app.dispatch(key(gfx::terminal::KeyEnter));
    CHECK(pressed == 1);
    app.dispatch(click(3, 0));
    app.dispatch(click(3, 0, gfx::terminal::MouseAction::Release));
    CHECK(pressed == 2);

    app.dispatch(key(gfx::terminal::KeyTab));
    CHECK(app.focused() == &sl);
    app.dispatch(key(gfx::terminal::KeyRight));
    CHECK(sl.value == 6);
    app.dispatch(key(gfx::terminal::KeyEnd));
    CHECK(sl.value == 10);

    app.dispatch(key(gfx::terminal::KeyTab));
    app.dispatch(key(gfx::terminal::KeyRight));
    CHECK(rg.selected == 1 && mode == 1);
    // Click on "USB": options are " AM " " FM " " USB " separated by 1.
    app.dispatch(click(11, 4));
    CHECK(rg.selected == 2);

    app.focus(ti);
    app.dispatch(key('1'));
    app.dispatch(key('4'));
    app.dispatch(key('5'));
    app.dispatch(key(gfx::terminal::KeyBackspace));
    app.dispatch(key(gfx::terminal::KeyEnter));
    CHECK(submitted == "14");

    bool quitBound = false;
    app.bindKey('q', [&]() { quitBound = true; });
    app.focus(b);
    app.dispatch(key('q'));
    CHECK(quitBound);

    // Menu popup: Down + Enter picks the second item and closes.
    Menu m;
    m.addItem("One");
    m.addSeparator();
    m.addItem("Two", "F2");
    int picked = -1;
    m.onPick = [&](int i) { picked = i; };
    m.place(5, 5, rect(0, 0, 80, 24));
    app.openPopup(m);
    CHECK(app.popupOpen());
    app.dispatch(key(gfx::terminal::KeyDown));
    app.dispatch(key(gfx::terminal::KeyEnter));
    CHECK(picked == 2 && !app.popupOpen());

    // Drawing: a Meter and a Plot render without touching outside bounds.
    Surface s(40, 10, gfx::theme("amber").background);
    Painter p(s);
    Meter meter;
    meter.min = 0;
    meter.max = 10;
    meter.update(5);
    meter.label = "S";
    meter.bounds = rect(0, 0, 20, 2);
    Painter mp = p.sub(meter.bounds);
    meter.draw(mp, app.theme(), false);
    CHECK(s.at(2, 0).ch == 0x25AE);  // lit segment
    CHECK(s.at(19, 0).ch == 0x25AF);  // unlit

    Plot plot;
    plot.bounds = rect(0, 2, 40, 8);
    Plot::Series series;
    series.color = kRed;
    series.useColor = true;
    series.fill = false;
    for (int i = 0; i < 100; ++i) series.y.push_back(std::sin(i / 10.0));
    plot.series.push_back(series);
    plot.xMin = 0;
    plot.xMax = 100;
    Painter pp = p.sub(plot.bounds);
    plot.draw(pp, app.theme(), false);
    int dots = 0;
    for (int y = 2; y < 10; ++y)
        for (int x = 0; x < 40; ++x)
            if (s.at(x, y).ch >= 0x2800 && s.at(x, y).ch <= 0x28FF && s.at(x, y).fg == kRed) ++dots;
    CHECK(dots > 20);
    CHECK(plot.columnOf(50) > plot.plotArea().x && plot.columnOf(50) < plot.plotArea().right());
    CHECK(std::fabs(plot.xAt(plot.columnOf(50)) - 50) < 100.0 / plot.plotArea().width + 1e-9);

    // Plot::Style: Line never fills below the trace, Filled always does,
    // AsSeries follows each Series' fill.
    {
        Plot sp;
        sp.showAxes = sp.showGrid = false;
        sp.bounds = rect(0, 0, 20, 6);
        sp.xMin = 0;
        sp.xMax = 1;
        sp.yMin = 0;
        sp.yMax = 1;
        Plot::Series flat(std::vector<double>(40, 0.8), kRed, true);
        sp.series.push_back(flat);
        int filledCells[3] = {0, 0, 0};
        const Plot::Style styles[3] = {Plot::Style::AsSeries, Plot::Style::Line, Plot::Style::Filled};
        for (int k = 0; k < 3; ++k) {
            sp.style = styles[k];
            if (k == 2) sp.series[0].fill = false;  // Filled wins over the series
            Surface ss(20, 6, kBlack);
            Painter sp2(ss);
            sp.draw(sp2, app.theme(), false);
            for (int x = 0; x < 20; ++x) filledCells[k] += ss.at(x, 5).ch >= 0x2800 && ss.at(x, 5).ch <= 0x28FF;
        }
        CHECK(filledCells[0] == 20);  // AsSeries + fill: the bottom row filled
        CHECK(filledCells[1] == 0);   // Line: nothing below the trace
        CHECK(filledCells[2] == 20);  // Filled: filled although the series says not
    }

    // Plot::Style::Shaded: a soft glow of the line's colour under it, by
    // height, never in a cell the line crosses, and in the theme's colours.
    {
        const char* themeNames[2] = {"amber", "cyan"};
        for (int k = 0; k < 2; ++k) {
            const gfx::Theme th = gfx::theme(themeNames[k]);
            Plot sp;
            sp.showAxes = sp.showGrid = false;
            sp.bounds = rect(0, 0, 10, 8);
            sp.xMin = 0;
            sp.xMax = 1;
            sp.yMin = 0;
            sp.yMax = 1;
            sp.style = Plot::Style::Shaded;
            std::vector<double> y(20, 0.2);  // low on the left half...
            for (int i = 10; i < 20; ++i) y[static_cast<size_t>(i)] = 0.9;  // ...high on the right
            sp.series.push_back(Plot::Series(y, true));  // fill: shaded (theme accent)
            Plot::Series peak(std::vector<double>(20, 0.5), kRed);  // no fill: a plain line
            sp.series.push_back(peak);
            Surface ss(10, 8, th.background);
            Painter p2(ss);
            sp.draw(p2, th, false);
            const Rgb bg = th.background;
            CHECK(ss.at(8, 0).bg == bg);                      // the line's own cell (top row): no glow above or in it
            CHECK(ss.at(8, 2).bg != bg && ss.at(8, 7).bg != bg);  // under the high line: glow down to the floor
            CHECK(ss.at(2, 2).bg == bg);                      // above the low line: nothing
            // Stronger higher up, and towards the theme's accent (not red).
            const Rgb hi = ss.at(8, 2).bg, lo = ss.at(8, 7).bg;
            const int dHi = std::abs(hi.r - bg.r) + std::abs(hi.g - bg.g) + std::abs(hi.b - bg.b);
            const int dLo = std::abs(lo.r - bg.r) + std::abs(lo.g - bg.g) + std::abs(lo.b - bg.b);
            CHECK(dHi > dLo && dLo > 0);
            CHECK(hi == gfx::lerp(bg, th.accent, 0.45 + (0.05 - 0.45) * 2.0 / 7.0));
        }
    }

    // Plot::Style::Dots: a halftone of dots under the line (denser higher
    // up), nothing above it, the background untouched, the line's cell in
    // the line's colour.
    {
        const gfx::Theme th = gfx::theme("amber");
        Plot sp;
        sp.showAxes = sp.showGrid = false;
        sp.bounds = rect(0, 0, 10, 8);
        sp.xMin = 0;
        sp.xMax = 1;
        sp.yMin = 0;
        sp.yMax = 1;
        sp.style = Plot::Style::Dots;
        std::vector<double> y(20, 0.2);
        for (int i = 10; i < 20; ++i) y[static_cast<size_t>(i)] = 1.0;  // high on the right
        sp.series.push_back(Plot::Series(y, true));
        Surface ss(10, 8, th.background);
        Painter p2(ss);
        sp.draw(p2, th, false);
        bool bgKept = true;
        for (int yy = 0; yy < 8; ++yy)
            for (int xx = 0; xx < 10; ++xx) bgKept = bgKept && ss.at(xx, yy).bg == th.background;
        CHECK(bgKept);
        CHECK(ss.at(2, 1).ch == ' ');  // above the low line: nothing
        CHECK(ss.at(7, 0).fg == th.accent);  // the line's own cell
        int upper = 0, lower = 0;  // dots lit under the high line: rows 1-3 and 5-7
        for (int xx = 5; xx < 10; ++xx)
            for (int yy = 1; yy < 8; ++yy) {
                const std::uint32_t c = ss.at(xx, yy).ch;
                if (c < 0x2800 || c > 0x28FF || yy == 4) continue;
                int bits = 0;
                for (unsigned b2 = c - 0x2800; b2; b2 >>= 1) bits += static_cast<int>(b2 & 1);
                (yy < 4 ? upper : lower) += bits;
            }
        CHECK(upper > lower && lower > 0);
        CHECK(ss.at(7, 6).fg != th.accent && ss.at(7, 6).ch != ' ');  // halftone dots: dimmer than the line
    }

    // Plot::Style::Ascii: plain characters for the line (no braille), | on
    // a steep step, and the glow under it in the background.
    {
        const gfx::Theme th = gfx::theme("cyan");
        Plot sp;
        sp.showAxes = sp.showGrid = false;
        sp.bounds = rect(0, 0, 10, 8);
        sp.xMin = 0;
        sp.xMax = 1;
        sp.yMin = 0;
        sp.yMax = 1;
        sp.style = Plot::Style::Ascii;
        std::vector<double> y(10, 0.0);  // the floor: _ in the bottom cell
        for (int i = 5; i < 10; ++i) y[static_cast<size_t>(i)] = 1.0;  // the top: ' in the top cell
        sp.series.push_back(Plot::Series(y, true));
        Surface ss(10, 8, th.background);
        Painter p2(ss);
        sp.draw(p2, th, false);
        bool asciiOnly = true, anyLine = false;
        for (int yy = 0; yy < 8; ++yy)
            for (int xx = 0; xx < 10; ++xx) {
                const std::uint32_t ch = ss.at(xx, yy).ch;
                asciiOnly = asciiOnly && ch < 128;
                anyLine = anyLine || ch == '\'' || ch == '-' || ch == '_';
            }
        CHECK(asciiOnly && anyLine);                                   // only ASCII, the line drawn
        CHECK(ss.at(7, 0).ch == '\'' && ss.at(7, 0).fg == th.accent);  // high value: ' at the top, theme colour
        CHECK(ss.at(2, 7).ch == '_');                                  // low value: _ at the bottom
        CHECK(ss.at(5, 3).ch == '|');                                  // the steep step joined
        CHECK(ss.at(7, 0).bg == th.background && ss.at(7, 1).bg != th.background && ss.at(7, 7).bg != th.background);
        CHECK(ss.at(2, 6).bg == th.background);                        // nothing above the low line        // AsciiLine: the same characters, no background at all.
        sp.style = Plot::Style::AsciiLine;
        Surface sl(10, 8, th.background);
        Painter p3(sl);
        sp.draw(p3, th, false);
        bool plain = true;
        for (int yy = 0; yy < 8; ++yy)
            for (int xx = 0; xx < 10; ++xx) plain = plain && sl.at(xx, yy).bg == th.background;
        CHECK(plain);
        CHECK(sl.at(7, 0).ch == '\'' && sl.at(2, 7).ch == '_' && sl.at(5, 3).ch == '|');
    }

    // Plot::spans: a strip with labels at the top (or bottom); marker
    // labels move one row inwards when they would share its row.
    {
        Plot sp;
        sp.showAxes = sp.showGrid = false;
        sp.bounds = rect(0, 0, 40, 6);
        sp.xMin = 0;
        sp.xMax = 40;
        sp.spans.push_back(Plot::Span(0, 20, gfx::rgb(255, 255, 255), "40m"));
        sp.spans.push_back(Plot::Span(20, 40, gfx::rgb(0, 0, 160), "a label much too long for its span"));
        sp.spans.push_back(Plot::Span(100, 200, kRed, "off"));  // out of view: nothing
        sp.markers.push_back(Plot::Marker(30, kRed, "M"));
        Surface ss(40, 6, kBlack);
        Painter p2(ss);
        sp.draw(p2, app.theme(), false);
        std::string top;
        for (int x = 0; x < 40; ++x) top += static_cast<char>(ss.at(x, 0).ch < 128 ? ss.at(x, 0).ch : '?');
        CHECK(top.find("40m") != std::string::npos && top.find("much") == std::string::npos);
        CHECK(ss.at(top.find("40m"), 0).fg == gfx::rgb(0, 0, 0));       // dark ink on a light span
        CHECK(ss.at(30, 0).bg == gfx::rgb(0, 0, 160) || ss.at(30, 0).ch == 0x2502);  // the second span (a marker line may cross)
        CHECK(ss.at(30, 1).ch == 'M');                                    // the marker's label one row down
        CHECK(ss.at(30, 0).fg != kRed || ss.at(30, 0).ch != 'M');
        sp.spansAtBottom = true;
        sp.markerLabelsAtBottom = true;
        Surface sb(40, 6, kBlack);
        Painter p3(sb);
        sp.draw(p3, app.theme(), false);
        std::string bottom;
        for (int x = 0; x < 40; ++x) bottom += static_cast<char>(sb.at(x, 5).ch < 128 ? sb.at(x, 5).ch : '?');
        CHECK(bottom.find("40m") != std::string::npos && sb.at(30, 4).ch == 'M');
    }

    Waterfall wf;
    wf.bounds = rect(0, 0, 10, 3);
    wf.low = 0;
    wf.high = 1;
    std::vector<float> row(20, 1.0f);
    wf.addRow(row);
    Surface ws(10, 3, kBlack);
    Painter wp(ws);
    wf.draw(wp, app.theme(), false);
    CHECK(ws.at(5, 0).fg == gfx::colormap(gfx::Colormap::Classic, 1.0));  // newest row on top

    BigText big("12.5");
    int bw, bh;
    big.measure(bw, bh);
    CHECK(bw == 8 && bh == 3);  // 3x5 font in quadrants: 15+1 px wide, 5+1 high
    // scale 2 (D16): every font pixel 2 x 2: 5x7 in half blocks, "AB" =
    // (12-1)*2+2 = 24 px wide, 7*2+2 = 16 high: 24 x 8 cells; drawn in them.
    BigText big2("AB");
    big2.font = gfx::Font::Font5x7;
    big2.mode = PixelMode::HalfBlocks;
    big2.scale = 2;
    big2.measure(bw, bh);
    CHECK(bw == 24 && bh == 8);
    Surface b2s(24, 8, kBlack);
    Painter b2p(b2s);
    big2.draw(b2p, app.theme(), false);
    int inked = 0;
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 24; ++x) inked += b2s.at(x, y).fg == app.theme().accent || b2s.at(x, y).bg == app.theme().accent;
    CHECK(inked > 40 && b2s.at(23, 7).bg == kBlack);  // the letters, twice as big; the margin left as it was
    big2.scale = 0;
    big2.measure(bw, bh);
    CHECK(bw == 12 && bh == 4);  // out of range: the nearest (1)

    // SegmentDisplay: "8.1" = margin, 8 (3 + gap), point (1 + gap), 1 (3 + gap).
    SegmentDisplay lcd("8.1");
    CHECK(lcd.columnsFor(lcd.text) == 11 && lcd.preferredSize(80, 3).height == 3);
    CHECK(SegmentDisplay::segments('8') == 127 && SegmentDisplay::segments('1') == 6 && SegmentDisplay::segments(' ') == 0);
    Surface ls(11, 3, kBlack);
    Painter lp(ls);
    lcd.draw(lp, app.theme(), false);
    CHECK(ls.at(0, 0).bg == lcd.glass && ls.at(2, 0).bg == lcd.lit);      // margin glass; the 8's top segment lit
    CHECK(ls.at(1, 0).bg == lcd.lit && ls.at(3, 0).bg == lcd.lit);        // 3 columns: the corners joined (legible)
    CHECK(ls.at(5, 2).bg == lcd.lit && ls.at(4, 2).bg == lcd.glass);      // the point, glass beside it
    CHECK(ls.at(7, 1).fg == lcd.ghost && ls.at(9, 1).fg == lcd.lit);      // the 1: left side a ghost, right side lit
    // Bigger: 5 rows by 6 columns; 7 by 8 gets bars two thick.
    SegmentDisplay seg("8");
    seg.digitWidth = 6;
    seg.digitHeight = 5;
    CHECK(seg.columnsFor("8.8") == 1 + 7 + 2 + 7 && seg.preferredSize(80, 9).height == 5);
    Surface bs(8, 5, kBlack);
    Painter bp(bs);
    seg.draw(bp, app.theme(), false);
    // Pixel rows: 0 margin, 1 a, 2-3 f/b, 4 g (as thin as a and d), 5-7 e/c, 8 d, 9 margin.
    CHECK(bs.at(1, 0).bg == lcd.glass && bs.at(2, 0).bg == lcd.lit && bs.at(5, 0).bg == lcd.lit);  // a between the sides
    CHECK(bs.at(1, 1).fg == lcd.lit && bs.at(1, 2).fg == lcd.glass && bs.at(2, 2).fg == lcd.lit && bs.at(2, 2).bg == lcd.glass);  // f; the corner glass; g (1 thick)
    CHECK(bs.at(3, 4).fg == lcd.lit && bs.at(3, 4).bg == lcd.glass && bs.at(6, 3).fg == lcd.lit);  // d, the margin under it; c
    CHECK(bs.at(1, 1).bg == lcd.lit && bs.at(1, 2).bg == lcd.lit && bs.at(1, 3).fg == lcd.lit && bs.at(1, 3).bg == lcd.lit);  // sides: 2 rows above, the spare row below (3)
    // A unit on the glass after the digits, on the last row.
    seg.unit = "MHz";
    CHECK(seg.columnsFor("8") == 1 + 7 + 3 + 1);
    Surface us(12, 5, kBlack);
    Painter up(us);
    seg.draw(up, app.theme(), false);
    CHECK(us.at(8, 4).ch == 'M' && us.at(10, 4).ch == 'z' && us.at(8, 4).fg == seg.lit && us.at(8, 4).bg == seg.glass && us.at(11, 4).bg == seg.glass);
    seg.unit.clear();
    seg.digitWidth = 8;
    seg.digitHeight = 7;
    CHECK(seg.columnsFor("8.8") == 1 + 9 + 3 + 9);
}

bool sameImage(const gfx::Image& a, const gfx::Image& b) {
    if (a.width() != b.width() || a.height() != b.height()) return false;
    for (int y = 0; y < a.height(); ++y)
        for (int x = 0; x < a.width(); ++x)
            if (a.get(x, y) != b.get(x, y)) return false;
    return true;
}

void testPng() {
    // Colour noise (incompressible), a gradient (compressible), a grey image.
    gfx::Image noise(37, 23);
    unsigned seed = 12345;
    for (int y = 0; y < noise.height(); ++y)
        for (int x = 0; x < noise.width(); ++x) {
            seed = seed * 1103515245u + 12345u;
            noise.set(x, y, gfx::rgb(static_cast<std::uint8_t>(seed >> 16), static_cast<std::uint8_t>(seed >> 8), static_cast<std::uint8_t>(seed >> 24)));
        }
    gfx::Image grad(300, 200);
    gfx::Canvas(grad).gradient(rect(0, 0, 300, 200), gfx::Colormap::Turbo);
    gfx::Image grey(180, 90);
    for (int y = 0; y < 90; ++y)
        for (int x = 0; x < 180; ++x) {
            std::uint8_t v = static_cast<std::uint8_t>((x * 7 + y * 3) & 0xFF);
            grey.set(x, y, gfx::rgb(v, v, v));
        }
    const gfx::Image* images[3] = {&noise, &grad, &grey};
    for (int i = 0; i < 3; ++i) {
        std::string png = gfx::encodePng(*images[i]);
        CHECK(png.size() > 8 && png.compare(1, 3, "PNG") == 0);
        gfx::Image back = gfx::loadImageFromMemory(png.data(), png.size());
        CHECK(sameImage(back, *images[i]));
    }
    std::string g = gfx::encodePng(grad);
    CHECK(g.size() < static_cast<size_t>(300 * 200 * 3) / 10);  // gradient compresses well
    std::string gr = gfx::encodePng(grey);
    CHECK(gr[25] == 0);  // colour type 0: written as greyscale
    CHECK(gfx::encodePng(gfx::Image()).empty());
    std::string error;
    CHECK(!gfx::savePng("/nonexistent-dir/x.png", grad, error) && !error.empty());
}

}  // namespace

// Tabs: padded names when they fit, compact (no padding) when they do not;
// the mouse finds the same tab either way.
void testTabs() {
    using namespace gfx::ui;
    const char* names[] = {"Bands", "Memories", "Log", "Heard", "Monitor"};
    for (int round = 0; round < 2; ++round) {
        const int width = round == 0 ? 42 : 32;  // padded needs 28 names + 5 * 3 - 1 = 42
        Tabs tabs;
        tabs.tabs.assign(names, names + 5);
        tabs.bounds = rect(0, 0, width, 1);
        Surface s(width, 1, kBlack);
        Painter p(s);
        tabs.draw(p, gfx::theme("amber"), false);
        if (round == 0) {
            CHECK(s.at(0, 0).ch == ' ' && s.at(1, 0).ch == 'B');
            CHECK(s.at(34, 0).ch == 'M' && s.at(40, 0).ch == 'r');  // " Monitor " at 33-41
        } else {
            CHECK(s.at(0, 0).ch == 'B');
            CHECK(s.at(25, 0).ch == 'M' && s.at(31, 0).ch == 'r');  // compact: all five fit
        }
        int selected = -1;
        tabs.onChange = [&selected](int i) { selected = i; };
        tabs.handle(click(round == 0 ? 38 : 28, 0));
        CHECK(tabs.selected == 4 && selected == 4);
    }
}

// The text of a surface row (ASCII; other code points as '?').
std::string rowText(const gfx::ui::Surface& s, int y) {
    std::string out;
    for (int x = 0; x < s.width(); ++x) out += static_cast<char>(s.at(x, y).ch < 128 ? s.at(x, y).ch : '?');
    return out;
}

// Waterfall row marks: a line and labels that belong to a row, scroll with
// it and drop off the bottom; labels drawn literally; the scale row.
void testWaterfallMarks() {
    using namespace gfx::ui;
    const gfx::Theme th = gfx::theme("amber");
    const Rgb kGreen = gfx::rgb(0, 200, 0);
    const int kW = 20, kH = 5;  // 10 pixel rows
    Waterfall wf;
    wf.bounds = rect(0, 0, kW, kH);
    wf.low = 0;
    wf.high = 1;
    wf.useThemeMap = false;
    wf.map = gfx::Colormap::Grey;
    const std::vector<float> dark(40, 0.0f);
    CHECK(!wf.markRow(kRed));  // no row yet: nothing to mark
    for (int i = 0; i < 3; ++i) wf.addRow(dark);
    CHECK(wf.markRow(kRed));
    Surface s(kW, kH, kBlack);
    {
        Painter p(s);
        wf.draw(p, th, false);
    }
    CHECK(s.at(3, 0).fg == kRed && s.at(3, 0).bg == kBlack);   // the newest row (top half of cell 0)
    wf.addRow(dark);
    {
        Painter p(s);
        wf.draw(p, th, false);
    }
    CHECK(s.at(3, 0).fg == kBlack && s.at(3, 0).bg == kRed);   // one row down: the bottom half
    wf.addRow(dark);
    wf.addRow(dark);
    {
        Painter p(s);
        wf.draw(p, th, false);
    }
    CHECK(s.at(3, 1).bg == kRed && s.at(3, 0).fg == kBlack);   // three rows down: cell 1's bottom half
    CHECK(wf.history().get(3, 3) == kBlack);                   // the row itself is not painted

    // labels: on their row, literal text, the theme's background
    CHECK(wf.labelRow(0.5, "K1ABC", kGreen));
    CHECK(wf.labelRow(0.0, "[bad]\x1b[31mX", kGreen, 2));     // two rows back: pixel row 2, cell 1
    {
        Painter p(s);
        wf.draw(p, th, false);
    }
    CHECK(rowText(s, 0).substr(10, 5) == "K1ABC" && s.at(10, 0).fg == kGreen && s.at(10, 0).bg == th.background);
    CHECK(rowText(s, 1).substr(0, 5) == "[bad]");              // a tag-like label is not parsed
    CHECK(s.at(5, 1).ch != 0x1b && s.at(5, 1).ch >= 0x20);    // nor an escape byte let into a cell
    wf.addRow(dark);
    wf.addRow(dark);
    {
        Painter p(s);
        wf.draw(p, th, false);
    }
    CHECK(rowText(s, 1).substr(10, 5) == "K1ABC" && rowText(s, 0).find("K1ABC") == std::string::npos);  // moved with its row
    CHECK(!wf.labelRow(0.5, "OLD", kGreen, 2 * kH));           // a row no longer in the picture
    CHECK(!wf.labelRow(std::nan(""), "NAN", kGreen));
    CHECK(!wf.labelRow(1.5, "OFF", kGreen));
    CHECK(wf.markCount() == 3);
    for (int i = 0; i < 2 * kH; ++i) wf.addRow(dark);
    {
        Painter p(s);
        wf.draw(p, th, false);
    }
    CHECK(wf.markCount() == 0);                                 // all dropped off the bottom
    bool any = false;
    for (int y = 0; y < kH; ++y) any = any || rowText(s, y).find("K1ABC") != std::string::npos || s.at(3, y).bg == kRed;
    CHECK(!any);
    // at most maxMarks kept, the oldest dropped
    wf.maxMarks = 3;
    for (int i = 0; i < 5; ++i) wf.labelRow(0.1 * i, "L", kGreen);
    CHECK(wf.markCount() == 3);
    wf.clear();
    CHECK(wf.markCount() == 0);

    // the scale: the top row, the picture under it
    Waterfall sc;
    sc.bounds = rect(0, 0, 30, 4);
    sc.low = 0;
    sc.high = 1;
    sc.showScale = true;
    sc.scaleMin = 0;
    sc.scaleMax = 3000;
    sc.scaleTicks = 3;
    sc.formatScale = [](double v) {
        char b[16];
        std::snprintf(b, sizeof b, "%.0f", v);
        return std::string(b);
    };
    sc.addRow(std::vector<float>(30, 1.0f));
    sc.markRow(kRed);
    Surface ss(30, 4, kBlack);
    {
        Painter p(ss);
        sc.draw(p, th, false);
    }
    const std::string top = rowText(ss, 0);
    CHECK(top.compare(0, 1, "0") == 0 && top.compare(26, 4, "3000") == 0 && top.find("1000") != std::string::npos &&
          top.find("2000") != std::string::npos);
    CHECK(ss.at(4, 1).fg == kRed);                               // the newest row under the scale
    CHECK(sc.history().height() == 6);                           // 3 cell rows of picture
}

// TextView: a colour per line that is never markup.
void testTextViewColors() {
    using namespace gfx::ui;
    const gfx::Theme th = gfx::theme("amber");
    const Rgb kGreen = gfx::rgb(0, 200, 0), kBlue = gfx::rgb(0, 0, 255);
    TextView tv("", Border::None);
    tv.bounds = rect(0, 0, 30, 4);
    tv.appendLine("[bad]CQ K1ABC", kGreen);       // markup is on: this line is still literal
    tv.appendLine("[good]plain[/] markup");
    tv.appendLine("[[x] \x1b[31m", kBlue);
    Surface s(30, 4, kBlack);
    {
        Painter p(s);
        tv.draw(p, th, false);
    }
    CHECK(rowText(s, 0).compare(0, 13, "[bad]CQ K1ABC") == 0 && s.at(0, 0).fg == kGreen && s.at(12, 0).fg == kGreen);
    CHECK(rowText(s, 1).compare(0, 12, "plain markup") == 0 && s.at(0, 1).fg == th.good && s.at(7, 1).fg == th.text);
    CHECK(rowText(s, 2).compare(0, 4, "[[x]") == 0 && s.at(0, 2).fg == kBlue);  // "[[" kept as two brackets
    CHECK(s.at(5, 2).ch != 0x1b);
    CHECK(tv.text().find("[bad]CQ K1ABC\n") == 0);
    // oldest lines dropped: the colours stay with their lines
    tv.setMaxLines(2);
    {
        Painter p(s);
        tv.draw(p, th, false);
    }
    CHECK(rowText(s, 0).compare(0, 5, "plain") == 0 && s.at(0, 0).fg == th.good);
    CHECK(rowText(s, 1).compare(0, 4, "[[x]") == 0 && s.at(0, 1).fg == kBlue);
    // bytes trimmed in the middle of a coloured line: the rest keeps its colour
    TextView tb("", Border::None);
    tb.bounds = rect(0, 0, 30, 2);
    tb.setMaxBytes(8);
    tb.append("ABCDEFGHIJKL", kGreen);
    Surface sb(30, 2, kBlack);
    {
        Painter p(sb);
        tb.draw(p, th, false);
    }
    CHECK(tb.text() == "EFGHIJKL" && rowText(sb, 0).compare(0, 8, "EFGHIJKL") == 0 && sb.at(0, 0).fg == kGreen && sb.at(7, 0).fg == kGreen);
    // markup off: coloured lines the same, plain lines in the base colour
    TextView tp("", Border::None);
    tp.setMarkup(false);
    tp.bounds = rect(0, 0, 30, 2);
    tp.appendLine("[good]a", kRed);
    tp.appendLine("[good]b");
    Surface sp(30, 2, kBlack);
    {
        Painter p(sp);
        tp.draw(p, th, false);
    }
    CHECK(rowText(sp, 0).compare(0, 7, "[good]a") == 0 && sp.at(0, 0).fg == kRed);
    CHECK(rowText(sp, 1).compare(0, 7, "[good]b") == 0 && sp.at(0, 1).fg == th.text);
    tp.clear();
    tp.appendLine("x");
    {
        Painter p(sp);
        tp.draw(p, th, false);
    }
    CHECK(sp.at(0, 0).fg == th.text);  // clear() forgets the colours
}

int main() {
    testPng();
    testColor();
    testCanvasShapes();
    testCanvasText();
    testCanvasImages();
    testUtf8();
    testPainter();
    testPixelModes();
    testDotsMode();
    testDotCanvas();
    testDisplay();
    testLayout();
    testInputParser();
    testWidgets();
    testTabs();
    testWaterfallMarks();
    testTextViewColors();
    std::printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
