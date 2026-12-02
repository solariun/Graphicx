// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   src/export.cpp
//
//  What this file does
//  -------------------
//  The exports of export.h:
//    * drawCell / screenshot: character cells -> pixel blocks.  drawGlyph()
//      knows the cell-graphics code points (block elements, quadrants,
//      braille, box drawing, shades, geometric shapes, arrows) and draws
//      text with the 5x7 font, stretched to the cell.
//    * renderImage(Plot) / renderImage(Waterfall): the charts again at
//      pixel resolution.
//    * ImageComposer: sections stacked into one Image, saved with png.h.
//
//      gfx::Image shot = gfx::ui::screenshot(app);      // 8 x 16 per cell
//      gfx::savePng("screen.png", shot, error);
//
//  How it fits in
//  --------------
//  Only public APIs are used: Canvas (canvas.h) for every pixel, the 5x7
//  font through Canvas::text (each letter is rendered once into a 6 x 8
//  image and kept as a bitmap, then stretched to the cell), App::surface()
//  for the last frame, the Plot / Waterfall fields of widgets.h.
//
//  Contributing
//  ------------
//  Box drawing: kBoxArms gives every code point U+2500..U+257F its four
//  arms (up, right, down, left) as '0' none, '1' light, '2' heavy, '3'
//  double; dashed lines, rounded corners and diagonals are special-cased
//  in drawBoxGlyph().  Keep glyphs proportional to the cell box so any
//  ScreenshotOptions cell size works (sizes are clamped: 2..256 pixels per
//  cell, 2^28 pixels per picture; data doubles are range-checked before any
//  int conversion), and keep tests/test_export.cpp's
//  exact-pixel checks passing (or update them with the documented
//  geometry in export.h).
// ============================================================================
#include "graphicx/export.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>

#include "graphicx/png.h"

namespace gfx {
namespace ui {

namespace {

const double kPi = 3.14159265358979323846;

// ------------------------------------------------------------ text glyphs --

// The 5x7 font as bitmaps: bits[ch - 0x20][row] has bit col set when the
// pixel (col, row) is lit.  Built once from Canvas::text (thread-safe
// static initialisation in C++11).
struct FontBits {
    unsigned char bits[95][7];
    FontBits() {
        for (int i = 0; i < 95; ++i) {
            Image img(6, 8, rgb(0, 0, 0));
            Canvas c(img);
            c.text(0, 0, std::string(1, static_cast<char>(0x20 + i)), rgb(255, 255, 255), Font::Font5x7, 1);
            for (int row = 0; row < 7; ++row) {
                unsigned char b = 0;
                for (int col = 0; col < 5; ++col)
                    if (img.get(col, row).r) b = static_cast<unsigned char>(b | (1 << col));
                bits[i][row] = b;
            }
        }
    }
};

const FontBits& fontBits() {
    static const FontBits bits;
    return bits;
}

// Latin-1 letters (U+00C0..U+00FF) without their accents.
const char kLatin1Base[] = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYPsaaaaaaaceeeeiiiidnooooo/ouuuuypy";

// A replacement ASCII character for some common non-ASCII text, or 0.
char asciiFor(std::uint32_t ch) {
    if (ch >= 0xC0 && ch <= 0xFF) return kLatin1Base[ch - 0xC0];
    switch (ch) {
        case 0xA0: return ' ';
        case 0xB1: return '+';
        case 0xB5: return 'u';
        case 0xD7: return 'x';
        case 0x2010: case 0x2011: case 0x2012: case 0x2013: case 0x2014: case 0x2212: return '-';
        case 0x2018: case 0x2019: case 0x201A: return '\'';
        case 0x201C: case 0x201D: case 0x201E: return '"';
        case 0x2039: return '<';
        case 0x203A: return '>';
        default: return 0;
    }
}

void drawLetter(Canvas& c, const Rect& b, char ch, Rgb fg, bool bold) {
    const unsigned char* g = fontBits().bits[static_cast<unsigned char>(ch) - 0x20];
    const int sx = std::max(1, b.width / 6), sy = std::max(1, b.height / 8);
    const int ox = b.x + (b.width - 5 * sx) / 2, oy = b.y + (b.height - 7 * sy) / 2;
    for (int row = 0; row < 7; ++row)
        for (int col = 0; col < 5; ++col)
            if (g[row] & (1 << col)) {
                c.fillRect(rect(ox + col * sx, oy + row * sy, sx, sy), fg);
                if (bold) c.fillRect(rect(ox + col * sx + 1, oy + row * sy, sx, sy), fg);
            }
}

// ------------------------------------------------------------- box drawing --

// Arms (up, right, down, left) of U+2500..U+257F: 0 none, 1 light, 2 heavy,
// 3 double.  Rounded corners and diagonals are drawn separately.
const char kBoxArms[] =
    "0101" "0202" "1010" "2020" "0101" "0202" "1010" "2020"   // 2500 ─ ━ │ ┃ ┄ ┅ ┆ ┇
    "0101" "0202" "1010" "2020" "0110" "0210" "0120" "0220"   // 2508 ┈ ┉ ┊ ┋ ┌ ┍ ┎ ┏
    "0011" "0012" "0021" "0022" "1100" "1200" "2100" "2200"   // 2510 ┐ ┑ ┒ ┓ └ ┕ ┖ ┗
    "1001" "1002" "2001" "2002" "1110" "1210" "2110" "1120"   // 2518 ┘ ┙ ┚ ┛ ├ ┝ ┞ ┟
    "2120" "2210" "1220" "2220" "1011" "1012" "2011" "1021"   // 2520 ┠ ┡ ┢ ┣ ┤ ┥ ┦ ┧
    "2021" "2012" "1022" "2022" "0111" "0112" "0211" "0212"   // 2528 ┨ ┩ ┪ ┫ ┬ ┭ ┮ ┯
    "0121" "0122" "0221" "0222" "1101" "1102" "1201" "1202"   // 2530 ┰ ┱ ┲ ┳ ┴ ┵ ┶ ┷
    "2101" "2102" "2201" "2202" "1111" "1112" "1211" "1212"   // 2538 ┸ ┹ ┺ ┻ ┼ ┽ ┾ ┿
    "2111" "1121" "2121" "2112" "2211" "1122" "1221" "2212"   // 2540 ╀ ╁ ╂ ╃ ╄ ╅ ╆ ╇
    "1222" "2122" "2221" "2222" "0101" "0202" "1010" "2020"   // 2548 ╈ ╉ ╊ ╋ ╌ ╍ ╎ ╏
    "0303" "3030" "0310" "0130" "0330" "0013" "0031" "0033"   // 2550 ═ ║ ╒ ╓ ╔ ╕ ╖ ╗
    "1300" "3100" "3300" "1003" "3001" "3003" "1310" "3130"   // 2558 ╘ ╙ ╚ ╛ ╜ ╝ ╞ ╟
    "3330" "1013" "3031" "3033" "0313" "0131" "0333" "1303"   // 2560 ╠ ╡ ╢ ╣ ╤ ╥ ╦ ╧
    "3101" "3303" "1313" "3131" "3333" "0110" "0011" "1001"   // 2568 ╨ ╩ ╪ ╫ ╬ ╭ ╮ ╯
    "1100" "0000" "0000" "0000" "0001" "1000" "0100" "0010"   // 2570 ╰ ╱ ╲ ╳ ╴ ╵ ╶ ╷
    "0002" "2000" "0200" "0020" "0201" "1020" "0102" "2010";  // 2578 ╸ ╹ ╺ ╻ ╼ ╽ ╾ ╿

// Number of dashes of the dashed box lines (0 = solid).
int dashCount(std::uint32_t ch) {
    if (ch >= 0x2504 && ch <= 0x2507) return 3;
    if (ch >= 0x2508 && ch <= 0x250B) return 4;
    if (ch >= 0x254C && ch <= 0x254F) return 2;
    return 0;
}

struct LineMetrics {
    int light, heavy, gap;  // thicknesses and the double lines' offset
    int cx, cy;             // centre pixel
};

LineMetrics metrics(const Rect& b) {
    LineMetrics m;
    m.light = std::max(1, b.width / 8);
    m.heavy = std::max(2, b.width / 4);
    m.gap = std::max(1, b.width / 6);
    m.cx = b.x + b.width / 2;
    m.cy = b.y + b.height / 2;
    return m;
}

int thicknessOf(int type, const LineMetrics& m) { return type == 2 ? m.heavy : m.light; }

// A horizontal band of thickness t centred on row y, from x0 to x1
// (inclusive, any order); vbar the same vertically.
void hbar(Canvas& c, int x0, int x1, int y, int t, Rgb color) {
    if (x0 > x1) std::swap(x0, x1);
    c.fillRect(rect(x0, y - t / 2, x1 - x0 + 1, t), color);
}

void vbar(Canvas& c, int x, int y0, int y1, int t, Rgb color) {
    if (y0 > y1) std::swap(y0, y1);
    c.fillRect(rect(x - t / 2, y0, t, y1 - y0 + 1), color);
}

// One arm of a box glyph.  dir: 0 up, 1 right, 2 down, 3 left.
void drawArm(Canvas& c, const Rect& b, const LineMetrics& m, const int arms[4], int dir, Rgb fg) {
    const int type = arms[dir];
    if (!type) return;
    const bool horizontal = dir == 1 || dir == 3;
    const int sign = (dir == 1 || dir == 2) ? 1 : -1;     // towards the arm's edge
    const int pa = horizontal ? arms[0] : arms[3];         // perpendicular on the - side (up / left)
    const int pb = horizontal ? arms[2] : arms[1];         // perpendicular on the + side (down / right)
    const int opposite = arms[(dir + 2) % 4];
    const int centre = horizontal ? m.cx : m.cy;
    const int edge = horizontal ? (sign > 0 ? b.right() - 1 : b.x) : (sign > 0 ? b.bottom() - 1 : b.y);
    if (type != 3) {
        const int t = thicknessOf(type, m);
        int start;  // distance from the centre towards the edge where the arm starts
        if (pa == 3 || pb == 3) {
            start = (pa == 3 && pb == 3 && !opposite) ? m.gap : -m.gap;
        } else {
            int widest = t;
            if (pa) widest = std::max(widest, thicknessOf(pa, m));
            if (pb) widest = std::max(widest, thicknessOf(pb, m));
            start = -(widest / 2);
        }
        if (horizontal) hbar(c, centre + sign * start, edge, m.cy, t, fg);
        else vbar(c, m.cx, centre + sign * start, edge, t, fg);
        return;
    }
    for (int side = -1; side <= 1; side += 2) {
        const int facing = side < 0 ? pa : pb, other = side < 0 ? pb : pa;
        int start;
        if (facing == 3) start = m.gap;
        else if (facing) start = -(m.light / 2);
        else start = (other == 1 || other == 2) ? -(m.light / 2) : -m.gap;
        const int pos = (horizontal ? m.cy : m.cx) + side * m.gap;
        if (horizontal) hbar(c, centre + sign * start, edge, pos, m.light, fg);
        else vbar(c, pos, centre + sign * start, edge, m.light, fg);
    }
}

void drawBoxGlyph(Canvas& c, const Rect& b, std::uint32_t ch, Rgb fg) {
    const LineMetrics m = metrics(b);
    if (ch >= 0x2571 && ch <= 0x2573) {  // diagonals
        if (ch != 0x2572) c.line(b.x, b.bottom() - 1, b.right() - 1, b.y, fg);
        if (ch != 0x2571) c.line(b.x, b.y, b.right() - 1, b.bottom() - 1, fg);
        return;
    }
    if (ch >= 0x256D && ch <= 0x2570) {  // rounded corners ╭ ╮ ╯ ╰
        const int dx = (ch == 0x256D || ch == 0x2570) ? 1 : -1;  // horizontal arm towards
        const int dy = (ch == 0x256D || ch == 0x256E) ? 1 : -1;  // vertical arm towards
        const int r = std::max(1, std::min(b.width, b.height) / 2);
        const int ax = m.cx + dx * r, ay = m.cy + dy * r;  // centre of the curve
        vbar(c, m.cx, ay, dy > 0 ? b.bottom() - 1 : b.y, m.light, fg);
        hbar(c, ax, dx > 0 ? b.right() - 1 : b.x, m.cy, m.light, fg);
        const int steps = r * 4 + 2;
        for (int i = 0; i <= steps; ++i) {
            const double a = kPi / 2 * i / steps;
            const int px = static_cast<int>(std::floor(ax - dx * r * std::cos(a) + 0.5));
            const int py = static_cast<int>(std::floor(ay - dy * r * std::sin(a) + 0.5));
            c.fillRect(rect(px - m.light / 2, py - m.light / 2, m.light, m.light), fg);
        }
        return;
    }
    const char* s = kBoxArms + (ch - 0x2500) * 4;
    int arms[4];
    for (int i = 0; i < 4; ++i) arms[i] = s[i] - '0';
    const int dashes = dashCount(ch);
    if (dashes) {
        const bool horizontal = arms[1] != 0;
        const int t = thicknessOf(horizontal ? arms[1] : arms[0], m);
        const int len = horizontal ? b.width : b.height;
        for (int i = 0; i < dashes; ++i) {
            const int a0 = len * i / dashes, a1 = len * (i + 1) / dashes;
            const int on = std::max(1, (a1 - a0) * 3 / 5);
            if (horizontal) hbar(c, b.x + a0, b.x + a0 + on - 1, m.cy, t, fg);
            else vbar(c, m.cx, b.y + a0, b.y + a0 + on - 1, t, fg);
        }
        return;
    }
    for (int dir = 0; dir < 4; ++dir) drawArm(c, b, m, arms, dir, fg);
}

// ---------------------------------------------------------- block elements --

void drawBlockGlyph(Canvas& c, const Rect& b, std::uint32_t ch, Rgb fg, Rgb bg) {
    const int hw = b.width / 2, hh = b.height / 2;
    if (ch == 0x2580) {
        c.fillRect(rect(b.x, b.y, b.width, hh), fg);
    } else if (ch >= 0x2581 && ch <= 0x2588) {  // lower eighths, full block
        const int h = (b.height * static_cast<int>(ch - 0x2580) + 4) / 8;
        c.fillRect(rect(b.x, b.bottom() - h, b.width, h), fg);
    } else if (ch >= 0x2589 && ch <= 0x258F) {  // left eighths
        const int w = (b.width * static_cast<int>(0x2590 - ch) + 4) / 8;
        c.fillRect(rect(b.x, b.y, w, b.height), fg);
    } else if (ch == 0x2590) {
        c.fillRect(rect(b.x + hw, b.y, b.width - hw, b.height), fg);
    } else if (ch >= 0x2591 && ch <= 0x2593) {  // shades
        c.fillRect(b, lerp(bg, fg, 0.25 * static_cast<int>(ch - 0x2590)));
    } else if (ch == 0x2594) {
        c.fillRect(rect(b.x, b.y, b.width, std::max(1, (b.height + 4) / 8)), fg);
    } else if (ch == 0x2595) {
        const int w = std::max(1, (b.width + 4) / 8);
        c.fillRect(rect(b.right() - w, b.y, w, b.height), fg);
    } else {  // quadrants U+2596..U+259F: bits top-left 1, top-right 2, bottom-left 4, bottom-right 8
        static const int kPattern[10] = {4, 8, 1, 13, 9, 7, 11, 2, 6, 14};
        const int q = kPattern[ch - 0x2596];
        if (q & 1) c.fillRect(rect(b.x, b.y, hw, hh), fg);
        if (q & 2) c.fillRect(rect(b.x + hw, b.y, b.width - hw, hh), fg);
        if (q & 4) c.fillRect(rect(b.x, b.y + hh, hw, b.height - hh), fg);
        if (q & 8) c.fillRect(rect(b.x + hw, b.y + hh, b.width - hw, b.height - hh), fg);
    }
}

void drawBraille(Canvas& c, const Rect& b, std::uint32_t bits, Rgb fg) {
    static const std::uint32_t kBit[4][2] = {{0x01, 0x08}, {0x02, 0x10}, {0x04, 0x20}, {0x40, 0x80}};
    for (int row = 0; row < 4; ++row)
        for (int col = 0; col < 2; ++col) {
            if (!(bits & kBit[row][col])) continue;
            const int x0 = b.x + b.width * col / 2, x1 = b.x + b.width * (col + 1) / 2;
            const int y0 = b.y + b.height * row / 4, y1 = b.y + b.height * (row + 1) / 4;
            const int bw = x1 - x0, bh = y1 - y0;
            const int dw = std::max(1, bw - bw / 3), dh = std::max(1, bh - bh / 3);
            c.fillRect(rect(x0 + (bw - dw) / 2, y0 + (bh - dh) / 2, dw, dh), fg);
        }
}

// ------------------------------------------------------------------ shapes --

void triangle(Canvas& c, int cx, int cy, int s, int dir, bool filled, Rgb fg) {
    // dir: 0 up, 1 right, 2 down, 3 left (where the tip points)
    Point a, p, q;
    switch (dir) {
        case 0: a = point(cx, cy - s); p = point(cx - s, cy + s); q = point(cx + s, cy + s); break;
        case 1: a = point(cx + s, cy); p = point(cx - s, cy - s); q = point(cx - s, cy + s); break;
        case 2: a = point(cx, cy + s); p = point(cx - s, cy - s); q = point(cx + s, cy - s); break;
        default: a = point(cx - s, cy); p = point(cx + s, cy - s); q = point(cx + s, cy + s); break;
    }
    if (filled) c.fillTriangle(a, p, q, fg);
    else c.triangle(a, p, q, fg);
}

void arrow(Canvas& c, const Rect& b, int dir, Rgb fg) {
    const int cx = b.x + b.width / 2, cy = b.y + b.height / 2;
    const int s = std::max(2, std::min(b.width, b.height) / 2 - 1);
    const int h = std::max(1, s / 2 + 1);
    switch (dir) {
        case 0: c.line(cx, cy - s, cx, cy + s, fg); c.line(cx, cy - s, cx - h, cy - s + h, fg); c.line(cx, cy - s, cx + h, cy - s + h, fg); break;
        case 1: c.line(cx - s, cy, cx + s, cy, fg); c.line(cx + s, cy, cx + s - h, cy - h, fg); c.line(cx + s, cy, cx + s - h, cy + h, fg); break;
        case 2: c.line(cx, cy - s, cx, cy + s, fg); c.line(cx, cy + s, cx - h, cy + s - h, fg); c.line(cx, cy + s, cx + h, cy + s - h, fg); break;
        case 3: c.line(cx - s, cy, cx + s, cy, fg); c.line(cx - s, cy, cx - s + h, cy - h, fg); c.line(cx - s, cy, cx - s + h, cy + h, fg); break;
        default: {  // 4..7: the diagonals, the head at (sx, sy) = up-right, down-right, down-left, up-left
            const int d = s * 7 / 10 + 1;
            const int sx = (dir == 4 || dir == 5) ? 1 : -1, sy = (dir == 4 || dir == 7) ? -1 : 1;
            const int hx = cx + sx * d, hy = cy + sy * d;
            c.line(cx - sx * d, cy - sy * d, hx, hy, fg);
            c.line(hx, hy, hx - sx * h, hy, fg);
            c.line(hx, hy, hx, hy - sy * h, fg);
            break;
        }
    }
}

// Geometric shapes and symbols; false when `ch` is not one of them.
bool drawShape(Canvas& c, const Rect& b, std::uint32_t ch, Rgb fg) {
    const int cx = b.x + b.width / 2, cy = b.y + b.height / 2;
    const int m = std::min(b.width, b.height);
    const int big = std::max(1, m / 2 - 1), small = std::max(1, m / 3);
    switch (ch) {
        case 0x25A0: case 0x25A1: case 0x25AA: case 0x25AB: {  // ■ □ ▪ ▫
            const int s = (ch == 0x25A0 || ch == 0x25A1) ? std::max(2, m * 3 / 4) : std::max(2, m / 2);
            const Rect r = rect(cx - s / 2, cy - s / 2, s, s);
            if (ch == 0x25A0 || ch == 0x25AA) c.fillRect(r, fg);
            else c.rect(r, fg);
            return true;
        }
        case 0x25AE: case 0x25AF: {  // ▮ ▯ (meter segments)
            const int mx = std::max(1, b.width / 8), my = std::max(1, b.height / 8);
            const Rect r = rect(b.x + mx, b.y + my, b.width - 2 * mx, b.height - 2 * my);
            if (ch == 0x25AE) c.fillRect(r, fg);
            else c.rect(r, fg);
            return true;
        }
        case 0x25CF: c.fillCircle(cx, cy, big, fg); return true;                     // ●
        case 0x25CB: c.circle(cx, cy, big, fg); return true;                         // ○
        case 0x25C9: c.circle(cx, cy, big, fg); c.fillCircle(cx, cy, std::max(1, big / 2), fg); return true;  // ◉
        case 0x25CE: c.circle(cx, cy, big, fg); c.circle(cx, cy, std::max(1, big / 2), fg); return true;      // ◎
        case 0x2022: case 0x2219: c.fillCircle(cx, cy, std::max(1, m / 4), fg); return true;  // • ∙
        case 0x00B7: c.fillRect(rect(cx - 1, cy - 1, 2, 2), fg); return true;                  // ·
        case 0x2026: {                                                                     // …
            for (int i = 0; i < 3; ++i) c.fillRect(rect(b.x + b.width * (2 * i + 1) / 6, b.bottom() - b.height / 4, 1, 1), fg);
            return true;
        }
        case 0x00B0: c.circle(cx, b.y + b.height / 4, std::max(1, m / 5), fg); return true;  // °
        case 0x25B2: case 0x25B6: case 0x25BC: case 0x25C0: case 0x25BA: case 0x25C4:      // ▲ ▶ ▼ ◀ ► ◄
        case 0x25B3: case 0x25B7: case 0x25BD: case 0x25C1: {                              // △ ▷ ▽ ◁
            int dir = 0;
            if (ch == 0x25B6 || ch == 0x25BA || ch == 0x25B7) dir = 1;
            else if (ch == 0x25BC || ch == 0x25BD) dir = 2;
            else if (ch == 0x25C0 || ch == 0x25C4 || ch == 0x25C1) dir = 3;
            const bool filled = !(ch == 0x25B3 || ch == 0x25B7 || ch == 0x25BD || ch == 0x25C1);
            triangle(c, cx, cy, big, dir, filled, fg);
            return true;
        }
        case 0x25B4: triangle(c, cx, cy, small, 0, true, fg); return true;  // ▴
        case 0x25B8: triangle(c, cx, cy, small, 1, true, fg); return true;  // ▸
        case 0x25BE: triangle(c, cx, cy, small, 2, true, fg); return true;  // ▾
        case 0x25C2: triangle(c, cx, cy, small, 3, true, fg); return true;  // ◂
        case 0x25C6: case 0x25C7: {                                         // ◆ ◇
            std::vector<Point> d;
            d.push_back(point(cx, cy - big));
            d.push_back(point(cx + big, cy));
            d.push_back(point(cx, cy + big));
            d.push_back(point(cx - big, cy));
            if (ch == 0x25C6) c.fillPolygon(d, fg);
            else c.polygon(d, fg);
            return true;
        }
        case 0x2190: arrow(c, b, 3, fg); return true;  // ←
        case 0x2191: arrow(c, b, 0, fg); return true;  // ↑
        case 0x2192: arrow(c, b, 1, fg); return true;  // →
        case 0x2193: arrow(c, b, 2, fg); return true;  // ↓
        case 0x2197: arrow(c, b, 4, fg); return true;  // ↗
        case 0x2198: arrow(c, b, 5, fg); return true;  // ↘
        case 0x2199: arrow(c, b, 6, fg); return true;  // ↙
        case 0x2196: arrow(c, b, 7, fg); return true;  // ↖
        case 0x2194: arrow(c, b, 1, fg); arrow(c, b, 3, fg); return true;  // ↔
        case 0x2195: arrow(c, b, 0, fg); arrow(c, b, 2, fg); return true;  // ↕
        case 0x2713: case 0x2714: case 0x221A: {  // ✓ ✔ √
            const int x0 = b.x + 1, y0 = cy, x1 = b.x + b.width * 2 / 5, y1 = cy + big, x2 = b.right() - 2, y2 = cy - big;
            c.line(x0, y0, x1, y1, fg);
            c.line(x1, y1, x2, y2, fg);
            if (ch == 0x2714) {
                c.line(x0 + 1, y0, x1 + 1, y1, fg);
                c.line(x1 + 1, y1, x2 + 1, y2, fg);
            }
            return true;
        }
        case 0x2717: case 0x2718: case 0x2715: case 0x2716: {  // ✗ ✘ ✕ ✖
            c.line(cx - big, cy - big, cx + big, cy + big, fg);
            c.line(cx - big, cy + big, cx + big, cy - big, fg);
            if (ch == 0x2718 || ch == 0x2716) {
                c.line(cx - big + 1, cy - big, cx + big + 1, cy + big, fg);
                c.line(cx - big + 1, cy + big, cx + big + 1, cy - big, fg);
            }
            return true;
        }
        default: return false;
    }
}

// Everything a cell can show, in the foreground colour (the background is
// already painted).
void drawGlyph(Canvas& c, const Rect& b, std::uint32_t ch, Rgb fg, Rgb bg, bool bold) {
    if (ch == 0 || ch == ' ' || ch == 0x2800 || ch == 0xA0) return;
    if (ch > 0x20 && ch < 0x7F) {
        drawLetter(c, b, static_cast<char>(ch), fg, bold);
        return;
    }
    if (ch >= 0x2580 && ch <= 0x259F) {
        drawBlockGlyph(c, b, ch, fg, bg);
        return;
    }
    if (ch > 0x2800 && ch <= 0x28FF) {
        drawBraille(c, b, ch - 0x2800, fg);
        return;
    }
    if (ch >= 0x2500 && ch <= 0x257F) {
        drawBoxGlyph(c, b, ch, fg);
        return;
    }
    if (drawShape(c, b, ch, fg)) return;
    const char a = asciiFor(ch);
    if (a == ' ') return;
    if (a) {
        drawLetter(c, b, a, fg, bold);
        return;
    }
    // Unknown: a small hollow box, as fonts show missing glyphs.
    const int mx = std::max(1, b.width / 5), my = std::max(1, b.height / 5);
    c.rect(rect(b.x + mx, b.y + my, b.width - 2 * mx, b.height - 2 * my), fg);
}

std::string formatNumber(double v) {
    char buf[48];
    std::snprintf(buf, sizeof(buf), "%.4g", v);
    return buf;
}

// A pixel column from a double that may be NaN or huge (data): limited to
// +-2^30, NaN gives `nanValue` (converting NaN to int is undefined).
int toPixel(double v, int nanValue) {
    if (v != v) return nanValue;
    if (v > 1073741824.0) return 1073741824;
    if (v < -1073741824.0) return -1073741824;
    return static_cast<int>(v);
}

}  // namespace

// -------------------------------------------------------------- screenshot --

ScreenshotOptions::ScreenshotOptions() : cellWidth(8), cellHeight(16), boldThicker(true) {}

void drawCell(Image& out, const Rect& box, const Cell& cell, const ScreenshotOptions& options) {
    const Rect clip = intersect(box, rect(0, 0, out.width(), out.height()));
    if (clip.empty()) return;
    Rgb fg = cell.fg, bg = cell.bg;
    if (cell.attrs & Reverse) std::swap(fg, bg);
    if (cell.attrs & Dim) fg = lerp(bg, fg, 0.55);
    Canvas c(out);
    c.setClip(clip);
    c.fillRect(box, bg);
    drawGlyph(c, box, cell.ch, fg, bg, options.boldThicker && (cell.attrs & Bold) != 0);
    const int t = std::max(1, box.height / 16);
    if (cell.attrs & Underline) c.fillRect(rect(box.x, box.bottom() - 1 - t, box.width, t), fg);
    if (cell.attrs & Strike) c.fillRect(rect(box.x, box.y + box.height / 2, box.width, t), fg);
}

Image screenshot(const Surface& surface, const Rect& cells, const ScreenshotOptions& options) {
    const Rect r = intersect(cells, rect(0, 0, surface.width(), surface.height()));
    if (r.empty()) return Image();
    ScreenshotOptions o = options;
    o.cellWidth = std::max(2, std::min(o.cellWidth, 256));
    o.cellHeight = std::max(2, std::min(o.cellHeight, 256));
    const long long w = static_cast<long long>(r.width) * o.cellWidth, h = static_cast<long long>(r.height) * o.cellHeight;
    if (w * h > (1LL << 28) || w > 2147483647LL || h > 2147483647LL) return Image();  // too large a picture
    Image img(static_cast<int>(w), static_cast<int>(h), rgb(0, 0, 0));
    for (int y = 0; y < r.height; ++y)
        for (int x = 0; x < r.width; ++x)
            drawCell(img, rect(x * o.cellWidth, y * o.cellHeight, o.cellWidth, o.cellHeight), surface.at(r.x + x, r.y + y), o);
    return img;
}

Image screenshot(const Surface& surface, const ScreenshotOptions& options) {
    return screenshot(surface, rect(0, 0, surface.width(), surface.height()), options);
}

Image screenshot(App& app, const ScreenshotOptions& options) { return screenshot(app.surface(), options); }

Image screenshot(App& app, const Rect& cells, const ScreenshotOptions& options) {
    return screenshot(app.surface(), cells, options);
}

Image screenshotWidget(App& app, const Widget& widget, const ScreenshotOptions& options) {
    if (!widget.visible || widget.bounds.empty()) return Image();
    return screenshot(app.surface(), widget.bounds, options);
}

bool saveScreenshot(App& app, const std::string& path, std::string& error, const ScreenshotOptions& options) {
    Image img = screenshot(app, options);
    if (img.empty()) {
        error = "nothing drawn yet: no screenshot";
        return false;
    }
    return savePng(path, img, error);
}

// ---------------------------------------------------- high-resolution charts --

ChartImageOptions::ChartImageOptions()
    : background(true),
      grid(true),
      axes(true),
      markers(true),
      bands(true),
      lineWidth(1),
      fillAlpha(0.35),
      font(Font::Font5x7),
      fontScale(1) {}

ChartImageOptions ChartImageOptions::from(const Plot& plot) {
    ChartImageOptions o;
    o.grid = plot.showGrid;
    o.axes = plot.showAxes;
    return o;
}

void plotRange(const Plot& plot, double& lo, double& hi) {
    lo = plot.yMin;
    hi = plot.yMax;
    if (lo == hi) {
        bool any = false;
        for (size_t s = 0; s < plot.series.size(); ++s)
            for (size_t i = 0; i < plot.series[s].y.size(); ++i) {
                double v = plot.series[s].y[i];
                if (std::isnan(v)) continue;
                if (!any) lo = hi = v;
                lo = std::min(lo, v);
                hi = std::max(hi, v);
                any = true;
            }
        if (plot.symmetric) {
            const double m = std::max(std::fabs(lo), std::fabs(hi)) * 1.15;
            lo = -m;
            hi = m;
        }
        if (plot.minSpan > 0 && hi - lo < plot.minSpan) {
            const double c = plot.symmetric ? 0 : (lo + hi) / 2;
            lo = c - plot.minSpan / 2;
            hi = c + plot.minSpan / 2;
        }
    }
    if (lo > hi) std::swap(lo, hi);
    if (hi == lo) hi = lo + 1;
}

void renderImage(const Plot& plot, Image& out, const Rect& area, const Theme& theme) {
    renderImage(plot, out, area, theme, ChartImageOptions::from(plot));
}

void renderImage(const Plot& plot, Image& out, const Rect& area, const Theme& t, const ChartImageOptions& o) {
    const Rect visible = intersect(area, rect(0, 0, out.width(), out.height()));
    if (visible.empty()) return;
    Canvas c(out);
    c.setClip(visible);
    if (o.background) c.fillRect(area, t.background);
    double lo, hi;
    plotRange(plot, lo, hi);
    const int yTicks = std::max(1, plot.yTicks), xTicks = std::max(1, plot.xTicks);
    const int th = textHeight(o.font, o.fontScale);

    // The data area: inside the labels when there are axes.
    Rect a = area;
    std::vector<std::string> yLabels;
    if (o.axes) {
        int lw = 0;
        for (int i = 0; i <= yTicks; ++i) {
            double v = hi - (hi - lo) * i / yTicks;
            yLabels.push_back(plot.formatY ? plot.formatY(v) : formatNumber(v));
            lw = std::max(lw, textWidth(yLabels.back(), o.font, o.fontScale));
        }
        const int left = lw + 6, top = th / 2 + 1, bottom = th + 5;
        a = rect(area.x + left, area.y + top, area.width - left - 4, area.height - top - bottom);
    }
    if (a.width < 2 || a.height < 2) return;
    const double xSpan = plot.xMax != plot.xMin ? plot.xMax - plot.xMin : 1;
    // Column of an x value (floor, like Plot::columnOf).
    struct Columns {
        const Plot& p;
        const Rect& a;
        double span;
        int operator()(double x) const { return Rect::addClamped(a.x, toPixel(std::floor((x - p.xMin) / span * a.width), -1)); }
    } columnOf = {plot, a, xSpan};

    if (o.bands) {
        Canvas inner(out);
        inner.setClip(intersect(a, visible));
        for (size_t i = 0; i < plot.bands.size(); ++i) {
            const Plot::BandArea& band = plot.bands[i];
            int x0 = columnOf(std::min(band.x0, band.x1)), x1 = columnOf(std::max(band.x0, band.x1));
            x0 = std::max(x0, a.x - 1);  // only the part over the data area matters
            x1 = std::min(x1, a.right());
            if (x1 >= x0) inner.fillRect(rect(x0, a.y, x1 - x0 + 1, a.height), band.color);
        }
    }
    const Rgb gridColor = lerp(t.background, t.dim, 0.35);
    if (o.grid) {
        for (int i = 1; i < yTicks; ++i) {
            int y = a.y + (a.height - 1) * i / yTicks;
            c.dashedLine(a.x, y, a.right() - 1, y, gridColor, 2, 3);
        }
        for (int i = 1; i < xTicks; ++i) {
            int x = a.x + (a.width - 1) * i / xTicks;
            c.dashedLine(x, a.y, x, a.bottom() - 1, gridColor, 2, 3);
        }
    }

    // Series: one value per pixel column, then lines between the columns.
    Canvas data(out);
    data.setClip(intersect(a, visible));
    const int W = a.width, H = a.height;
    std::vector<double> col(static_cast<size_t>(W));
    std::vector<int> py(static_cast<size_t>(W));
    for (size_t s = 0; s < plot.series.size(); ++s) {
        const Plot::Series& se = plot.series[s];
        const size_t n = se.y.size();
        if (!n) continue;
        const Rgb color = se.useColor ? se.color : t.accent;
        for (int x = 0; x < W; ++x) {
            double v;
            if (n >= static_cast<size_t>(W)) {
                size_t i0 = static_cast<size_t>(static_cast<double>(x) * n / W);
                size_t i1 = std::min(n, std::max(i0 + 1, static_cast<size_t>(static_cast<double>(x + 1) * n / W)));
                i0 = std::min(i0, n - 1);
                v = se.y[i0];
                if (plot.maxDecimation)
                    for (size_t i = i0; i < i1; ++i)
                        if (!std::isnan(se.y[i]) && (std::isnan(v) || se.y[i] > v)) v = se.y[i];
            } else {
                const double u = (x + 0.5) * n / W - 0.5;  // position in value indexes
                if (u <= 0) v = se.y[0];
                else if (u >= n - 1) v = se.y[n - 1];
                else {
                    const size_t i = static_cast<size_t>(u);
                    const double f = u - i;
                    v = se.y[i] + (se.y[i + 1] - se.y[i]) * f;  // NaN stays NaN
                }
            }
            col[static_cast<size_t>(x)] = v;
            if (std::isnan(v)) continue;
            const double f = std::max(0.0, std::min(1.0, (v - lo) / (hi - lo)));
            py[static_cast<size_t>(x)] = a.y + (H - 1) - static_cast<int>(std::floor(f * (H - 1) + 0.5));
        }
        if (se.fill)
            for (int x = 0; x < W; ++x) {
                if (std::isnan(col[static_cast<size_t>(x)])) continue;
                for (int y = py[static_cast<size_t>(x)] + 1; y < a.bottom(); ++y) data.pixel(a.x + x, y, color, o.fillAlpha);
            }
        for (int x = 0; x < W; ++x) {
            if (std::isnan(col[static_cast<size_t>(x)])) continue;
            const int y = py[static_cast<size_t>(x)];
            const bool joined = x > 0 && !std::isnan(col[static_cast<size_t>(x - 1)]);
            const int y0 = joined ? py[static_cast<size_t>(x - 1)] : y, x0 = joined ? x - 1 : x;
            if (o.lineWidth > 1) data.thickLine(a.x + x0, y0, a.x + x, y, o.lineWidth, color);
            else data.line(a.x + x0, y0, a.x + x, y, color);
        }
    }

    if (o.markers) {
        for (size_t i = 0; i < plot.markers.size(); ++i) {
            const Plot::Marker& mk = plot.markers[i];
            int x = columnOf(mk.x);
            if (x < a.x || x >= a.right()) continue;
            data.vline(x, a.y, a.bottom() - 1, mk.color);
            if (!mk.label.empty()) {
                const int tw = textWidth(mk.label, o.font, o.fontScale);
                int bx = std::max(a.x, std::min(x - tw / 2 - 2, a.right() - tw - 4));
                data.fillRect(rect(bx, a.y, tw + 4, th + 4), mk.color);
                data.text(bx + 2, a.y + 2, mk.label, t.accentText, o.font, o.fontScale);
            }
        }
    }

    if (o.axes) {
        const Rgb axis = lerp(t.background, t.dim, 0.6);
        c.vline(a.x - 1, a.y, a.bottom(), axis);
        c.hline(a.x - 1, a.right() - 1, a.bottom(), axis);
        for (int i = 0; i <= yTicks; ++i) {
            int y = a.y + (a.height - 1) * i / yTicks;
            c.text(rect(area.x, y - th / 2, a.x - 4 - area.x, th), yLabels[static_cast<size_t>(i)], t.dim, Align::Right,
                   o.font, o.fontScale);
        }
        int used = area.x - 1;
        for (int i = 0; i <= xTicks; ++i) {
            double v = plot.xMin + (plot.xMax - plot.xMin) * i / xTicks;
            std::string label = plot.formatX ? plot.formatX(v) : formatNumber(v);
            int tw = textWidth(label, o.font, o.fontScale);
            int x = a.x + (a.width - 1) * i / xTicks - tw / 2;
            x = std::max(a.x, std::min(x, area.right() - tw));
            if (x <= used) continue;
            c.text(x, a.bottom() + 3, label, t.dim, o.font, o.fontScale);
            used = x + tw + 4;
        }
    }
}

int waterfallRows(const Waterfall& wf) {
    if (!wf.rows().empty()) return static_cast<int>(wf.rows().size());
    return wf.history().empty() ? 0 : wf.history().height();
}

void renderImage(const Waterfall& wf, Image& out, const Rect& area, const Theme& t) {
    const Rect visible = intersect(area, rect(0, 0, out.width(), out.height()));
    if (visible.empty()) return;
    Canvas c(out);
    c.setClip(visible);
    const std::deque<std::vector<float> >& rows = wf.rows();
    if (!rows.empty()) {
        const std::vector<Rgb> table = colormapTable(wf.useThemeMap ? t.colormap : wf.map, 256);
        double span = wf.high - wf.low;
        if (span == 0) span = 1;
        const size_t nr = rows.size();
        for (int y = visible.y; y < visible.bottom(); ++y) {
            const size_t ri = std::min(nr - 1, static_cast<size_t>(static_cast<double>(y - area.y) * nr / area.height));
            const std::vector<float>& values = rows[ri];
            const size_t n = values.size();
            Rgb* line = out.row(y);
            if (!n) {
                for (int x = visible.x; x < visible.right(); ++x) line[x] = table[0];
                continue;
            }
            for (int x = visible.x; x < visible.right(); ++x) {
                const int px = x - area.x;
                size_t i0 = static_cast<size_t>(static_cast<double>(px) * n / area.width);
                size_t i1 = std::min(n, std::max(i0 + 1, static_cast<size_t>(static_cast<double>(px + 1) * n / area.width)));
                i0 = std::min(i0, n - 1);
                float v = values[i0];
                for (size_t i = i0; i < i1; ++i) v = std::max(v, values[i]);
                const double f = std::max(0.0, std::min(1.0, (v - wf.low) / span));
                line[x] = table[static_cast<size_t>(f * 255 + 0.5)];
            }
        }
    } else if (!wf.history().empty()) {
        c.drawImage(wf.history(), area, false);
    } else {
        c.fillRect(area, t.background);
    }
    for (size_t i = 0; i < wf.markers.size(); ++i) {
        const int x = Rect::addClamped(area.x, toPixel(std::floor(wf.markers[i].x * area.width), -1));
        if (x < visible.x || x >= visible.right()) continue;
        for (int y = visible.y; y < visible.bottom(); ++y) out.set(x, y, lerp(out.get(x, y), wf.markers[i].color, 0.6));
    }
}

// ----------------------------------------------------------- ImageComposer --

ImageComposer::ImageComposer(int width, const Theme& theme)
    : width_(std::max(1, width)), theme_(theme), background_(theme.background) {}

Rect ImageComposer::grow(int heightPx) {
    heightPx = std::max(0, heightPx);
    const int top = image_.height();
    Image next(width_, top + heightPx, background_);
    for (int y = 0; y < top; ++y) std::copy(image_.row(y), image_.row(y) + width_, next.row(y));
    image_ = next;
    tops_.push_back(top);
    heights_.push_back(heightPx);
    return rect(0, top, width_, heightPx);
}

Rect ImageComposer::section(int index) const {
    if (index < 0 || index >= sections()) return rect(0, 0, 0, 0);
    return rect(0, tops_[static_cast<size_t>(index)], width_, heights_[static_cast<size_t>(index)]);
}

ImageComposer& ImageComposer::caption(const std::string& text, int heightPx, const std::string& right) {
    const Rect r = grow(heightPx);
    if (r.empty()) return *this;
    Canvas c(image_);
    c.setClip(r);
    c.fillRect(r, theme_.panel);
    const int scale = std::max(1, (heightPx - 4) / 8);
    const int th = textHeight(Font::Font5x7, scale);
    const int y = r.y + (r.height - th) / 2;
    c.text(4, y, text, theme_.accent, Font::Font5x7, scale);
    if (!right.empty()) c.text(width_ - 4 - textWidth(right, Font::Font5x7, scale), y, right, theme_.text, Font::Font5x7, scale);
    return *this;
}

ImageComposer& ImageComposer::text(const std::string& s, int scale, Align align, int heightPx) {
    return text(s, theme_.text, scale, align, heightPx);
}

ImageComposer& ImageComposer::text(const std::string& s, Rgb color, int scale, Align align, int heightPx) {
    scale = std::max(1, scale);
    std::vector<std::string> lines(1);
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\n') lines.push_back(std::string());
        else lines.back() += s[i];
    }
    const int lineHeight = 8 * scale;
    const Rect r = grow(heightPx > 0 ? heightPx : static_cast<int>(lines.size()) * lineHeight + 4);
    if (r.empty()) return *this;
    Canvas c(image_);
    c.setClip(r);
    for (size_t i = 0; i < lines.size(); ++i) {
        const int tw = textWidth(lines[i], Font::Font5x7, scale);
        int x = 2;
        if (align == Align::Center) x = (width_ - tw) / 2;
        else if (align == Align::Right) x = width_ - 2 - tw;
        c.text(x, r.y + 2 + static_cast<int>(i) * lineHeight, lines[i], color, Font::Font5x7, scale);
    }
    return *this;
}

ImageComposer& ImageComposer::plot(const Plot& p, int heightPx) { return plot(p, heightPx, ChartImageOptions::from(p)); }

ImageComposer& ImageComposer::plot(const Plot& p, int heightPx, const ChartImageOptions& options) {
    const Rect r = grow(heightPx);
    if (!r.empty()) renderImage(p, image_, r, theme_, options);
    return *this;
}

ImageComposer& ImageComposer::waterfall(const Waterfall& wf, int heightPx) {
    if (heightPx <= 0) heightPx = waterfallRows(wf);
    if (heightPx <= 0) return *this;
    renderImage(wf, image_, grow(heightPx), theme_);
    return *this;
}

ImageComposer& ImageComposer::image(const Image& picture, int heightPx, bool keepAspect) {
    if (picture.empty()) return *this;
    if (heightPx <= 0)  // the picture's aspect, at most 4 widths tall (a 1 x 16384 picture can't ask for millions of rows)
        heightPx = static_cast<int>(std::min(static_cast<double>(picture.height()) * width_ / picture.width() + 0.5, 4.0 * width_));
    const Rect r = grow(heightPx);
    if (r.empty()) return *this;
    Canvas c(image_);
    c.setClip(r);
    if (!keepAspect) {
        c.drawImage(picture, r, true);
        return *this;
    }
    const double s = std::min(static_cast<double>(r.width) / picture.width(), static_cast<double>(r.height) / picture.height());
    const int w = std::max(1, static_cast<int>(picture.width() * s + 0.5));
    const int h = std::max(1, static_cast<int>(picture.height() * s + 0.5));
    c.drawImage(picture, rect(r.x + (r.width - w) / 2, r.y + (r.height - h) / 2, w, h), true);
    return *this;
}

ImageComposer& ImageComposer::gap(int heightPx) {
    grow(heightPx);
    return *this;
}

ImageComposer& ImageComposer::custom(int heightPx, std::function<void(Canvas&, const Rect&)> draw) {
    const Rect r = grow(heightPx);
    if (r.empty() || !draw) return *this;
    Canvas c(image_);
    c.setClip(r);
    draw(c, r);
    return *this;
}

ImageComposer& ImageComposer::setBackground(Rgb color) {
    background_ = color;
    return *this;
}

std::string ImageComposer::png() const { return encodePng(image_); }

bool ImageComposer::save(const std::string& path, std::string& error) const {
    if (image_.empty()) {
        error = "empty picture: nothing was added";
        return false;
    }
    return savePng(path, image_, error);
}

void ImageComposer::clear() {
    image_ = Image();
    tops_.clear();
    heights_.clear();
}

}  // namespace ui
}  // namespace gfx
