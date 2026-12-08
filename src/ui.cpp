// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   src/ui.cpp
//
//  What this file does
//  -------------------
//  Implementation of ui.h: UTF-8 helpers, Surface, Painter (text, boxes,
//  bars, pictures in four pixel modes), DotCanvas (braille plotting),
//  Display (diff renderer) and the layout helpers.
//
//  Terminal concepts
//  -----------------
//  * Quadrants: U+2596..U+259F plus the half blocks; a 4-bit pattern (top
//    left 1, top right 2, bottom left 4, bottom right 8) picks the glyph.
//  * Braille: U+2800 + an 8-bit dot pattern.  Dot bits by (column, row):
//    (0,0)=0x01 (0,1)=0x02 (0,2)=0x04 (1,0)=0x08 (1,1)=0x10 (1,2)=0x20
//    (0,3)=0x40 (1,3)=0x80.
//  * Two-color cells (quadrants, braille) split the cell's pixels into the
//    brighter and the darker group (around the mean brightness); the
//    foreground is the average of the bright group, the background the
//    average of the dark one.
//  * Display sends a full SGR ("CSI 0;attrs;fg;bg m") whenever the style
//    changes between two cells written, and cursor moves only when the next
//    changed cell is not the one right after the previous.
// ============================================================================
#include "graphicx/ui.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace gfx {
namespace ui {

namespace {

const std::uint32_t kQuadrants[16] = {0x20,   0x2598, 0x259D, 0x2580, 0x2596, 0x258C, 0x259E, 0x259B,
                                      0x2597, 0x259A, 0x2590, 0x259C, 0x2584, 0x2599, 0x259F, 0x2588};
const std::uint8_t kBrailleBit[4][2] = {{0x01, 0x08}, {0x02, 0x10}, {0x04, 0x20}, {0x40, 0x80}};  // [row][col]

// Frame glyphs: top-left, top-right, bottom-left, bottom-right, top,
// bottom, left, right.
struct BorderGlyphs {
    std::uint32_t tl, tr, bl, br, top, bottom, left, right;
};

BorderGlyphs glyphs(Border b) {
    BorderGlyphs g;
    switch (b) {
        case Border::Double: g = {0x2554, 0x2557, 0x255A, 0x255D, 0x2550, 0x2550, 0x2551, 0x2551}; break;
        case Border::Rounded: g = {0x256D, 0x256E, 0x2570, 0x256F, 0x2500, 0x2500, 0x2502, 0x2502}; break;
        case Border::Heavy: g = {0x250F, 0x2513, 0x2517, 0x251B, 0x2501, 0x2501, 0x2503, 0x2503}; break;
        case Border::Dashed: g = {0x250C, 0x2510, 0x2514, 0x2518, 0x254C, 0x254C, 0x254E, 0x254E}; break;
        case Border::Ascii: g = {'+', '+', '+', '+', '-', '-', '|', '|'}; break;
        case Border::Block: g = {0x259B, 0x259C, 0x2599, 0x259F, 0x2580, 0x2584, 0x258C, 0x2590}; break;
        case Border::None: g = {' ', ' ', ' ', ' ', ' ', ' ', ' ', ' '}; break;
        default: g = {0x250C, 0x2510, 0x2514, 0x2518, 0x2500, 0x2500, 0x2502, 0x2502}; break;
    }
    return g;
}

Rgb averageOf(const Rgb* px, const bool* use, int n, bool want) {
    unsigned r = 0, g = 0, b = 0, k = 0;
    for (int i = 0; i < n; ++i) {
        if (use[i] != want) continue;
        r += px[i].r;
        g += px[i].g;
        b += px[i].b;
        ++k;
    }
    if (k == 0) return rgb(0, 0, 0);
    return rgb(static_cast<std::uint8_t>((r + k / 2) / k), static_cast<std::uint8_t>((g + k / 2) / k),
               static_cast<std::uint8_t>((b + k / 2) / k));
}

// Splits n pixels into bright (true) / dark (false) around the mean
// brightness.  Returns false when they are all alike (one color).
bool splitTwo(const Rgb* px, int n, bool* bright) {
    int lum[8], sum = 0, lo = 255, hi = 0;
    for (int i = 0; i < n; ++i) {
        lum[i] = brightness(px[i]);
        sum += lum[i];
        lo = std::min(lo, lum[i]);
        hi = std::max(hi, lum[i]);
    }
    if (hi - lo < 4) {
        for (int i = 0; i < n; ++i) bright[i] = false;
        return false;
    }
    int mean2 = sum * 2;  // compare lum * n * 2 against sum * 2 (no rounding)
    for (int i = 0; i < n; ++i) bright[i] = lum[i] * n * 2 > mean2;
    return true;
}

void appendInt(std::string& out, unsigned v) {
    char buf[12];
    int n = 0;
    do {
        buf[n++] = static_cast<char>('0' + v % 10);
        v /= 10;
    } while (v > 0);
    while (n > 0) out.push_back(buf[--n]);
}

// True for code points whose width terminals agree is one column: ASCII,
// Latin / Greek / Cyrillic letters (no combining marks), general
// punctuation, arrows, maths, box drawing, blocks, geometric shapes, the
// check marks and braille (everything the library draws itself).  After any
// other code point (combining or zero-width marks, CJK, emoji ...) Display
// moves the cursor explicitly, so a width the terminal sees differently
// can't shift the rest of the row (hostile text can't push or pull other
// widgets' text around on the real screen).
bool knownNarrow(std::uint32_t cp) {
    if (cp == 0x00AD) return false;  // soft hyphen: zero or one column
    if (cp < 0x0300) return true;
    if (cp >= 0x0370 && cp <= 0x04FF) return cp < 0x0483 || cp > 0x0489;  // Greek, Cyrillic (no combining)
    if (cp >= 0x2010 && cp <= 0x205E) return true;                         // punctuation
    if (cp >= 0x2190 && cp <= 0x22FF) return true;                         // arrows, maths
    if (cp == 0x25FD || cp == 0x25FE) return false;                        // ◽ ◾: wide (emoji presentation)
    if (cp >= 0x2500 && cp <= 0x25FF) return true;                         // box drawing, blocks, shapes
    if (cp >= 0x2713 && cp <= 0x2718) return true;                         // ✓ ✔ ✕ ✖ ✗ ✘
    if (cp >= 0x2800 && cp <= 0x28FF) return true;                         // braille
    return false;
}

void appendColor(std::string& out, Rgb c, bool fg, ColorMode mode) {
    out += fg ? ";38;" : ";48;";
    if (mode == ColorMode::TrueColor) {
        out += "2;";
        appendInt(out, c.r);
        out.push_back(';');
        appendInt(out, c.g);
        out.push_back(';');
        appendInt(out, c.b);
    } else {
        out += "5;";
        appendInt(out, static_cast<unsigned>(nearestPaletteIndex(c)));
    }
}

}  // namespace

bool operator==(const Cell& a, const Cell& b) { return a.ch == b.ch && a.fg == b.fg && a.bg == b.bg && a.attrs == b.attrs; }

// ------------------------------------------------------------------- UTF-8 --

void appendUtf8(std::string& out, std::uint32_t cp) {
    if ((cp >= 0xD800 && cp <= 0xDFFF) || cp > 0x10FFFF) cp = 0xFFFD;  // not encodable
    if (cp < 0x80) {
        out.push_back(static_cast<char>(cp));
    } else if (cp < 0x800) {
        out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp < 0x10000) {
        out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else {
        out.push_back(static_cast<char>(0xF0 | ((cp >> 18) & 0x07)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
}

std::uint32_t nextCodePoint(const std::string& s, size_t& pos) {
    if (pos >= s.size()) {  // nothing to read (callers loop while pos < size)
        ++pos;
        return 0xFFFD;
    }
    const unsigned char c = static_cast<unsigned char>(s[pos]);
    if (c < 0x80) {
        ++pos;
        return c;
    }
    // Lead byte: length and the allowed range of the second byte (RFC 3629
    // table: rejects overlong forms, surrogates and values > U+10FFFF).
    int n;
    unsigned char lo = 0x80, hi = 0xBF;
    if (c >= 0xC2 && c <= 0xDF) {
        n = 2;
    } else if (c >= 0xE0 && c <= 0xEF) {
        n = 3;
        if (c == 0xE0) lo = 0xA0;
        if (c == 0xED) hi = 0x9F;
    } else if (c >= 0xF0 && c <= 0xF4) {
        n = 4;
        if (c == 0xF0) lo = 0x90;
        if (c == 0xF4) hi = 0x8F;
    } else {
        ++pos;  // continuation byte, C0 / C1 (overlong) or F5..FF
        return 0xFFFD;
    }
    if (pos + static_cast<size_t>(n) > s.size()) {
        ++pos;
        return 0xFFFD;
    }
    std::uint32_t cp = c & (0x7F >> n);
    for (int i = 1; i < n; ++i) {
        const unsigned char d = static_cast<unsigned char>(s[pos + static_cast<size_t>(i)]);
        if (i == 1 ? (d < lo || d > hi) : (d & 0xC0) != 0x80) {
            ++pos;
            return 0xFFFD;
        }
        cp = (cp << 6) | (d & 0x3F);
    }
    pos += static_cast<size_t>(n);
    return cp;
}

std::uint32_t safeCodePoint(std::uint32_t cp) {
    if (cp < 0x20 || cp == 0x7F || (cp >= 0x80 && cp < 0xA0)) return ' ';  // C0, DEL, C1
    if (cp < 0x2028) return cp;                                              // the common case
    if (cp == 0x2028 || cp == 0x2029) return ' ';                            // line / paragraph separator
    if (cp <= 0x202E || (cp >= 0x2066 && cp <= 0x2069)) return 0xFFFD;      // bidi overrides, isolates
    if ((cp >= 0xD800 && cp <= 0xDFFF) || cp > 0x10FFFF) return 0xFFFD;     // not a character
    return cp;
}

std::string sanitize(const std::string& text, bool keepNewlines) {
    std::string out;
    out.reserve(text.size());
    for (size_t i = 0; i < text.size();) {
        const std::uint32_t cp = nextCodePoint(text, i);
        appendUtf8(out, keepNewlines && cp == '\n' ? cp : safeCodePoint(cp));
    }
    return out;
}

int columns(const std::string& text) {
    int n = 0;
    for (size_t i = 0; i < text.size();) {
        nextCodePoint(text, i);
        ++n;
    }
    return n;
}

std::string truncate(const std::string& text, int width) {
    if (width <= 0) return std::string();
    if (columns(text) <= width) return text;
    std::string out;
    size_t i = 0;
    for (int n = 0; n < width - 1 && i < text.size(); ++n) appendUtf8(out, nextCodePoint(text, i));
    appendUtf8(out, 0x2026);  // …
    return out;
}

std::vector<std::string> wrap(const std::string& text, int width) {
    std::vector<std::string> lines;
    if (width <= 0) return lines;
    size_t start = 0;
    while (start <= text.size()) {
        size_t nl = text.find('\n', start);
        std::string para = text.substr(start, nl == std::string::npos ? std::string::npos : nl - start);
        // Greedy word wrap of one paragraph.  Linear in the text: column
        // counts are kept, never recounted (hostile text can be one huge
        // word).
        std::string line;
        int lineCols = 0;
        size_t i = 0;
        while (i < para.size()) {
            size_t sp = para.find(' ', i);
            std::string word = para.substr(i, sp == std::string::npos ? std::string::npos : sp - i);
            i = sp == std::string::npos ? para.size() : sp + 1;
            int wordCols = columns(word);
            if (wordCols > width) {  // a word longer than the line: hard split
                if (!line.empty()) {
                    lines.push_back(line);
                    line.clear();
                    lineCols = 0;
                }
                size_t k = 0;
                while (wordCols > width) {
                    std::string head;
                    for (int n = 0; n < width; ++n) appendUtf8(head, nextCodePoint(word, k));
                    lines.push_back(head);
                    wordCols -= width;
                }
                word.erase(0, k);
            }
            if (line.empty()) {
                line = word;
                lineCols = wordCols;
            } else if (lineCols + 1 + wordCols <= width) {
                line += " " + word;
                lineCols += 1 + wordCols;
            } else {
                lines.push_back(line);
                line = word;
                lineCols = wordCols;
            }
        }
        lines.push_back(line);
        if (nl == std::string::npos) break;
        start = nl + 1;
    }
    return lines;
}

// ----------------------------------------------------------------- Surface --

Surface::Surface(int width, int height, Rgb background) : width_(0), height_(0) { resize(width, height, background); }

void Surface::resize(int width, int height, Rgb background) {
    width_ = std::max(0, width);
    height_ = std::max(0, height);
    Cell c = {' ', rgb(255, 255, 255), background, Plain};
    cells_.assign(static_cast<size_t>(width_) * height_, c);
}

void Surface::clear(Rgb background, Rgb foreground) {
    Cell c = {' ', foreground, background, Plain};
    std::fill(cells_.begin(), cells_.end(), c);
}

std::string Surface::rowText(int y) const {
    std::string s;
    if (y < 0 || y >= height_) return s;
    for (int x = 0; x < width_; ++x) appendUtf8(s, safeCodePoint(at(x, y).ch));
    return s;
}

// ----------------------------------------------------------------- Painter --

Painter::Painter(Surface& surface)
    : surface_(surface), area_(rect(0, 0, surface.width(), surface.height())), clip_(area_) {}

Painter::Painter(Surface& surface, const Rect& area)
    : surface_(surface), area_(area), clip_(intersect(area, rect(0, 0, surface.width(), surface.height()))) {}

Painter Painter::sub(const Rect& local) const {
    Painter p(surface_, rect(area_.x + local.x, area_.y + local.y, local.width, local.height));
    p.clip_ = intersect(p.clip_, clip_);  // never outside this painter
    return p;
}

bool Painter::inside(int x, int y) const {
    return x >= 0 && y >= 0 && x < area_.width && y < area_.height && clip_.contains(area_.x + x, area_.y + y);
}

Cell* Painter::cell(int x, int y) {
    if (!inside(x, y)) return 0;
    return &surface_.at(area_.x + x, area_.y + y);
}

void Painter::put(int x, int y, std::uint32_t ch, Rgb fg, Rgb bg, std::uint8_t attrs) {
    Cell* c = cell(x, y);
    if (!c) return;
    c->ch = safeCodePoint(ch);  // never a control character in a Cell
    c->fg = fg;
    c->bg = bg;
    c->attrs = attrs;
}

void Painter::put(int x, int y, std::uint32_t ch, Rgb fg, std::uint8_t attrs) {
    Cell* c = cell(x, y);
    if (!c) return;
    c->ch = safeCodePoint(ch);  // never a control character in a Cell
    c->fg = fg;
    c->attrs = attrs;
}

void Painter::setBackground(int x, int y, Rgb bg) {
    if (Cell* c = cell(x, y)) c->bg = bg;
}

void Painter::setForeground(int x, int y, Rgb fg) {
    if (Cell* c = cell(x, y)) c->fg = fg;
}

Rect Painter::visible(const Rect& r) const {
    // r (local) cut to what can be drawn: loops over huge rectangles from
    // hostile sizes stay bounded by the surface.
    Rect c = intersect(rect(clip_.x - area_.x, clip_.y - area_.y, clip_.width, clip_.height), rect(0, 0, area_.width, area_.height));
    return intersect(r, c);
}

void Painter::fill(const Rect& r0, Rgb bg, std::uint32_t ch, Rgb fg) {
    const Rect r = visible(r0);
    for (int y = r.y; y < r.bottom(); ++y)
        for (int x = r.x; x < r.right(); ++x) put(x, y, ch, fg, bg, Plain);
}

void Painter::tint(const Rect& r0, Rgb bg) {
    const Rect r = visible(r0);
    for (int y = r.y; y < r.bottom(); ++y)
        for (int x = r.x; x < r.right(); ++x) setBackground(x, y, bg);
}

void Painter::darken(const Rect& r0, double factor) {
    const Rect r = visible(r0);
    for (int y = r.y; y < r.bottom(); ++y) {
        for (int x = r.x; x < r.right(); ++x) {
            if (Cell* c = cell(x, y)) {
                c->bg = scale(c->bg, factor);
                c->fg = scale(c->fg, factor);
            }
        }
    }
}

int Painter::text(int x, int y, const std::string& s, Rgb fg, std::uint8_t attrs) {
    for (size_t i = 0; i < s.size();) put(x++, y, nextCodePoint(s, i), fg, attrs);
    return x;
}

int Painter::text(int x, int y, const std::string& s, Rgb fg, Rgb bg, std::uint8_t attrs) {
    for (size_t i = 0; i < s.size();) put(x++, y, nextCodePoint(s, i), fg, bg, attrs);
    return x;
}

void Painter::text(const Rect& r, const std::string& s, Rgb fg, Align align, std::uint8_t attrs) {
    if (r.empty()) return;
    std::string t = truncate(s, r.width);
    int w = columns(t);
    int x = r.x;
    if (align == Align::Center) x += (r.width - w) / 2;
    else if (align == Align::Right) x = r.right() - w;
    text(x, r.y + (r.height - 1) / 2, t, fg, attrs);
}

int Painter::paragraph(const Rect& r, const std::string& s, Rgb fg, std::uint8_t attrs) {
    std::vector<std::string> lines = wrap(s, r.width);
    int n = std::min(static_cast<int>(lines.size()), r.height);
    for (int i = 0; i < n; ++i) text(r.x, r.y + i, lines[static_cast<size_t>(i)], fg, attrs);
    return n;
}

void Painter::hline(int x, int y, int length, Rgb fg, Border border) {
    std::uint32_t ch = glyphs(border).top;
    for (int i = 0; i < length; ++i) put(x + i, y, ch, fg);
}

void Painter::vline(int x, int y, int length, Rgb fg, Border border) {
    std::uint32_t ch = glyphs(border).left;
    for (int i = 0; i < length; ++i) put(x, y + i, ch, fg);
}

void Painter::box(const Rect& r, Rgb fg, Border border, const std::string& title, Align titleAlign, std::uint8_t titleAttrs) {
    if (r.width < 2 || r.height < 2) return;
    if (border != Border::None) {
        BorderGlyphs g = glyphs(border);
        for (int x = r.x + 1; x < r.right() - 1; ++x) {
            put(x, r.y, g.top, fg);
            put(x, r.bottom() - 1, g.bottom, fg);
        }
        for (int y = r.y + 1; y < r.bottom() - 1; ++y) {
            put(r.x, y, g.left, fg);
            put(r.right() - 1, y, g.right, fg);
        }
        put(r.x, r.y, g.tl, fg);
        put(r.right() - 1, r.y, g.tr, fg);
        put(r.x, r.bottom() - 1, g.bl, fg);
        put(r.right() - 1, r.bottom() - 1, g.br, fg);
    }
    if (!title.empty() && r.width > 4) text(rect(r.x + 2, r.y, r.width - 4, 1), title, fg, titleAlign, titleAttrs);
}

void Painter::panel(const Rect& r, Rgb fg, Rgb bg, Border border, const std::string& title) {
    fill(r, bg);
    box(r, fg, border, title);
}

void Painter::shadow(const Rect& r) {
    darken(rect(r.right(), r.y + 1, 2, r.height), 0.4);
    darken(rect(r.x + 2, r.bottom(), r.width, 1), 0.4);
}

void Painter::bar(const Rect& r, double fraction, Rgb fg, Rgb bg) {
    if (r.empty()) return;
    if (!(fraction > 0)) fraction = 0;  // also NaN
    fraction = std::min(1.0, fraction);
    const double eighths = std::floor(fraction * r.width * 8.0 + 0.5);  // double: no int overflow
    // Only the columns and rows this painter can show (a huge rectangle costs nothing more).
    const int x0 = std::max(0, -r.x), x1 = std::min(r.width, width() - r.x);
    const int y0 = std::max(r.y, 0), y1 = std::min(r.bottom(), height());
    for (int x = x0; x < x1; ++x) {
        const double left = eighths - 8.0 * x;
        const int k = left <= 0 ? 0 : (left >= 8 ? 8 : static_cast<int>(left));
        std::uint32_t ch = k == 0 ? ' ' : (k == 8 ? 0x2588 : 0x2590 - static_cast<std::uint32_t>(k));
        for (int y = y0; y < y1; ++y) put(r.x + x, y, ch, fg, bg);
    }
}

void Painter::columnBar(const Rect& r, double fraction, Rgb fg, Rgb bg) {
    if (r.empty()) return;
    if (!(fraction > 0)) fraction = 0;
    fraction = std::min(1.0, fraction);
    const double eighths = std::floor(fraction * r.height * 8.0 + 0.5);
    const int x0 = std::max(r.x, 0), x1 = std::min(r.right(), width());
    for (int i = 0; i < r.height; ++i) {  // i = 0 is the bottom row
        const int y = r.bottom() - 1 - i;
        if (y < 0) break;
        if (y >= height()) {  // below what is shown: skip ahead
            i += y - height();
            continue;
        }
        const double left = eighths - 8.0 * i;
        const int k = left <= 0 ? 0 : (left >= 8 ? 8 : static_cast<int>(left));
        std::uint32_t ch = k == 0 ? ' ' : 0x2580 + static_cast<std::uint32_t>(k);
        for (int x = x0; x < x1; ++x) put(x, y, ch, fg, bg);
    }
}

void pixelsPerCell(PixelMode mode, int& across, int& down) {
    switch (mode) {
        case PixelMode::Quadrants: across = 2; down = 2; break;
        case PixelMode::Braille:
        case PixelMode::Dots: across = 2; down = 4; break;
        default: across = 1; down = 2; break;
    }
}

void Painter::image(const Rect& r, const Image& img, PixelMode mode, Filter filter, const DotOptions& dots) {
    if (r.empty() || img.empty()) return;
    // Only the cells that can show are computed (r may be far larger than
    // the surface), with 64-bit arithmetic for the pixel spans.
    const Rect vis = visible(r);
    if (vis.empty()) return;
    int across, down;
    pixelsPerCell(mode, across, down);
    const long long pw = static_cast<long long>(r.width) * across, ph = static_cast<long long>(r.height) * down;

    // Source span of every target pixel (box average or nearest).  A box
    // average reads at most kMaxSamples x kMaxSamples pixels (evenly
    // spread) so a huge picture in a small cell costs the same as a small
    // one: the drawing time is bounded by the cells, not by the image.
    struct Sampler {
        const Image& img;
        long long pw, ph;
        Filter filter;
        Rgb operator()(long long px, long long py) const {
            enum { kMaxSamples = 16 };
            const long long iw = img.width(), ih = img.height();
            long long x0 = px * iw / pw, x1 = std::max(x0 + 1, (px + 1) * iw / pw);
            long long y0 = py * ih / ph, y1 = std::max(y0 + 1, (py + 1) * ih / ph);
            x0 = std::min(x0, iw - 1);
            y0 = std::min(y0, ih - 1);
            x1 = std::min(x1, iw);
            y1 = std::min(y1, ih);
            if (filter == Filter::Nearest || (x1 - x0 == 1 && y1 - y0 == 1)) return img.get(static_cast<int>(x0), static_cast<int>(y0));
            const long long sx = std::max(1LL, (x1 - x0) / kMaxSamples), sy = std::max(1LL, (y1 - y0) / kMaxSamples);
            unsigned long long rr = 0, gg = 0, bb = 0, n = 0;
            for (long long y = y0; y < y1; y += sy) {
                const Rgb* row = img.row(static_cast<int>(y));
                for (long long x = x0; x < x1; x += sx, ++n) {
                    rr += row[x].r;
                    gg += row[x].g;
                    bb += row[x].b;
                }
            }
            return rgb(static_cast<std::uint8_t>(rr / n), static_cast<std::uint8_t>(gg / n), static_cast<std::uint8_t>(bb / n));
        }
    } sample = {img, pw, ph, filter};

    if (mode == PixelMode::Dots) {
        // The visible cells' dots at once (diffusion carries the error from
        // dot to dot); the dot screen keeps its place in r, so it does not
        // crawl when r is partly off screen.
        const int ox = vis.x - r.x, oy = vis.y - r.y;
        const int dw = vis.width * 2, dh = vis.height * 4;
        std::vector<Rgb> col(static_cast<size_t>(dw) * dh);
        std::vector<float> lum(col.size());
        for (int y = 0; y < dh; ++y)
            for (int x = 0; x < dw; ++x) {
                const size_t i = static_cast<size_t>(y) * dw + x;
                col[i] = sample(static_cast<long long>(ox) * 2 + x, static_cast<long long>(oy) * 4 + y);
                const int b = brightness(col[i]);
                lum[i] = static_cast<float>(dots.invert ? 255 - b : b);
            }
        static const int kBayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
        const float cut = static_cast<float>(std::max(0, std::min(255, dots.threshold)));
        std::vector<std::uint8_t> on(col.size(), 0);
        for (int y = 0; y < dh; ++y)
            for (int x = 0; x < dw; ++x) {
                const size_t i = static_cast<size_t>(y) * dw + x;
                const float v = lum[i];
                if (dots.dither == Dither::Ordered) {
                    // The cut moved by the pattern over a full step (+-127):
                    // black stays empty, white full, mid-tones a screen.
                    const float t = (kBayer[(oy * 4 + y) & 3][(ox * 2 + x) & 3] + 0.5f) / 16.0f - 0.5f;
                    on[i] = v > cut + t * 255 ? 1 : 0;
                } else if (dots.dither == Dither::Diffuse) {
                    on[i] = v >= cut ? 1 : 0;
                    const float err = v - (on[i] ? 255.0f : 0.0f);
                    if (x + 1 < dw) lum[i + 1] += err * 7 / 16;
                    if (y + 1 < dh) {
                        const size_t d = i + static_cast<size_t>(dw);
                        if (x > 0) lum[d - 1] += err * 3 / 16;
                        lum[d] += err * 5 / 16;
                        if (x + 1 < dw) lum[d + 1] += err * 1 / 16;
                    }
                } else {
                    on[i] = v >= cut ? 1 : 0;
                }
            }
        for (int cy = 0; cy < vis.height; ++cy)
            for (int cx = 0; cx < vis.width; ++cx) {
                std::uint32_t bits = 0;
                unsigned rr = 0, gg = 0, bb = 0, n = 0;
                for (int row = 0; row < 4; ++row)
                    for (int c = 0; c < 2; ++c) {
                        const size_t i = static_cast<size_t>(cy * 4 + row) * dw + cx * 2 + c;
                        if (!on[i]) continue;
                        bits |= kBrailleBit[row][c];
                        rr += col[i].r;
                        gg += col[i].g;
                        bb += col[i].b;
                        ++n;
                    }
                const int x = vis.x + cx, y = vis.y + cy;  // (local: vis is local to this painter)
                if (n == 0) put(x, y, ' ', rgb(255, 255, 255));
                else put(x, y, 0x2800 + bits, rgb(static_cast<std::uint8_t>(rr / n), static_cast<std::uint8_t>(gg / n), static_cast<std::uint8_t>(bb / n)));
            }
        return;
    }

    static const char kRamp[] = " .:-=+*#%@";
    Rgb px[8];
    bool bright[8];
    for (int cy = vis.y - r.y; cy < vis.bottom() - r.y; ++cy) {
        for (int cx = vis.x - r.x; cx < vis.right() - r.x; ++cx) {
            int x = r.x + cx, y = r.y + cy;
            long long bx = static_cast<long long>(cx) * across, by = static_cast<long long>(cy) * down;
            switch (mode) {
                case PixelMode::HalfBlocks: {
                    Rgb top = sample(bx, by), bottom = sample(bx, by + 1);
                    if (top == bottom) put(x, y, ' ', top, bottom);
                    else put(x, y, 0x2580, top, bottom);
                    break;
                }
                case PixelMode::Ascii: {
                    Rgb top = sample(bx, by), bottom = sample(bx, by + 1);
                    Rgb mean = lerp(top, bottom, 0.5);
                    int i = (brightness(mean) * 9 + 127) / 255;
                    put(x, y, static_cast<std::uint32_t>(kRamp[i]), mean);
                    break;
                }
                case PixelMode::Quadrants: {
                    px[0] = sample(bx, by);
                    px[1] = sample(bx + 1, by);
                    px[2] = sample(bx, by + 1);
                    px[3] = sample(bx + 1, by + 1);
                    if (!splitTwo(px, 4, bright)) {
                        put(x, y, ' ', px[0], averageOf(px, bright, 4, false));
                        break;
                    }
                    int pattern = (bright[0] ? 1 : 0) | (bright[1] ? 2 : 0) | (bright[2] ? 4 : 0) | (bright[3] ? 8 : 0);
                    put(x, y, kQuadrants[pattern], averageOf(px, bright, 4, true), averageOf(px, bright, 4, false));
                    break;
                }
                case PixelMode::Braille: {
                    for (int row = 0; row < 4; ++row)
                        for (int col = 0; col < 2; ++col) px[row * 2 + col] = sample(bx + col, by + row);
                    if (!splitTwo(px, 8, bright)) {
                        put(x, y, ' ', px[0], averageOf(px, bright, 8, false));
                        break;
                    }
                    std::uint32_t bits = 0;
                    for (int row = 0; row < 4; ++row)
                        for (int col = 0; col < 2; ++col)
                            if (bright[row * 2 + col]) bits |= kBrailleBit[row][col];
                    put(x, y, 0x2800 + bits, averageOf(px, bright, 8, true), averageOf(px, bright, 8, false));
                    break;
                }
                case PixelMode::Dots: break;  // (drawn above)
            }
        }
    }
}

// --------------------------------------------------------------- DotCanvas --

DotCanvas::DotCanvas(int columns, int rows) : columns_(0), rows_(0) { resize(columns, rows); }

void DotCanvas::resize(int columns, int rows) {
    columns_ = std::max(0, columns);
    rows_ = std::max(0, rows);
    bits_.assign(static_cast<size_t>(columns_) * rows_, 0);
    colors_.assign(static_cast<size_t>(columns_) * rows_, rgb(255, 255, 255));
}

void DotCanvas::clear() { std::fill(bits_.begin(), bits_.end(), 0); }

void DotCanvas::set(int x, int y, Rgb color) {
    if (x < 0 || y < 0 || x >= dotWidth() || y >= dotHeight()) return;
    size_t i = static_cast<size_t>(y / 4) * columns_ + x / 2;
    bits_[i] |= kBrailleBit[y % 4][x % 2];
    colors_[i] = color;
}

void DotCanvas::unset(int x, int y) {
    if (x < 0 || y < 0 || x >= dotWidth() || y >= dotHeight()) return;
    bits_[static_cast<size_t>(y / 4) * columns_ + x / 2] &= static_cast<std::uint8_t>(~kBrailleBit[y % 4][x % 2]);
}

bool DotCanvas::get(int x, int y) const {
    if (x < 0 || y < 0 || x >= dotWidth() || y >= dotHeight()) return false;
    return (bits_[static_cast<size_t>(y / 4) * columns_ + x / 2] & kBrailleBit[y % 4][x % 2]) != 0;
}

void DotCanvas::line(int x0, int y0, int x1, int y1, Rgb color) {
    int dx = std::abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -std::abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        set(x0, y0, color);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            err += dx;
            y0 += sy;
        }
    }
}

void DotCanvas::column(int x, int y0, int y1, Rgb color) {
    if (y0 > y1) std::swap(y0, y1);
    for (int y = std::max(0, y0); y <= std::min(dotHeight() - 1, y1); ++y) set(x, y, color);
}

void DotCanvas::paint(Painter& p, int x, int y, std::uint8_t attrs) const {
    for (int r = 0; r < rows_; ++r) {
        for (int c = 0; c < columns_; ++c) {
            size_t i = static_cast<size_t>(r) * columns_ + c;
            if (bits_[i]) p.put(x + c, y + r, 0x2800 + bits_[i], colors_[i], attrs);
        }
    }
}

// ----------------------------------------------------------------- Display --

Display::Display(ColorMode mode)
    : mode_(mode), width_(0), height_(0), cursorVisible_(false), cursorX_(0), cursorY_(0), originX_(0), originY_(0),
      synchronized_(true) {}

void Display::setOrigin(int x, int y) {
    const int kMaxOrigin = 65535;  // (a terminal is never that big; keeps the row/column numbers in range)
    x = std::max(0, std::min(kMaxOrigin, x));
    y = std::max(0, std::min(kMaxOrigin, y));
    if (x == originX_ && y == originY_) return;
    originX_ = x;
    originY_ = y;
    invalidate();
}

void Display::setColorMode(ColorMode mode) {
    if (mode != mode_) invalidate();
    mode_ = mode;
}

void Display::invalidate() { std::fill(valid_.begin(), valid_.end(), false); }

std::string renderLines(const Surface& s, ColorMode mode, bool colors) {
    std::string out;
    for (int y = 0; y < s.height(); ++y) {
        bool haveStyle = false;
        Cell style = Cell();
        for (int x = 0; x < s.width(); ++x) {
            const Cell& c = s.at(x, y);
            if (colors && (!haveStyle || style.attrs != c.attrs || style.fg != c.fg || style.bg != c.bg)) {
                out += "\x1b[0";
                if (c.attrs & Bold) out += ";1";
                if (c.attrs & Dim) out += ";2";
                if (c.attrs & Italic) out += ";3";
                if (c.attrs & Underline) out += ";4";
                if (c.attrs & Reverse) out += ";7";
                if (c.attrs & Strike) out += ";9";
                appendColor(out, c.fg, true, mode);
                appendColor(out, c.bg, false, mode);
                out.push_back('m');
                style = c;
                haveStyle = true;
            }
            appendUtf8(out, safeCodePoint(c.ch));  // never send control characters
        }
        if (colors) out += "\x1b[0m";
        out.push_back('\n');
    }
    return out;
}

void Display::render(const Surface& s, std::string& out) {
    if (s.width() != width_ || s.height() != height_) {
        width_ = s.width();
        height_ = s.height();
        shown_.assign(static_cast<size_t>(width_) * height_, Cell());
        valid_.assign(static_cast<size_t>(width_) * height_, false);
    }
    if (synchronized_) out += "\x1b[?2026h";
    bool haveStyle = false;
    Cell style = Cell();
    int curX = -1, curY = -1;
    for (int y = 0; y < height_; ++y) {
        for (int x = 0; x < width_; ++x) {
            size_t i = static_cast<size_t>(y) * width_ + x;
            const Cell& c = s.at(x, y);
            if (valid_[i] && shown_[i] == c) continue;
            shown_[i] = c;
            valid_[i] = true;
            if (x != curX || y != curY) {
                out += "\x1b[";
                appendInt(out, static_cast<unsigned>(originY_ + y + 1));
                out.push_back(';');
                appendInt(out, static_cast<unsigned>(originX_ + x + 1));
                out.push_back('H');
            }
            // A space shows no foreground: keep whatever color is current.
            bool blank = c.ch == ' ' && !(c.attrs & (Underline | Reverse | Strike));
            bool attrsChange = !haveStyle || style.attrs != c.attrs;
            bool fgChange = !blank && (attrsChange || style.fg != c.fg);
            bool bgChange = attrsChange || style.bg != c.bg;
            if (attrsChange) {
                // New attributes: reset, then everything.
                out += "\x1b[0";
                if (c.attrs & Bold) out += ";1";
                if (c.attrs & Dim) out += ";2";
                if (c.attrs & Italic) out += ";3";
                if (c.attrs & Underline) out += ";4";
                if (c.attrs & Blink) out += ";5";
                if (c.attrs & Reverse) out += ";7";
                if (c.attrs & Strike) out += ";9";
                appendColor(out, c.fg, true, mode_);
                appendColor(out, c.bg, false, mode_);
                out.push_back('m');
                style = c;
                haveStyle = true;
            } else if (fgChange || bgChange) {
                // Same attributes: only the colors that differ.  appendColor
                // writes ";38;..." so the leading ';' is dropped once.
                std::string sgr;
                if (fgChange) appendColor(sgr, c.fg, true, mode_);
                if (bgChange) appendColor(sgr, c.bg, false, mode_);
                out += "\x1b[";
                out.append(sgr, 1, std::string::npos);
                out.push_back('m');
                if (fgChange) style.fg = c.fg;
                if (bgChange) style.bg = c.bg;
            }
            const std::uint32_t ch = safeCodePoint(c.ch);  // never send control characters
            appendUtf8(out, ch);
            curX = knownNarrow(ch) ? x + 1 : -1;  // unsure of its width: move explicitly next time
            curY = y;
        }
    }
    out += "\x1b[0m";
    if (cursorVisible_ && cursorX_ >= 0 && cursorY_ >= 0 && cursorX_ < width_ && cursorY_ < height_) {
        out += "\x1b[";
        appendInt(out, static_cast<unsigned>(originY_ + cursorY_ + 1));
        out.push_back(';');
        appendInt(out, static_cast<unsigned>(originX_ + cursorX_ + 1));
        out += "H\x1b[?25h";
    } else {
        out += "\x1b[?25l";
    }
    if (synchronized_) out += "\x1b[?2026l";
}

// ------------------------------------------------------------------ layout --

namespace {

// A cell count from a double (fixed / percent sizes): NaN, negative and
// huge values never reach an int conversion.
int toCells(double v) {
    if (!(v > 0)) return 0;
    return v >= 1e9 ? 1000000000 : static_cast<int>(v);
}

// A flex share: NaN, negative and infinite weights are 0 / capped.
double shareOf(double v) { return v > 0 ? std::min(v, 1e9) : 0.0; }

std::vector<int> splitLengths(int total, const std::vector<Size>& sizes, int gap) {
    std::vector<int> len(sizes.size(), 0);
    if (sizes.empty()) return len;
    const long long gaps = static_cast<long long>(gap) * static_cast<long long>(sizes.size() - 1);
    int avail = static_cast<int>(std::min(2147483647LL, std::max(0LL, static_cast<long long>(total) - gaps)));
    long long used = 0;
    double flexSum = 0;
    for (size_t i = 0; i < sizes.size(); ++i) {
        if (sizes[i].kind == Size::Fixed) len[i] = toCells(sizes[i].value);
        else if (sizes[i].kind == Size::Percent) len[i] = toCells(avail * sizes[i].value / 100.0);
        else flexSum += sizes[i].kind == Size::Fit ? 1.0 : shareOf(sizes[i].value);  // fit: flex(1) here
        len[i] = std::min(std::max(0, len[i]), avail);
        used += len[i];
    }
    // Fixed / percent parts that don't fit are shrunk from the end.
    for (size_t i = sizes.size(); i-- > 0 && used > avail;) {
        int cut = static_cast<int>(std::min<long long>(len[i], used - avail));
        len[i] -= cut;
        used -= cut;
    }
    int left = avail - static_cast<int>(used);
    if (flexSum > 0 && left > 0) {
        int given = 0;
        size_t lastFlex = 0;
        for (size_t i = 0; i < sizes.size(); ++i) {
            if (sizes[i].kind != Size::Flex && sizes[i].kind != Size::Fit) continue;
            const double share = sizes[i].kind == Size::Fit ? 1.0 : shareOf(sizes[i].value);
            len[i] = static_cast<int>(left * share / flexSum);
            given += len[i];
            lastFlex = i;
        }
        len[lastFlex] += left - given;  // rounding remainder
    }
    return len;
}

}  // namespace

std::vector<Rect> splitRows(const Rect& r, const std::vector<Size>& sizes, int gap) {
    std::vector<int> len = splitLengths(r.height, sizes, gap);
    std::vector<Rect> out;
    int y = r.y;
    for (size_t i = 0; i < len.size(); ++i) {
        out.push_back(rect(r.x, y, r.width, len[i]));
        y = Rect::addClamped(y, Rect::addClamped(len[i], gap));
    }
    return out;
}

std::vector<Rect> splitColumns(const Rect& r, const std::vector<Size>& sizes, int gap) {
    std::vector<int> len = splitLengths(r.width, sizes, gap);
    std::vector<Rect> out;
    int x = r.x;
    for (size_t i = 0; i < len.size(); ++i) {
        out.push_back(rect(x, r.y, len[i], r.height));
        x = Rect::addClamped(x, Rect::addClamped(len[i], gap));
    }
    return out;
}

Rect centered(const Rect& outer, int width, int height) {
    width = std::min(width, outer.width);
    height = std::min(height, outer.height);
    return rect(outer.x + (outer.width - width) / 2, outer.y + (outer.height - height) / 2, width, height);
}

}  // namespace ui
}  // namespace gfx
