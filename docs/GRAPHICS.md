# Graphicx graphics guide

This guide covers the picture side of Graphicx: making pictures, drawing on
them, showing them in a terminal, animating them, and loading or saving them
as files. It starts with five lines of code and ends with techniques for
games, video and custom effects. Every snippet uses the real API in
`include/graphicx/`, and every topic links to a complete example program in
`examples/gfx-*.cpp`.

If you are new, read sections 1 to 4 and run the examples as you go. If you
already know the basics, use the contents to jump to the topic you need.

- [1. Five-minute start](#1-five-minute-start)
- [2. How it fits together](#2-how-it-fits-together)
- [3. Pictures: `gfx::Image` and `gfx::Rgb`](#3-pictures-gfximage-and-gfxrgb)
- [4. Colors](#4-colors)
- [5. Drawing with `gfx::Canvas`](#5-drawing-with-gfxcanvas)
- [6. Text and fonts](#6-text-and-fonts)
- [7. Colormaps](#7-colormaps)
- [8. Showing a picture: `gfx::render` and `gfx::Options`](#8-showing-a-picture-gfxrender-and-gfxoptions)
- [9. Pixel modes: half blocks, quadrants, braille, ASCII](#9-pixel-modes-half-blocks-quadrants-braille-ascii)
- [10. Animation with `gfx::Screen`](#10-animation-with-gfxscreen)
- [11. Pictures inside interfaces: `Painter::image` and `DotCanvas`](#11-pictures-inside-interfaces-painterimage-and-dotcanvas)
- [12. Loading and saving files](#12-loading-and-saving-files)
- [13. Palettes and 256-color terminals](#13-palettes-and-256-color-terminals)
- [14. Performance](#14-performance)
- [15. Going further (advanced recipes)](#15-going-further-advanced-recipes)
- [16. Gotchas](#16-gotchas)
- [17. Example programs](#17-example-programs)

---

## 1. Five-minute start

```cpp
#include <iostream>
#include "graphicx/canvas.h"

int main() {
    gfx::Image picture(64, 32);                                       // 64 x 32 black pixels
    gfx::Canvas canvas(picture);                                      // a pen for that picture
    canvas.gradient(gfx::rect(0, 0, 64, 32), gfx::Colormap::Turbo);   // rainbow background
    canvas.fillCircle(32, 16, 12, gfx::hex(0xffffff));                // white disc
    std::cout << gfx::render(picture);                                // picture -> terminal text
}
```

Build and run it:

```sh
make lib
c++ -std=c++11 -Iinclude hello.cpp build/libgraphicx.a -o hello && ./hello
```

You can also run `make examples && ./bin/example-gfx-hello-picture`.

What happened:

1. `gfx::Image` stores the pixels.
2. `gfx::Canvas` draws shapes, lines, text and other images onto it.
3. `gfx::render()` turns the picture into ordinary text with color codes.
   You can print that text, pipe it, save it to a file and `cat` it later.

## 2. How it fits together

```
                 +-------------------+
  loadImage() -> |    gfx::Image     | <- Canvas draws here (shapes, text, images)
  fromRgb24() -> |  (RGB pixels)     | <- or you write pixels directly (row(), set())
                 +-------------------+
                    |        |        \
          render()  |  Screen::draw()  \  ui::Painter::image()
                    v        v          v
            whole picture  changed     a rectangle of cells in a text interface
            as text        cells only  (half blocks / quadrants / braille / ASCII)
            (print, pipe)  (animation) (ui::Surface -> ui::Display)
                                          |
                    savePng() <- the same Image can also be written to a file
```

| Header | What it gives you |
|---|---|
| `graphicx/graphicx.h` | `Rgb`, `Image`, `Options`, `render`, `Screen`, `fit`, palette helpers |
| `graphicx/color.h` | `hex`, `hsv`, `lerp`, `blend`, `scale`, colormaps, themes |
| `graphicx/canvas.h` | `Canvas`, `Point`, `Rect`, fonts, `Align` (includes the two above) |
| `graphicx/image_io.h` | `loadImage`, `loadImageFromMemory` (JPEG, PNG, BMP, GIF, ...) |
| `graphicx/png.h` | `savePng`, `encodePng` |
| `graphicx/terminal.h` | `terminal::size`, `terminal::Session` (full screen, keys, mouse) |
| `graphicx/ui.h` | `ui::Surface`, `ui::Painter` (incl. `image`), `ui::DotCanvas`, `ui::Display` |

Everything lives in namespace `gfx`. Link with `build/libgraphicx.a`.

**Cells and pixels.** A terminal character cell is about twice as tall as it
is wide. Graphicx therefore treats one cell as 1 pixel wide and 2 pixels tall
by default. It draws the upper half block `▀` with a foreground color for the
top pixel and a background color for the bottom one. So an 80 × 24 terminal
shows 80 × 48 pixels, and those pixels are square, which keeps circles round.
Section 9 describes the denser modes.

## 3. Pictures: `gfx::Image` and `gfx::Rgb`

```cpp
gfx::Rgb orange = gfx::rgb(255, 128, 0);        // 8 bits per channel
gfx::Image img(320, 200);                       // black
gfx::Image sky(320, 200, gfx::hex(0x2060c0));   // filled with a color

img.set(10, 20, orange);                        // one pixel (no range check!)
gfx::Rgb c = img.get(10, 20);
int w = img.width(), h = img.height();
bool nothing = img.empty();
```

To fill a whole picture, write pixels a row at a time. This is the fastest
way, and every effect in the examples uses it:

```cpp
for (int y = 0; y < img.height(); ++y) {
    gfx::Rgb* row = img.row(y);
    for (int x = 0; x < img.width(); ++x)
        row[x] = gfx::rgb(static_cast<std::uint8_t>(x), static_cast<std::uint8_t>(y), 128);
}
```

- **Value type.** An `Image` copies, returns and stores in containers like a
  `std::string`. A copy duplicates the pixels.
- **`resize(w, h)`** changes the size. The old contents become undefined, but
  the memory is reused when possible. Call `frame.resize(...)` once per frame
  of an animation, then redraw everything.
- **Raw memory.** Three factory functions build an `Image` from raw pixel
  data. Use them for video decoders, emulators and cameras:

```cpp
gfx::Image a = gfx::Image::fromRgb24(bytes, w, h);        // R,G,B bytes; stride 0 = w*3
gfx::Image b = gfx::Image::fromRgba32(bytes, w, h, stride); // alpha ignored
gfx::Image c = gfx::Image::fromRgb555(words, w, h);       // 15-bit Game Boy Color / GBA
```

`get` and `set` do not check their coordinates. `Canvas` does: it clips every
drawing call. Use `Canvas::pixel` and `Canvas::get` when a coordinate might
fall outside the picture. Outside the picture, `Canvas::get` returns black.

## 4. Colors

```cpp
#include "graphicx/color.h"

gfx::Rgb a = gfx::hex(0xffb000);              // 0xRRGGBB, the easiest way to write a color
gfx::Rgb b = gfx::hsv(200, 0.8, 1.0);         // hue 0..360, saturation 0..1, value 0..1
gfx::Rgb m = gfx::lerp(a, b, 0.25);           // 25% of the way from a to b
gfx::Rgb o = gfx::blend(bottom, top, 0.6);    // top over bottom at 60% opacity
gfx::Rgb d = gfx::scale(a, 0.5);              // half as bright (clamped)
bool same = (a == b);                         // == and != are defined
int luma = gfx::brightness(a);                // perceived brightness 0..255 (Rec. 601)
gfx::Rgb punchier = gfx::adjustContrast(a, 0.2);     // +20% contrast
gfx::Rgb lighter  = gfx::adjustBrightness(a, 0.1);   // +10% brightness
```

There is no HSL helper. Use `hsv()` for hue-based colors. Rainbows, for
example, are `hsv(i * 360.0 / n, 0.8, 1.0)`.

**Themes** are named color sets for interfaces. You can also use them as
ready-made palettes in pictures:

```cpp
gfx::Theme t = gfx::theme("cyan");   // amber, orange, lime, green, cyan, vfd, blue, violet, rose, mono, light
canvas.clear(t.background);
canvas.text(4, 4, "OK", t.good);
std::vector<std::string> all = gfx::themeNames();
```

A `Theme` has these fields: `background`, `panel`, `text`, `dim`, `accent`,
`accentText`, `border`, `focus`, `good`, `warn`, `bad`, and a matching
`colormap`.

## 5. Drawing with `gfx::Canvas`

```cpp
gfx::Image img(160, 96);
gfx::Canvas c(img);          // keeps a reference: the Image must outlive the Canvas
c.clear(gfx::hex(0x101018)); // fills the clip rectangle (the whole image by default)
```

Coordinates are pixels. (0, 0) is the top-left corner and y grows downward.
Every call is **clipped** to the image and to an optional clip rectangle, so
you never need bounds checks.

`gfx::rect(x, y, w, h)` and `gfx::point(x, y)` build the geometry types.
`Rect` has `right()` and `bottom()` (one past the last pixel), plus `empty()`
and `contains(x, y)`. `gfx::intersect(a, b)` and `gfx::inset(r, by)` are free
functions.

### Points and lines

```cpp
c.pixel(5, 5, gfx::hex(0xffffff));
c.pixel(6, 5, gfx::hex(0xffffff), 0.3);           // blended at 30% opacity
gfx::Rgb under = c.get(6, 5);                     // black outside the image
c.hline(0, 159, 50, color);                       // x0, x1, y (inclusive)
c.vline(80, 0, 95, color);                        // x, y0, y1
c.line(0, 0, 159, 95, color);                     // Bresenham: crisp, 1 px
c.lineAA(0.5, 95.0, 159.0, 0.25, color);          // anti-aliased (Wu), sub-pixel ends
c.thickLine(10, 10, 150, 30, 3.0, color);         // 3 px wide, round ends, smooth edges
c.dashedLine(0, 60, 159, 60, color);              // 4 on, 3 off by default
c.dashedLine(0, 64, 159, 64, color, 1, 2);        // dotted
std::vector<gfx::Point> pts = {gfx::point(0, 0), gfx::point(40, 30), gfx::point(80, 10)};
c.polyline(pts, color);                           // joined segments
c.polyline(pts, color, true);                     // ...anti-aliased
```

Use `line` for pixel art and for grids that must stay sharp. Use `lineAA` or
`thickLine` for anything diagonal that should look smooth: graphs, clock
hands, star streaks.

### Shapes

```cpp
c.rect(gfx::rect(10, 10, 40, 20), color);                 // outline
c.fillRect(gfx::rect(10, 10, 40, 20), color);             // solid
c.fillRect(gfx::rect(10, 10, 40, 20), color, 0.5);        // see-through (50%)
c.roundRect(gfx::rect(60, 10, 40, 20), 5, color);         // corner radius 5
c.fillRoundRect(gfx::rect(60, 10, 40, 20), 5, color);
c.circle(30, 60, 12, color);                              // midpoint circle
c.fillCircle(30, 60, 12, color);
c.circleAA(80.5, 60.5, 12.3, color);                      // smooth outline, sub-pixel centre
c.ellipse(120, 60, 20, 10, color);                        // centre, x radius, y radius
c.fillEllipse(120, 60, 20, 10, color);
c.triangle(gfx::point(0, 90), gfx::point(20, 60), gfx::point(40, 90), color);
c.fillTriangle(gfx::point(0, 90), gfx::point(20, 60), gfx::point(40, 90), color);
c.polygon(pts, color);                                    // closed outline
c.fillPolygon(pts, color);                                // even-odd rule (stars work)
```

**Arcs and pies** use degrees. 0 is 3 o'clock, and angles increase
**counter-clockwise**, as in mathematics, with y pointing up. Both draw from
`startDeg` to `endDeg`, going counter-clockwise:

```cpp
c.arc(80, 48, 30, 0, 90, color);      // the top-right quarter of a circle (1 px, smooth)
c.pie(80, 48, 30, 90, 360, color);    // a "Pac-Man" with its mouth to the upper right
```

To find a point on a circle in the same convention, use
`x = cx + r*cos(a)` and `y = cy - r*sin(a)`. Note the minus sign. For a gauge
that sweeps clockwise from bottom-left to bottom-right, map a value v in 0..1
to the angle `225 - 270 * v`. See `examples/gfx-gauge-canvas.cpp`. For a thick
colored ring, draw `pie` slices and then hollow out the middle with
`fillCircle`.

### Fills

```cpp
c.gradient(gfx::rect(0, 0, 160, 96), gfx::hex(0x102040), gfx::hex(0x000000), true); // vertical
c.gradient(gfx::rect(0, 90, 160, 6), gfx::hex(0x000000), gfx::hex(0xffb000));       // horizontal
c.gradient(gfx::rect(0, 0, 160, 8), gfx::Colormap::Inferno);                        // a colormap bar
```

### Other images

```cpp
c.drawImage(sprite, 10, 20);                              // 1:1 copy (fast, row by row)
c.drawImage(sprite, 10, 20, 0.4);                         // blended at 40%
c.drawImage(photo, gfx::rect(0, 0, 80, 60));              // scaled, bilinear (smooth)
c.drawImage(pixelArt, gfx::rect(0, 0, 64, 64), false);    // scaled, nearest (crisp)
c.drawSprite(sprite, x, y, gfx::rgb(255, 0, 255));        // skip magenta pixels (transparency)
```

`drawSprite` uses a single "transparent" color key. Pick a color your art
never uses; magenta is the convention. To draw a sprite that is both keyed
and half-transparent, loop over its pixels and call `pixel(x, y, color, alpha)`
for the ones that are not the key color, as `examples/gfx-sprite.cpp` does.

### Clipping and scrolling

```cpp
c.setClip(gfx::rect(10, 10, 60, 40));   // everything below stays inside this rectangle
c.fillCircle(10, 10, 30, color);        // only the quarter inside is drawn
c.resetClip();                          // whole image again
gfx::Rect current = c.clip();

c.scroll(gfx::rect(0, 32, 160, 64), 0, 1, gfx::hex(0)); // move contents down 1 px, fill the gap
```

Clipping is how you divide a picture into tiles, panels or viewports without
drawing outside them (`examples/gfx-shapes.cpp`). `scroll` moves existing
pixels instead of redrawing them. Use it for waterfalls, oscilloscopes and
side-scrollers (`examples/gfx-waterfall.cpp`).

## 6. Text and fonts

There are two built-in bitmap fonts:

| Font | Glyph / box | Characters |
|---|---|---|
| `gfx::Font::Font5x7` (default) | 5×7 in a 6×8 box | all printable ASCII |
| `gfx::Font::Font3x5` | 3×5 in a 4×6 box | digits, capitals, punctuation; lower case is drawn as capitals |

```cpp
int x = c.text(2, 2, "Score: ", gfx::hex(0xffb000));        // returns the x after the text
c.text(x, 2, "1200", gfx::hex(0xffffff));                    // ...so you can continue the line
c.text(2, 12, "BIG", color, gfx::Font::Font5x7, 3);          // scale 3: every font pixel is 3x3
c.text(2, 40, "SMALL 3X5", color, gfx::Font::Font3x5);

// Inside a box: aligned horizontally, centred vertically, clipped to the box.
c.text(gfx::rect(0, 50, 160, 12), "centred", color, gfx::Align::Center);
c.text(gfx::inset(box, 2), "right, 2 px padding", color, gfx::Align::Right);

int w = gfx::textWidth("ONLINE", gfx::Font::Font3x5);   // pixels, without trailing spacing
int h = gfx::textHeight(gfx::Font::Font3x5);            // 5 (x scale)
```

The coordinates are the top-left corner of the text. Characters outside
printable ASCII are drawn as `?`; the fonts are ASCII only.

There are no effects built in, but they are easy to make by drawing the text
more than once:

- **Shadow:** draw the text in black, offset by (+1, +1), then draw it
  normally.
- **Outline:** draw it in black at the 8 neighbouring offsets, then draw it
  normally.
- **Badge:** measure the text with `textWidth`, call `fillRoundRect`, then
  draw the text centred in that rectangle.

See `examples/gfx-text.cpp`.

These fonts draw text *into a picture*. To draw text in a terminal
interface with real characters, which are sharper and selectable, use
`gfx::ui::Painter::text` (section 11).

## 7. Colormaps

A colormap turns a number `t` from 0 to 1 into a color. It is the standard
way to show intensity: heat maps, spectra, waterfalls, height maps, fractals.

| Map | Look | Good for |
|---|---|---|
| `Classic` | black, blue, cyan, yellow, red, white | radio (SDR) waterfalls |
| `Turbo` | an improved rainbow | general data, maximum contrast |
| `Inferno` | black, purple, orange, yellow | perceptually uniform, print-safe |
| `Viridis` | purple, teal, yellow | perceptually uniform, colour-blind safe |
| `Ice` | black, deep blue, cyan, white | cold or calm data |
| `Grey` | black to white | neutral |
| `Amber`, `Green` | black, phosphor color, white | retro monochrome screens |
| `Hot` | black, red, yellow, white | temperature |

```cpp
gfx::Rgb c = gfx::colormap(gfx::Colormap::Viridis, 0.7);
std::vector<gfx::Rgb> table = gfx::colormapTable(gfx::Colormap::Turbo); // 256 entries
row[x] = table[static_cast<size_t>(v * 255)];                           // inner loops: one lookup

for (gfx::Colormap m : gfx::allColormaps()) std::cout << gfx::colormapName(m) << "\n";
gfx::Colormap m;
if (gfx::parseColormap("inferno", m)) { /* ... */ }                      // from a command line
```

Run `./bin/example-gfx-colormaps` to see all of them, or
`./bin/example-gfx-colormaps viridis` to see one as a heat map.

**Palette cycling.** Shift `t` over time and wrap it with
`t - floor(t)` to make the colors flow. For a mirrored map without a hard
edge, use `t < 0.5 ? 2t : 2 - 2t`. `examples/gfx-plasma.cpp` does both.

## 8. Showing a picture: `gfx::render` and `gfx::Options`

```cpp
std::string text = gfx::render(img);            // default options
std::string text2 = gfx::render(img, options);
```

`render` returns complete lines: color codes and characters, each line
ending with a color reset and `\n`. It never moves the cursor, so the result
is safe to print anywhere, pipe, save and `cat`. `Style::Ascii` output
contains no escape codes at all.

| `gfx::Options` field | Default | Meaning |
|---|---|---|
| `style` | `Style::Blocks` | `Blocks` (▀, two colors, best), `AsciiColor` (colored characters), `Ascii` (plain text) |
| `colorMode` | `ColorMode::Palette256` | `Palette256` (works everywhere) or `TrueColor` (exact) |
| `filter` | `Filter::Box` | `Box` averages pixels (photos, smooth art); `Nearest` keeps hard pixels (pixel art) |
| `columns`, `rows` | 0, 0 | size in cells. Both 0: 1 column per pixel and height/2 rows. One set: the other follows the aspect ratio. Both set: exact (stretches) |
| `ramp` | `" .:-=+*#%@"` | ASCII styles: characters from empty to dense |
| `invert` | `false` | ASCII styles on a light background |
| `contrast` | 0 | -1..+inf, e.g. 0.2 = +20% |
| `brightness` | 0 | -1..1, applied after contrast |

**Choosing the size.**

- **Draw at the output size.** This gives the crispest result: an image
  `columns` pixels wide prints 1:1. Most examples do this.
- **Draw big, show small.** Set `columns` (for example 80) and the box filter
  averages the pixels, so thin lines fade instead of vanishing. This is good
  for previews of a large PNG (`examples/gfx-chart-image.cpp`).
- **Fill the terminal while keeping the proportions:**

```cpp
#include "graphicx/terminal.h"
gfx::terminal::Size t = gfx::terminal::size();      // 80 x 24 when stdout is not a terminal
gfx::Options o;
gfx::fit(img.width(), img.height(), t.columns, t.rows - 1, o.columns, o.rows);
std::cout << gfx::render(img, o);
```

`gfx::gridSize(w, h, options, columns, rows)` tells you, before rendering,
how many cells `render` will use.

**Helpers for command lines:**

- `gfx::parseStyle("ascii-color", options.style)` accepts `"blocks"`,
  `"ascii-color"` or `"ascii"`, and `gfx::styleName(style)` converts back.
- `gfx::parsePercent("-10%", options.brightness)` turns `"10%"`, `"-10%"` or
  `"10"` into 0.10 or -0.10.

`examples/gfx-image-file.cpp` exposes every option on the command line.

**Choosing a color mode for printed output.** Terminals that support 24-bit
color usually set `COLORTERM=truecolor` (or `24bit`). Several examples check
for it:

```cpp
const char* ct = std::getenv("COLORTERM");
if (ct && (std::strcmp(ct, "truecolor") == 0 || std::strcmp(ct, "24bit") == 0))
    options.colorMode = gfx::ColorMode::TrueColor;
```

## 9. Pixel modes: half blocks, quadrants, braille, ASCII

`gfx::render` and `gfx::Screen` always use 1×2 pixels per cell. The interface
layer can pack more pixels into each cell with `gfx::ui::Painter::image`:

| `gfx::ui::PixelMode` | Pixels per cell | Colors per cell | Use it for |
|---|---|---|---|
| `HalfBlocks` `▀` | 1 × 2 | 2, exact for both pixels | photos, video, anything colorful (default, best color) |
| `Quadrants` `▚` | 2 × 2 | 2 (pixels are split into a light and a dark group) | sharper shapes and edges, icons, maps |
| `Braille` `⣿` | 2 × 4 | 2 (dots vs. background) | the finest detail: line art, plots, text-like pictures |
| `Ascii` `@` | 1 × 2 | 1 colored character | when block and braille glyphs are unavailable |

```cpp
#include "graphicx/ui.h"
int across, down;
gfx::ui::pixelsPerCell(gfx::ui::PixelMode::Braille, across, down);  // 2, 4

gfx::ui::Surface surface(40, 12);
gfx::ui::Painter p(surface);
p.image(p.bounds(), img, gfx::ui::PixelMode::Quadrants, gfx::Filter::Box);
```

**Rule of thumb.** More pixels per cell means finer shapes but cruder color,
because a cell can still show only two colors. Use half blocks for anything
photographic and braille for anything made of lines. Quadrants sit in
between. Run `./bin/example-gfx-pixel-modes` to compare all four on the same
picture.

`Painter::image` stretches the picture to the rectangle you give it. To keep
the proportions, compute the rectangle with `gfx::fit`; quadrants and half
blocks have the same cell shape:

```cpp
int cols, rows;
gfx::fit(photo.width(), photo.height(), 30, 14, cols, rows);
p.image(gfx::ui::centered(gfx::rect(1, 1, 30, 14), cols, rows), photo, gfx::ui::PixelMode::Quadrants);
```

## 10. Animation with `gfx::Screen`

`gfx::Screen` draws a sequence of pictures at a fixed place on the terminal.
It remembers what every cell shows and sends **only the cells that changed**.
Together with `gfx::terminal::Session`, which provides full-screen mode and
keys without Enter, and restores the terminal on exit, it is the base of
every animation:

```cpp
#include <chrono>
#include "graphicx/canvas.h"
#include "graphicx/terminal.h"

int main() {
    namespace term = gfx::terminal;
    using Clock = std::chrono::steady_clock;

    term::Session session;                 // alternate screen, hidden cursor, raw keys
    gfx::Screen screen;                    // default Options: Blocks, 256 colors
    gfx::Image frame;
    std::string out;                       // reused: no allocation per frame
    Clock::time_point deadline = Clock::now();

    for (int tick = 0;; ++tick) {
        if (term::Session::resized()) {    // terminal changed size
            session.write("\x1b[0m\x1b[2J"); // clear what is there
            screen.invalidate();           // repaint every cell next time
        }
        term::Size size = term::size();
        frame.resize(size.columns, size.rows * 2);   // 1 x 2 pixels per cell: fill the terminal

        gfx::Canvas c(frame);              // draw the whole frame
        c.clear(gfx::hex(0x000010));
        c.fillCircle(tick % frame.width(), frame.height() / 2, 6, gfx::hex(0xffb000));

        out.clear();
        screen.draw(frame, out);           // only what changed since the last frame
        session.write(out);

        // Frame pacing: wait until the next deadline, reacting to keys at once.
        deadline += std::chrono::milliseconds(33);   // ~30 fps
        if (deadline < Clock::now()) deadline = Clock::now();
        for (;;) {
            int ms = static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(
                         deadline - Clock::now()).count());
            int key = session.readKey(ms > 0 ? ms : 0);
            if (term::Session::interrupted() || key == 'q' || key == term::KeyEscape) return 0;
            if (key == term::KeyNone) break;          // timeout: next frame
            // handle other keys here: term::KeyUp, ' ', 'c', ...
        }
    }
}   // ~Session restores the normal screen, cursor and keyboard, even after Ctrl+C
```

### Details worth knowing

- **Ctrl+C** does not kill the program. It sets
  `gfx::terminal::Session::interrupted()`, so your loop can exit and the
  `Session` destructor can restore the terminal. Always check it.
- **Frame timing.** Use a deadline that advances by a fixed step, as above,
  not a fixed `sleep`. The rate then stays steady however long a frame takes
  to draw. If you fall behind, reset the deadline instead of trying to catch
  up.
- **Redraw on demand.** A viewer does not need 30 fps. Wait with
  `readKey(200)` and redraw only after a key or a resize
  (`examples/gfx-mandelbrot.cpp`). A clock needs about 10 fps
  (`examples/gfx-clock.cpp`).
- **Double buffering.** The `Image` is your back buffer, and `Screen`
  remembers the front buffer. Nothing appears until you write the
  `draw()` output. Each frame is also wrapped in synchronized output
  (`CSI ?2026h … CSI ?2026l`), so terminals that support it show the whole
  frame at once. Call `setSynchronized(false)` only if you wrap a larger
  frame yourself.
- **Persistent layers.** Keep expensive scenery in its own `Image`, built
  once per size. Start every frame with `c.drawImage(background, 0, 0)`, a
  fast row copy, then draw the moving parts (`examples/gfx-sprite.cpp`).
- **Text next to the picture.** Make the picture smaller than the terminal,
  for example `rows - 1` rows, then write your status line after the frame
  with a cursor move such as `"\x1b[<row>;1H"`. If you write text *over* the
  picture, call `screen.invalidateCells(row, col, rows, cols)` so those cells
  are repainted next time (`examples/gfx-plasma.cpp`).
- **Position.** `screen.setOrigin(row, column)` (1-based) puts the picture
  anywhere on the screen. Changing the origin repaints everything.
- **Changing options.** `screen.setOptions(o)` switches the style or color
  mode live; the next frame repaints everything. When you switch to an ASCII
  style, also clear the screen, as `examples/animation.cpp` does.
- **Where the bytes go.** `Screen` never touches the terminal. It only
  returns bytes. Write them to stdout, a socket, or a file that can be
  replayed with `cat` later.

## 11. Pictures inside interfaces: `Painter::image` and `DotCanvas`

The interface layer (`graphicx/ui.h`) works with **cells**, not pixels:

- A `ui::Surface` is a grid of cells. Each cell has a character, a foreground,
  a background and attributes.
- A `ui::Painter` draws on a clipped rectangle of a surface, using local
  coordinates.
- A `ui::Display` sends only the changed cells to the terminal.

Pictures appear in an interface in two ways.

**1. `Painter::image`** places any `gfx::Image` into a rectangle of cells, in
any pixel mode (section 9):

```cpp
gfx::ui::Surface surface(78, 22);
gfx::ui::Painter root(surface);
root.panel(root.bounds(), border, panelBg, gfx::ui::Border::Rounded, " Report ");
gfx::ui::Painter left = root.sub(gfx::rect(2, 1, 32, 18));   // local coordinates inside
left.image(gfx::rect(1, 1, 30, 14), photo, gfx::ui::PixelMode::Quadrants);
```

**2. `ui::DotCanvas`** is a braille "pixel" canvas: 2 × 4 dots per cell, with
crisp dots for plots and simulations:

```cpp
gfx::ui::DotCanvas plot(38, 10);                 // 38 x 10 cells = 76 x 40 dots
plot.set(x, y, color);                           // one dot
plot.unset(x, y);
bool on = plot.get(x, y);
plot.line(x0, y0, x1, y1, color);                // Bresenham in dots
plot.column(x, y0, y1, color);                   // a vertical run (bar charts, spectra)
plot.clear();
plot.paint(painter, 1, 1);                       // draw at cell (1, 1) of this painter
```

`paint` writes only the cells that contain dots, and keeps their background.
Fill the area first, then paint the dots over it. A braille cell has **one
foreground color for its 8 dots**: the last dot drawn in the cell decides.
Shapes are per dot, colors are per cell.

**Showing a Surface.** Full-screen programs use `ui::Display`:

```cpp
gfx::ui::Display display(gfx::ColorMode::Palette256);   // default TrueColor
std::string out;
display.render(surface, out);   // changed cells only, cursor positioned from row 1, column 1
session.write(out);
```

To *print* a surface once, for example in a pipe, loop over `surface.at(x, y)`
and write each cell's colors and character (`gfx::ui::appendUtf8`).
`examples/gfx-pixel-modes.cpp` and `examples/gfx-picture-panel.cpp` include a
15-line `printSurface()` that does this.

Use `gfx::Screen` when the whole screen is a picture (games, video, demos).
Use `Surface`, `Painter` and `Display` when pictures are part of an interface
with text, frames and widgets. The two should not draw on the same screen
area at the same time.

## 12. Loading and saving files

```cpp
#include "graphicx/image_io.h"
try {
    gfx::Image photo = gfx::loadImage("photo.jpg");                     // JPEG PNG BMP GIF TGA PSD HDR PIC PNM
    gfx::Image logo  = gfx::loadImage("logo.png", gfx::hex(0xffffff));  // transparency blended on white
    gfx::Image mem   = gfx::loadImageFromMemory(bytes, size);            // already in memory
} catch (const gfx::ImageError& e) {
    std::cerr << e.what() << "\n";                                       // e.g. "photo.jpg: Unable to open file"
}
```

Loading uses the bundled stb_image decoder. GIF loads only the first frame.

```cpp
#include "graphicx/png.h"
std::string error;
if (!gfx::savePng("out.png", img, error)) std::cerr << error << "\n";   // false + message on failure
std::string bytes = gfx::encodePng(img);                                // the file's bytes, in memory
```

The PNG writer needs no zlib. It is lossless, and it writes images whose
pixels are all grey (r = g = b) as 8-bit greyscale, a third of the size. For
a larger PNG of a small picture, scale it first with nearest-neighbour
sampling so the pixels stay sharp:

```cpp
gfx::Image big(img.width() * 4, img.height() * 4);
gfx::Canvas(big).drawImage(img, gfx::rect(0, 0, big.width(), big.height()), false);
```

There are no dithering or resampling options beyond `Filter::Box` and
`Filter::Nearest` for display, and bilinear or nearest in
`Canvas::drawImage(src, rect, smooth)`.

## 13. Palettes and 256-color terminals

`ColorMode::Palette256` is the default because it works practically
everywhere: old terminals, `screen`, `tmux` without truecolor, and many SSH
setups. Every color is mapped to the nearest xterm palette entry:

- **16–231**: a 6×6×6 color cube, with entry `16 + 36r + 6g + b` and r, g, b
  in 0..5. The levels are 0, 95, 135, 175, 215, 255.
- **232–255**: a 24-step grey ramp.
- **0–15** are **never used**, because every terminal theme redefines them.

```cpp
gfx::Rgb shown = gfx::paletteColor(214);                   // what entry 214 looks like (#ffaf00)
int index = gfx::nearestPaletteIndex(gfx::hex(0xffb000));  // 214
```

`nearestPaletteIndex` is exact. It builds a lookup table of about 2 MB on
first use, which takes about 0.2 s, so it is fast afterwards.

**Designing for 256 colors:**

- **Gradients become bands.** Dark, low-saturation gradients are the worst:
  a navy-to-purple sky may jump between grey and blue entries. Prefer colors
  close to the cube levels, for example `0x00005f` to `0x5f00af`, or accept
  the bands. Compare the two modes with `./bin/example-gfx-palette`.
- **Switch modes.** Offer TrueColor as an option, or detect it with
  `COLORTERM` (section 8).
- **Avoid near-identical colors.** Two colors closer than the palette step
  may become the same entry.

## 14. Performance

- **Write pixels by rows.** `img.row(y)[x] = ...` in tight loops. Avoid
  `std::function` and virtual calls per pixel.
- **Precompute.** Use `colormapTable()` instead of `colormap()` per pixel,
  and sine tables for effects if needed.
- **Reuse buffers.** Keep one `Image` per layer and call `resize()`, which
  keeps the memory. Keep one `std::string out` and use
  `screen.draw(frame, out)` after `out.clear()`.
- **Send less.** `Screen` and `Display` send only changed cells, so a mostly
  still picture costs almost nothing. These cases cost the most:
  - full-screen color effects (plasma): every cell changes every frame
  - scrolling (waterfalls): everything moves, so everything is resent
  - noise or dithering that changes every frame

  For those, lower the frame rate, make the moving area smaller, or use fewer
  colors.
- **Palette256 vs TrueColor.** 256-color codes are shorter (`38;5;214` vs
  `38;2;255;176;0`). With 256 colors, small color changes often map to the
  same entry, which means *no* change to send. Over SSH or slow links, prefer
  256 colors and 15–30 fps.
- **Measure.** Show `out.size()` per frame in a status line, as
  `examples/gfx-plasma.cpp` does. 30 fps × 100 KB per frame is 3 MB/s, which
  is too much for SSH.
- **Size.** An 80×24 terminal is only 80×48 pixels. Do not compute 4K
  pictures to show them that small. Compute at the output size, or downscale
  once.
- **Box vs Nearest.** `Filter::Box` averages every source pixel behind a
  cell. When the source is much larger than the output, that work grows with
  the source size, and `Nearest` is cheaper.

## 15. Going further (advanced recipes)

**Custom per-pixel effects.** `Canvas` covers shapes; everything else is a
loop over `row()`. A box blur, for example:

```cpp
gfx::Image blurred(src.width(), src.height());
for (int y = 0; y < src.height(); ++y)
    for (int x = 0; x < src.width(); ++x) {
        int r = 0, g = 0, b = 0, n = 0;
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx) {
                int sx = x + dx, sy = y + dy;
                if (sx < 0 || sy < 0 || sx >= src.width() || sy >= src.height()) continue;
                gfx::Rgb p = src.get(sx, sy);
                r += p.r; g += p.g; b += p.b; ++n;
            }
        blurred.set(x, y, gfx::rgb(static_cast<std::uint8_t>(r / n), static_cast<std::uint8_t>(g / n),
                                   static_cast<std::uint8_t>(b / n)));
    }
```

**Glow.** Draw the bright shapes into a separate `Image`, blur it, and blend
it over the scene with `Canvas::drawImage(glow, 0, 0, 0.6)`.

**Sprite sheets.** Load one PNG that contains all the frames. Cut a frame
with a small loop or with `Canvas(frameImg).drawImage(sheet, -fx, -fy)`
(clipping does the cutting). Then draw it with `drawSprite` and a key color.

**Sprites from code.** Describe pixel art as strings, one character per
pixel, and translate it with a `switch`. See `spriteFromText()` in
`examples/gfx-sprite.cpp`.

**Emulators and video.** Get frames as raw memory and wrap them with
`Image::fromRgb24`, `fromRgba32` or `fromRgb555`. Draw them with a `Screen`
whose `filter` is `Nearest` for pixel-exact output. `bin/gfx-play` and
`tools/gfx-play.cpp` show a full video player.

**Recording.** The output of `Screen::draw` is a self-contained update.
Start a file with `"\x1b[2J"`, append every frame's bytes to it, and `cat`
the file later to replay the animation.

**Offscreen reports.** Pictures do not have to reach a terminal. Draw charts
at 1600×1000, save them with `savePng`, and print a downscaled preview with
`Options::columns = 80` (`examples/gfx-chart-image.cpp`).

**Mixing layers.** Build a frame from several `Image`s. Draw the static
background once, sprites every frame, and a translucent HUD with
`fillRect(r, color, alpha)`, then send it with a single `Screen`. This is
cheaper and simpler than several Screens.

**3-D in a few lines.** For perspective projection, use
`sx = cx + x / z * f` and `sy = cy + y / z * f`. Draw from the old to the new
projected position with `lineAA` to get motion streaks
(`examples/gfx-starfield.cpp`).

## 16. Gotchas

- `Image::get` and `Image::set` do **not** check their coordinates. Use
  `Canvas::pixel` and `Canvas::get` near the edges.
- A `Canvas` holds a reference to its `Image`. Do not resize the image to a
  different size and keep using an old clip rectangle; create a new `Canvas`
  per frame (it costs nothing) or call `resetClip()`.
- Angles in `arc` and `pie` go **counter-clockwise** from 3 o'clock, with y
  up. Clock-like (clockwise from 12) math needs `x = cx + r*sin(a)` and
  `y = cy - r*cos(a)`.
- `render()` with both `columns` and `rows` set stretches the picture. Set
  only one of them, or use `fit()`.
- Cells are 1×2 pixels, so a picture for an 80×24 terminal should be 80×48
  pixels, not 80×24.
- `Font3x5` has no lower case and draws capitals instead. Both fonts are
  ASCII only.
- In a pipe, `gfx::terminal::size()` reports 80×24.
  `gfx::terminal::isTerminal()` tells you whether stdout is a terminal, so you
  can print once instead of animating (`examples/gfx-clock.cpp`).
- `ui::Display` positions the cursor absolutely. Do not use it for output
  meant to be piped.

## 17. Example programs

Build them all with `make examples`; each one becomes `bin/example-<name>`.
Every file starts with a description and how to run it, and is commented
step by step.

| Program | Level | Shows | Runs as |
|---|---|---|---|
| [`gfx-hello-picture`](../examples/gfx-hello-picture.cpp) | first steps | Image + Canvas + render in five lines | prints |
| [`gfx-shapes`](../examples/gfx-shapes.cpp) | first steps | every Canvas primitive in a 12-tile gallery, clipping, `--png` export | prints |
| [`gfx-text`](../examples/gfx-text.cpp) | first steps | both fonts, scales, alignment, measuring, shadow and outline | prints |
| [`gfx-colormaps`](../examples/gfx-colormaps.cpp) | first steps | every colormap with its name; heat map with `colormapTable` | prints |
| [`gfx-palette`](../examples/gfx-palette.cpp) | intermediate | the 256-color palette, truecolor vs 256, `nearestPaletteIndex`, brightness and contrast | prints |
| [`gfx-pixel-modes`](../examples/gfx-pixel-modes.cpp) | intermediate | one picture in half blocks, quadrants, braille and ASCII | prints |
| [`gfx-image-file`](../examples/gfx-image-file.cpp) | intermediate | loading files, `fit`, every `Options` field on the command line, saving a resized PNG | prints |
| [`gfx-gauge-canvas`](../examples/gfx-gauge-canvas.cpp) | intermediate | dial gauges: angles, pie bands, ticks, needle; layout by terminal width | prints |
| [`gfx-png-save`](../examples/gfx-png-save.cpp) | intermediate | composing a scene in layers, `savePng`, `encodePng`, reading back, greyscale PNG | prints + writes files |
| [`gfx-chart-image`](../examples/gfx-chart-image.cpp) | intermediate | a full bar and line chart as a 640×400 PNG plus a terminal preview | prints + writes a file |
| [`gfx-picture-panel`](../examples/gfx-picture-panel.cpp) | intermediate | pictures inside an interface: `Painter::image`, `DotCanvas`, bars, themes | prints |
| [`gfx-clock`](../examples/gfx-clock.cpp) | intermediate | analogue clock, polar coordinates, on-demand rate; prints once when piped | full screen |
| [`gfx-plasma`](../examples/gfx-plasma.cpp) | advanced | the standard animation loop: frame pacing, resize, status line, live option changes | full screen |
| [`gfx-starfield`](../examples/gfx-starfield.cpp) | advanced | 3-D projection, anti-aliased motion streaks | full screen |
| [`gfx-sprite`](../examples/gfx-sprite.cpp) | advanced | sprites from text, key-color transparency, blended pixels, cached background | full screen |
| [`gfx-mandelbrot`](../examples/gfx-mandelbrot.cpp) | advanced | interactive viewer: redraw on demand, smooth coloring, pan and zoom | full screen |
| [`gfx-life`](../examples/gfx-life.cpp) | advanced | Game of Life on a braille `DotCanvas` with `Surface` / `Display` | full screen |
| [`gfx-waterfall`](../examples/gfx-waterfall.cpp) | advanced | `Canvas::scroll`, persistent and redrawn areas, the cost of scrolling | full screen |

Older examples that also use the picture API are
[`hello`](../examples/hello.cpp) (the three render styles),
[`canvas`](../examples/canvas.cpp), [`animation`](../examples/animation.cpp)
and [`show-image`](../examples/show-image.cpp).

Full-screen programs quit with `q`, Esc or Ctrl+C, and always restore the
terminal.
