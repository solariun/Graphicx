// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   include/graphicx/ui.h
//
//  What this file does
//  -------------------
//  The cell layer of the user interface toolkit:
//    gfx::ui::Surface   a grid of character cells (character, foreground,
//                       background, attributes): what the screen should show
//    gfx::ui::Painter   draws on a Surface inside a clipped rectangle with
//                       local coordinates: text, fills, lines and boxes with
//                       box-drawing borders, shadows, and pictures
//                       (gfx::Image) as half blocks, quadrants (2x2 pixels per
//                       cell), braille (2x4 dots per cell) or ASCII
//    gfx::ui::DotCanvas a braille "pixel" canvas for crisp plots: 2x4 dots
//                       per cell, one color per cell, drawn over whatever
//                       background is there
//    gfx::ui::Display   turns a Surface into the escape sequences that update
//                       the terminal, sending only the cells that changed
//    layout helpers     split a rectangle into rows / columns by fixed size,
//                       percentage or flexible share
//  The widgets (buttons, sliders, lists, charts, waterfalls ...) are in
//  widgets.h and build on this file.
//
//  Example
//  -------
//      gfx::terminal::Session session;
//      gfx::ui::Surface surface(80, 24);
//      gfx::ui::Display display;
//      gfx::ui::Painter p(surface);
//      p.fill(gfx::hex(0x101010));
//      p.box(gfx::rect(0, 0, 80, 24), gfx::hex(0xffb000), gfx::ui::Border::Rounded, " Hello ");
//      p.text(2, 2, "Graphicx UI", gfx::hex(0xffffff), gfx::ui::Bold);
//      std::string out;
//      display.render(surface, out);
//      session.write(out);
//
//  Terminal notes
//  --------------
//  * Every glyph is assumed to be one column wide (box drawing, blocks,
//    braille and Latin text are); double-width CJK / emoji are not handled.
//  * Colors are 24-bit in the Surface; the Display sends them as truecolor
//    or as the nearest xterm-256 color (ColorMode).
//  * Text may come from anywhere (radio data, files, the network), so no
//    control character ever reaches the terminal: Painter stores every code
//    point through safeCodePoint() and Display / renderLines() filter again
//    when they write bytes.  Invalid UTF-8 decodes to U+FFFD.
//
//  Contributing
//  ------------
//  * Never store a control character into a Cell: write cells through
//    Painter::put / fill / text (they call safeCodePoint), or call
//    safeCodePoint() yourself before setting Cell::ch directly.
//  * Never emit a Cell's code point without safeCodePoint() (Display and
//    renderLines do): that is the second line of defence.
// ============================================================================
#ifndef GRAPHICX_UI_H
#define GRAPHICX_UI_H

#include <cstdint>
#include <string>
#include <vector>

#include "canvas.h"
#include "color.h"
#include "graphicx.h"

namespace gfx {
namespace ui {

// Text attributes (combine with |).
enum Attr : std::uint8_t {
    Plain = 0,
    Bold = 1,
    Dim = 2,
    Italic = 4,
    Underline = 8,
    Reverse = 16,
    Blink = 32,
    Strike = 64
};

struct Cell {
    std::uint32_t ch;  // Unicode code point (' ' = empty)
    Rgb fg;
    Rgb bg;
    std::uint8_t attrs;
};
bool operator==(const Cell& a, const Cell& b);
inline bool operator!=(const Cell& a, const Cell& b) { return !(a == b); }

// ----------------------------------------------------------------- UTF-8 --

// Appends the UTF-8 bytes of codePoint (surrogates and values above
// U+10FFFF are written as U+FFFD).
void appendUtf8(std::string& out, std::uint32_t codePoint);
// Decodes the code point at text[pos] and advances pos.  Strict: invalid
// bytes, overlong forms, surrogates and values above U+10FFFF give U+FFFD
// (one byte consumed), so "\xC0\x9B" can never smuggle an ESC.
std::uint32_t nextCodePoint(const std::string& text, size_t& pos);

// What may be stored in a Cell and sent to the terminal:
//   C0 controls U+0000..U+001F (ESC, BEL, BS, CR, LF, TAB ...), DEL U+007F,
//   C1 controls U+0080..U+009F (some terminals read U+009B as CSI) and the
//   line / paragraph separators U+2028 / U+2029 become ' ';
//   bidi embeddings / overrides / isolates U+202A..U+202E, U+2066..U+2069
//   (they can disguise text), surrogates and values above U+10FFFF become
//   U+FFFD;
//   everything else is returned unchanged.
std::uint32_t safeCodePoint(std::uint32_t codePoint);
// True when safeCodePoint(codePoint) == codePoint.
inline bool isSafeCodePoint(std::uint32_t codePoint) { return safeCodePoint(codePoint) == codePoint; }
// `text` decoded and re-encoded with every code point through
// safeCodePoint() (invalid UTF-8 -> U+FFFD), for untrusted text that goes
// somewhere other than a Painter (a log, a file, a window title).
// keepNewlines: '\n' is kept (default) instead of becoming ' '.
std::string sanitize(const std::string& text, bool keepNewlines = true);
// Number of columns `text` takes (= code points; see the terminal notes).
int columns(const std::string& text);
// At most `width` columns; adds "…" when it cut something (and width > 1).
std::string truncate(const std::string& text, int width);
// Word wrap into lines of at most `width` columns ('\n' starts a new line).
std::vector<std::string> wrap(const std::string& text, int width);

// --------------------------------------------------------------- Surface --

class Surface {
public:
    Surface(int width = 0, int height = 0, Rgb background = rgb(0, 0, 0));

    int width() const { return width_; }
    int height() const { return height_; }
    void resize(int width, int height, Rgb background = rgb(0, 0, 0));
    void clear(Rgb background, Rgb foreground = rgb(255, 255, 255));

    bool inside(int x, int y) const { return x >= 0 && y >= 0 && x < width_ && y < height_; }
    Cell& at(int x, int y) { return cells_[static_cast<size_t>(y) * width_ + x]; }
    const Cell& at(int x, int y) const { return cells_[static_cast<size_t>(y) * width_ + x]; }

    // The text of row y (characters only), for tests and screen readers.
    std::string rowText(int y) const;

private:
    int width_, height_;
    std::vector<Cell> cells_;
};

// --------------------------------------------------------------- Painter --

enum class Border {
    None,     // nothing (the box still reserves its frame cells)
    Single,   // ┌─┐
    Double,   // ╔═╗
    Rounded,  // ╭─╮
    Heavy,    // ┏━┓
    Dashed,   // ┌╌┐
    Ascii,    // +-+
    Block     // ▛▀▜ (thick, half-block frame)
};

// How Painter::image turns pixels into cells.
enum class PixelMode {
    HalfBlocks,  // ▀ with two colors: 1x2 pixels per cell (default, best color)
    Quadrants,   // ▖▗▘▝▚... two colors: 2x2 pixels per cell
    Braille,     // ⠿ dots, two colors: 2x4 pixels per cell (finest detail)
    Ascii,       // characters by brightness, colored: 1x2 pixels per cell
    Dots         // ⠿ dots only, 2x4 per cell, the background left as it is:
                 // a dot where the picture is bright (one cut for the whole
                 // picture, dithered; DotOptions), coloured by its pixels
                 // (a fastfetch-style logo)
};
// How PixelMode::Dots lights a dot.
enum class Dither {
    None,     // a dot where the pixel is at least the threshold: hard edges
    Ordered,  // a 4 x 4 Bayer pattern: mid-tones as a steady dot screen (default)
    Diffuse   // Floyd-Steinberg error diffusion: the finest shades, grainy
};
struct DotOptions {
    DotOptions() : threshold(128), dither(Dither::Ordered), invert(false) {}
    int threshold;  // 0..255: the brightness a dot needs (Dither::None) or the mid-tone
    Dither dither;
    bool invert;    // dots where the picture is dark (a dark logo on white)
};
// Pixels per cell for a mode (columns x rows of pixels).
void pixelsPerCell(PixelMode mode, int& across, int& down);

class Painter {
public:
    // Whole surface.
    explicit Painter(Surface& surface);
    // `area` of the surface (absolute coordinates), clipped to it.
    Painter(Surface& surface, const Rect& area);

    // A painter for a rectangle given in this painter's coordinates.
    Painter sub(const Rect& local) const;

    int width() const { return area_.width; }
    int height() const { return area_.height; }
    Rect bounds() const { return rect(0, 0, area_.width, area_.height); }
    const Rect& area() const { return area_; }  // absolute position and size
    Surface& surface() { return surface_; }

    bool inside(int x, int y) const;
    // Cell at local (x, y), or nullptr outside.
    Cell* cell(int x, int y);

    // ---- cells
    void put(int x, int y, std::uint32_t ch, Rgb fg, Rgb bg, std::uint8_t attrs = Plain);
    // Keeps the background already there.
    void put(int x, int y, std::uint32_t ch, Rgb fg, std::uint8_t attrs = Plain);
    void setBackground(int x, int y, Rgb bg);
    void setForeground(int x, int y, Rgb fg);
    // Every cell of r: character ch in fg over bg.
    void fill(const Rect& r, Rgb bg, std::uint32_t ch = ' ', Rgb fg = rgb(255, 255, 255));
    void fill(Rgb bg) { fill(bounds(), bg); }
    // Only the backgrounds of r (text stays).
    void tint(const Rect& r, Rgb bg);
    // Darkens the backgrounds and foregrounds of r (factor 0..1).
    void darken(const Rect& r, double factor);

    // ---- text (one line; '\n' is not interpreted).  Returns the column after.
    int text(int x, int y, const std::string& text, Rgb fg, std::uint8_t attrs = Plain);
    int text(int x, int y, const std::string& text, Rgb fg, Rgb bg, std::uint8_t attrs = Plain);
    // Inside r (vertically centered), truncated with "…" when too long.
    void text(const Rect& r, const std::string& text, Rgb fg, Align align, std::uint8_t attrs = Plain);
    // Word-wrapped into r; returns the number of lines used.
    int paragraph(const Rect& r, const std::string& text, Rgb fg, std::uint8_t attrs = Plain);

    // ---- lines and boxes
    void hline(int x, int y, int length, Rgb fg, Border border = Border::Single);
    void vline(int x, int y, int length, Rgb fg, Border border = Border::Single);
    // Frame on the edge of r, optional title in it (" Title " looks best).
    void box(const Rect& r, Rgb fg, Border border = Border::Single, const std::string& title = std::string(),
             Align titleAlign = Align::Left, std::uint8_t titleAttrs = Bold);
    // Frame + background inside.
    void panel(const Rect& r, Rgb fg, Rgb bg, Border border = Border::Rounded, const std::string& title = std::string());
    // A drop shadow right of and below r (darkens what is there).
    void shadow(const Rect& r);

    // ---- pictures: `image` scaled into r (in cells) with the given mode.
    // PixelMode::Dots uses `dots`; the other modes ignore it.
    void image(const Rect& r, const Image& image, PixelMode mode = PixelMode::HalfBlocks, Filter filter = Filter::Box,
               const DotOptions& dots = DotOptions());

    // ---- horizontal bar with 1/8-cell resolution: `fraction` 0..1 of r's
    // width filled with fg over bg (progress bars, meters).
    void bar(const Rect& r, double fraction, Rgb fg, Rgb bg);
    // Vertical bar from the bottom of r, 1/8-cell resolution.
    void columnBar(const Rect& r, double fraction, Rgb fg, Rgb bg);

private:
    Rect visible(const Rect& local) const;  // local r cut to the drawable cells
    Surface& surface_;
    Rect area_;  // absolute origin and size (local (0,0) = area_.x, area_.y)
    Rect clip_;  // absolute: drawing allowed here (area within the parents)
};

// ------------------------------------------------------------- DotCanvas --

// Braille plotting canvas: dotWidth() = 2 x columns, dotHeight() = 4 x rows.
// Each cell has one color (the last dot drawn in it).  paint() writes only
// the cells that have dots, keeping the background below.
class DotCanvas {
public:
    DotCanvas(int columns = 0, int rows = 0);
    void resize(int columns, int rows);
    void clear();

    int columns() const { return columns_; }
    int rows() const { return rows_; }
    int dotWidth() const { return columns_ * 2; }
    int dotHeight() const { return rows_ * 4; }

    void set(int x, int y, Rgb color);
    void unset(int x, int y);
    bool get(int x, int y) const;
    void line(int x0, int y0, int x1, int y1, Rgb color);
    // Every dot of column x between y0 and y1 (inclusive).
    void column(int x, int y0, int y1, Rgb color);

    void paint(Painter& painter, int x = 0, int y = 0, std::uint8_t attrs = Plain) const;

private:
    int columns_, rows_;
    std::vector<std::uint8_t> bits_;  // braille bit pattern per cell
    std::vector<Rgb> colors_;
};

// ---------------------------------------------------------- renderLines --

// A Surface as plain lines of text, for printing to a pipe, a file or a
// terminal without taking it over: one line per row ending in "\n", colours
// and attributes as escape codes (only when they change, reset at each line's
// end) unless `colors` is false (then characters only).  Display is for live
// full-screen output; this is for printing a finished picture.
//
//     gfx::ui::Surface s(60, 12);
//     gfx::ui::Painter p(s);
//     p.box(p.bounds(), gfx::hex(0xffb000), gfx::ui::Border::Rounded, " Report ");
//     std::cout << gfx::ui::renderLines(s);
std::string renderLines(const Surface& surface, ColorMode mode = ColorMode::TrueColor, bool colors = true);

// --------------------------------------------------------------- Display --

class Display {
public:
    explicit Display(ColorMode mode = ColorMode::TrueColor);

    void setColorMode(ColorMode mode);
    ColorMode colorMode() const { return mode_; }

    // Appends what updates the terminal (from row 1, column 1) to show
    // `surface`: the changed cells only (everything on the first call, after
    // a size change, or after invalidate()), wrapped in synchronized output.
    void render(const Surface& surface, std::string& out);
    // Forget what the terminal shows (after it was cleared or overwritten).
    void invalidate();
    // Where the surface's top-left cell goes on the terminal (0-based column,
    // row; default 0, 0): a picture placed inside another program's screen.
    // A change redraws everything.
    void setOrigin(int x, int y);
    // Wrap each render() in synchronized output (?2026h ... ?2026l, default
    // true); false for a program that wraps its whole frame itself.
    void setSynchronized(bool on) { synchronized_ = on; }

    // Cursor after the frame: hidden (default) or shown at (x, y), 0-based
    // (text input fields).
    void hideCursor() { cursorVisible_ = false; }
    void showCursor(int x, int y) {
        cursorVisible_ = true;
        cursorX_ = x;
        cursorY_ = y;
    }

private:
    ColorMode mode_;
    int width_, height_;
    std::vector<Cell> shown_;
    std::vector<bool> valid_;
    bool cursorVisible_;
    int cursorX_, cursorY_;
    int originX_, originY_;
    bool synchronized_;
};

// ---------------------------------------------------------------- layout --

// A width or height in cells (preferred sizes, measurements).
struct Extent {
    int width, height;
};
inline Extent extent(int width, int height) {
    Extent e = {width, height};
    return e;
}

// A size along one axis, for split*() and for layouts (layout.h):
//   fixed(n)     n cells
//   percent(p)   p % of the space
//   flex(share)  a share of what is left after the others (default 1)
//   fit()        the widget's own preferred size (Widget::preferredSize;
//                layouts only: split*() treats it as flex)
// Any of them can be limited: fit().atLeast(3), flex().atMost(40).
struct Size {
    enum Kind { Fixed, Percent, Flex, Fit } kind;
    double value;
    int min, max;  // cells; 0 = no limit
    Size atLeast(int cells) const {
        Size s = *this;
        s.min = cells;
        return s;
    }
    Size atMost(int cells) const {
        Size s = *this;
        s.max = cells;
        return s;
    }
};
inline Size fixed(int cells) {
    Size s = {Size::Fixed, static_cast<double>(cells), 0, 0};
    return s;
}
inline Size percent(double pct) {
    Size s = {Size::Percent, pct, 0, 0};
    return s;
}
inline Size flex(double share = 1) {
    Size s = {Size::Flex, share, 0, 0};
    return s;
}
inline Size fit() {
    Size s = {Size::Fit, 0, 0, 0};
    return s;
}

// Splits r top to bottom (rows) or left to right (columns), with `gap`
// cells between the parts.  Always returns sizes.size() rectangles that
// exactly cover r (minus gaps); parts that don't fit get width/height 0.
std::vector<Rect> splitRows(const Rect& r, const std::vector<Size>& sizes, int gap = 0);
std::vector<Rect> splitColumns(const Rect& r, const std::vector<Size>& sizes, int gap = 0);
// r centered in `outer` (clipped).
Rect centered(const Rect& outer, int width, int height);

}  // namespace ui
}  // namespace gfx

#endif
