# Graphicx Reference

Every public type, function, field and method of every header in
`include/graphicx/`, grouped by header and then by class. Each entry gives
the signature and its meaning, with units and defaults. Classes have a short
usage snippet.

The headers themselves are the source of truth (every public member is
commented there). For a tutorial read [GUIDE.md](GUIDE.md); for how things
work inside, [ADVANCED.md](ADVANCED.md); for pictures and drawing,
[GRAPHICS.md](GRAPHICS.md); for recipes, [COOKBOOK.md](COOKBOOK.md).

Conventions used below:

- Namespaces: `gfx` (pictures, colours, geometry, themes), `gfx::terminal`
  (terminal and input), `gfx::ui` (cells, widgets, everything interface).
  Note that `Theme`, `Rgb`, `Rect`, `Point`, `Align`, `Font`, `Image`,
  `ColorMode`, `Filter`, `rect()`, `hex()` are in `gfx`, not `gfx::ui`.
- "Cells" are terminal character positions; "pixels" are `Image` pixels.
- Coordinates are 0-based, x to the right, y down, unless stated.
- "Chainable" setters return `*this`.
- Widgets: `bounds` is in screen cells; `draw()` receives a painter with
  local coordinates; `handle()` receives mouse coordinates local to
  `bounds`. These overrides are listed as "Widget overrides" without
  repeating that contract each time (see [Widget](#widget)).

## Contents

- [Headers at a glance](#headers-at-a-glance)
- [graphicx.h](#graphicxh): [Rgb](#rgb), [Image](#image), [Style, ColorMode, Filter](#style-colormode-filter), [Options](#options), [render functions](#render-functions), [Screen](#screen), [palette functions](#palette-functions)
- [color.h](#colorh): [colour functions](#colour-functions), [Colormap](#colormap), [Theme](#theme)
- [canvas.h](#canvash): [Point, Rect](#point-rect), [Font, Align, text measures](#font-align-text-measures), [Canvas](#canvas)
- [image_io.h](#image_ioh): [ImageError, loadImage](#imageerror-loadimage)
- [png.h](#pngh): [encodePng, savePng, zlibCompress](#encodepng-savepng-zlibcompress)
- [terminal.h](#terminalh): [Size, size, isTerminal](#size-size-isterminal), [Key](#key), [EventType, MouseButton, MouseAction](#eventtype-mousebutton-mouseaction), [Event](#event), [parseEvent, keyName](#parseevent-keyname), [Session](#session)
- [ui.h](#uih): [Attr](#attr), [Cell](#cell), [UTF-8 helpers](#utf-8-helpers), [Surface](#surface), [Border](#border), [PixelMode](#pixelmode), [Painter](#painter), [DotCanvas](#dotcanvas), [renderLines](#renderlines), [Display](#display), [Extent](#extent), [Size (layout sizes)](#size-layout-sizes), [splitRows, splitColumns, centered](#splitrows-splitcolumns-centered)
- [widgets.h](#widgetsh): [Widget](#widget), [Tone](#tone), [App](#app), displays: [Label](#label), [Panel](#panel), [Separator](#separator), [Splitter](#splitter), [StatusBar](#statusbar), [Led](#led), [Spinner](#spinner), [ProgressBar](#progressbar), [Meter](#meter), [Sparkline](#sparkline), [BarChart](#barchart), [Plot](#plot), [Waterfall](#waterfall), [BigText](#bigtext), [SegmentDisplay](#segmentdisplay), [ImageView](#imageview); controls: [Button](#button), [Toggle](#toggle), [RadioGroup](#radiogroup), [Slider](#slider), [TextInput](#textinput), [ListBox](#listbox), [Table](#table), [Tabs](#tabs), [Menu](#menu), [Dialog](#dialog)
- [layout.h](#layouth): [Layout](#layout), [node functions](#node-functions)
- [actions.h](#actionsh): [KeyChord](#keychord), [Action](#action), [ActionRef](#actionref), [Actions](#actions), [fillMenu](#fillmenu), [Toolbar](#toolbar)
- [dialogs.h](#dialogsh): [InputDialog](#inputdialog)
- [views.h](#viewsh): [FrameBase](#framebase), [FramedView](#framedview), [TextView](#textview), [StripView](#stripview), [RasterView](#rasterview), [ScrollView](#scrollview), [LevelMeter](#levelmeter)
- [richtext.h](#richtexth): [markup](#markup), [RichColor](#richcolor), [RichStyle](#richstyle), [RichSpan, RichLine](#richspan-richline), [parsing functions](#parsing-functions), [wrapping functions](#wrapping-functions), [drawing functions](#drawing-functions), [RichLabel](#richlabel)
- [controls.h](#controlsh): [PopupList](#popuplist), [Dropdown](#dropdown), [SpinBox](#spinbox), [CheckList](#checklist), [TreeNode](#treenode), [TreeView](#treeview), [KeyValue](#keyvalue)
- [form.h](#formh): [Form](#form)
- [charts.h](#chartsh): [Heatmap](#heatmap), [Gauge](#gauge), [Scatter](#scatter), [PolarPlot](#polarplot), [Timeline](#timeline), [LogicView](#logicview)
- [maps.h](#mapsh): [MapView](#mapview)
- [export.h](#exporth): [ScreenshotOptions](#screenshotoptions), [screenshot functions](#screenshot-functions), [ChartImageOptions](#chartimageoptions), [chart export functions](#chart-export-functions), [ImageComposer](#imagecomposer)
- [testing.h](#testingh): [TestScreen](#testscreen)
- [tui.h](#tuih)

## Headers at a glance

| Header | Namespace | Contents | Needs |
|--------|-----------|----------|-------|
| `graphicx.h` | `gfx` | `Rgb`, `Image`, `Options`, `render()`, `Screen`, palette | nothing |
| `color.h` | `gfx` | colour maths, colormaps, themes | graphicx.h |
| `canvas.h` | `gfx` | `Point`, `Rect`, fonts, `Canvas` | color.h |
| `image_io.h` | `gfx` | `loadImage()` (stb_image) with size / format limits | graphicx.h |
| `png.h` | `gfx` | `savePng()`, `encodePng()` | graphicx.h |
| `terminal.h` | `gfx::terminal` | terminal size, `Session`, `Event`, keys, mouse | nothing |
| `ui.h` | `gfx::ui` | `Cell`, `Surface`, `Painter`, `DotCanvas`, `Display`, `renderLines()`, text sanitising, sizes, `split*()` | canvas.h |
| `widgets.h` | `gfx::ui` | `Widget`, `App`, basic widgets | ui.h, terminal.h |
| `layout.h` | `gfx::ui` | `Layout` trees | widgets.h |
| `actions.h` | `gfx::ui` | `Action`, `Actions`, `fillMenu()`, `Toolbar` | widgets.h |
| `dialogs.h` | `gfx::ui` | `InputDialog` | widgets.h |
| `views.h` | `gfx::ui` | `TextView`, `StripView`, `RasterView`, `ScrollView`, `LevelMeter` | richtext.h |
| `richtext.h` | `gfx::ui` | rich text markup, `RichLabel` | widgets.h |
| `controls.h` | `gfx::ui` | `Dropdown`, `PopupList`, `SpinBox`, `CheckList`, `TreeView`, `KeyValue` | widgets.h |
| `form.h` | `gfx::ui` | `Form` | controls.h |
| `charts.h` | `gfx::ui` | `Heatmap`, `Gauge`, `Scatter`, `PolarPlot`, `Timeline`, `LogicView` | widgets.h |
| `maps.h` | `gfx::ui` | `MapView` | widgets.h |
| `export.h` | `gfx::ui` | screenshots, `renderImage()`, `ImageComposer` | widgets.h, png |
| `testing.h` | `gfx::ui` | `TestScreen` | widgets.h |
| `tui.h` | | includes all of the above except `image_io.h` | |

Link with `build/libgraphicx.a` (`make lib`).

---

## graphicx.h

The core picture layer: an image type, rendering it as terminal text, and
`Screen` for animation with only changed cells sent. No dependencies.

### Rgb

```cpp
struct Rgb { std::uint8_t r, g, b; };
inline Rgb rgb(std::uint8_t r, std::uint8_t g, std::uint8_t b);
```

| Member | Meaning |
|--------|---------|
| `r`, `g`, `b` | red, green, blue, 0-255 each |
| `rgb(r, g, b)` | builds an `Rgb` |

`operator==` / `operator!=` for `Rgb` are in color.h. See also `hex()`.

### Image

A picture: `width x height` RGB pixels, row by row, top row first. A plain
value type (copy it, return it, store it).

```cpp
gfx::Image img(320, 200);                 // black
img.set(10, 20, gfx::rgb(255, 128, 0));
gfx::Rgb* line = img.row(20);             // fast row access
gfx::Image f = gfx::Image::fromRgb24(bytes, w, h);
```

| Member | Meaning |
|--------|---------|
| `Image()` | empty, 0 x 0 |
| `Image(int width, int height, Rgb fill = rgb(0, 0, 0))` | `width x height` pixels of `fill` |
| `int width() const`, `int height() const` | size in pixels |
| `bool empty() const` | true when width or height is <= 0 |
| `Rgb get(int x, int y) const` | pixel at (x, y); not range checked |
| `void set(int x, int y, Rgb c)` | sets a pixel; not range checked |
| `Rgb* row(int y)`, `const Rgb* row(int y) const` | pointer to the first pixel of row y |
| `void resize(int width, int height)` | new size; contents undefined; keeps memory when it can (cheap reuse per video frame) |
| `static Image fromRgb24(const std::uint8_t* data, int width, int height, int stride = 0)` | from 3 bytes per pixel (R, G, B; ffmpeg "rgb24"); `stride` = bytes per row, 0 = `width * 3` |
| `static Image fromRgba32(const std::uint8_t* data, int width, int height, int stride = 0)` | from 4 bytes per pixel (R, G, B, A); alpha ignored; `stride` 0 = `width * 4` |
| `static Image fromRgb555(const std::uint16_t* data, int width, int height)` | from 16-bit `0bbbbbgggggrrrrr` pixels (Game Boy Color / GBA) |

### Style, ColorMode, Filter

| Enum value | Meaning |
|------------|---------|
| `Style::Blocks` | `▀` half blocks, foreground and background colours: 2 pixels per cell, best quality (default) |
| `Style::AsciiColor` | one ASCII character per cell chosen by brightness from `Options::ramp`, coloured, no background |
| `Style::Ascii` | the same characters with no escape codes at all |
| `ColorMode::Palette256` | xterm 256-colour palette indexes (works almost everywhere) |
| `ColorMode::TrueColor` | 24-bit colours |
| `Filter::Box` | average every pixel a cell covers: smooth (photos, video) (default) |
| `Filter::Nearest` | take one pixel: crisp (pixel art, games) |

### Options

How `render()` and `Screen` draw a picture. Create one, change fields, pass
it along.

```cpp
gfx::Options o;
o.style = gfx::Style::AsciiColor;
o.columns = 100;
std::cout << gfx::render(img, o);
```

| Field | Default | Meaning |
|-------|---------|---------|
| `Options()` | | sets the defaults below |
| `Style style` | `Style::Blocks` | drawing style |
| `ColorMode colorMode` | `ColorMode::Palette256` | colour encoding |
| `Filter filter` | `Filter::Box` | resizing filter |
| `int columns` | 0 | result width in cells (see below) |
| `int rows` | 0 | result height in cells. Both 0: one column per pixel, height / 2 rows. Only one set: the other follows the aspect ratio. Both set: exactly that size (stretched) |
| `std::string ramp` | `" .:-=+*#%@"` | ASCII styles: characters from emptiest to densest |
| `bool invert` | false | ASCII styles: true for light backgrounds (bright = empty) |
| `double contrast` | 0 | fraction: 0.10 = +10 %, -0.10 = -10 %, -1 = flat grey; each channel `(v - 128) * (1 + contrast) + 128`, clamped; all styles |
| `double brightness` | 0 | fraction: 0.10 = +10 %, 1 = white, -1 = black; `v + brightness * 255`, clamped; applied after contrast |

| Function | Meaning |
|----------|---------|
| `const char* styleName(Style style)` | `"blocks"`, `"ascii-color"` or `"ascii"` |
| `bool parseStyle(const std::string& name, Style& style)` | the reverse; false for an unknown name |
| `bool parsePercent(const std::string& text, double& fraction)` | `"10%"`, `"+10%"`, `"-10%"`, `"10"` -> 0.10 / -0.10; false if not a number |

### render functions

| Function | Meaning |
|----------|---------|
| `void gridSize(int imageWidth, int imageHeight, const Options& options, int& columns, int& rows)` | the cell size `render()` / `Screen` will use for such a picture |
| `void fit(int imageWidth, int imageHeight, int maxColumns, int maxRows, int& columns, int& rows)` | the largest grid inside `maxColumns x maxRows` keeping the proportions (a cell counts as 1 x 2 pixels) |
| `std::string render(const Image& image, const Options& options = Options())` | the whole picture as text: one line per cell row, each ending with a colour reset (if colours were used) and `"\n"`; no cursor movement; `Style::Ascii` output has no escape sequences |

### Screen

Draws a sequence of pictures at a fixed place, sending only the cells that
changed since the previous frame. Does not write to the terminal itself.

```cpp
gfx::Screen screen(options);
screen.setOrigin(1, 1);
std::string out;
for (;;) {
    out.clear();
    screen.draw(frame, out);
    session.write(out);
}
```

| Member | Meaning |
|--------|---------|
| `explicit Screen(const Options& options = Options())` | a screen with these options |
| `void setOptions(const Options& options)` | new options; the next draw repaints everything |
| `const Options& options() const` | current options |
| `void setOrigin(int row, int column)` | terminal position (1-based) of the picture's top-left cell; default (1, 1); repaints everything |
| `void setSynchronized(bool on)` | wrap frames in `CSI ?2026h` ... `CSI ?2026l` (default true) |
| `std::string draw(const Image& frame)` | escape sequences updating the terminal to `frame`: changed cells only (everything on the first frame or after `invalidate()`); ends with a colour reset |
| `void draw(const Image& frame, std::string& out)` | the same, appended to `out` (no allocation when `out` is reused) |
| `void invalidate()` | forget what the terminal shows: the next draw sends every cell |
| `void invalidateCells(int row, int column, int rows, int columns)` | the same for a rectangle (0-based, relative to the picture) |
| `int columns() const`, `int rows() const` | grid size of the last draw (0 before the first) |

### palette functions

| Function | Meaning |
|----------|---------|
| `Rgb paletteColor(int index)` | xterm palette entry 16-255 (16-231 colour cube, 232-255 grey ramp) |
| `int nearestPaletteIndex(Rgb color)` | the closest entry 16-255 (exact); a ~2 MB table is built on first use (~0.2 s) |
| `int brightness(Rgb color)` | perceived brightness 0-255 (Rec. 601 luma) |
| `Rgb adjustContrast(Rgb color, double contrast)` | as `Options::contrast` |
| `Rgb adjustBrightness(Rgb color, double brightness)` | as `Options::brightness` |

---

## color.h

Colour helpers, colormaps and interface themes.

### colour functions

```cpp
gfx::Rgb c = gfx::colormap(gfx::Colormap::Turbo, 0.7);
gfx::Rgb half = gfx::lerp(gfx::hex(0x000000), c, 0.5);
```

| Function | Meaning |
|----------|---------|
| `Rgb hex(unsigned value)` | `0xRRGGBB` to `Rgb` |
| `Rgb hsv(double hue, double saturation, double value)` | hue 0-360 degrees, saturation and value 0-1 |
| `Rgb lerp(Rgb a, Rgb b, double t)` | `a + (b - a) * t`, t clamped to 0-1 |
| `Rgb blend(Rgb bottom, Rgb top, double alpha)` | `top` over `bottom` with opacity 0-1 (= `lerp(bottom, top, alpha)`) |
| `Rgb scale(Rgb c, double factor)` | every channel times `factor`, clamped (0.5 = half as bright) |
| `bool operator==(Rgb a, Rgb b)`, `operator!=` | channel-wise comparison |

### Colormap

A value 0-1 to a colour, for waterfalls, heat maps and gradients.

| Value | Colours |
|-------|---------|
| `Colormap::Classic` | black, blue, cyan, yellow, red, white (SDR waterfalls) |
| `Colormap::Turbo` | Google's improved rainbow |
| `Colormap::Inferno` | perceptually uniform: black, purple, orange, yellow |
| `Colormap::Viridis` | perceptually uniform: purple, teal, yellow (colour-blind safe) |
| `Colormap::Ice` | black, deep blue, cyan, white |
| `Colormap::Grey` | black to white |
| `Colormap::Amber` | black, amber, white |
| `Colormap::Green` | black, phosphor green, white |
| `Colormap::Hot` | black, red, yellow, white |

| Function | Meaning |
|----------|---------|
| `Rgb colormap(Colormap map, double t)` | colour of `t` (0-1, clamped) |
| `std::vector<Rgb> colormapTable(Colormap map, int entries = 256)` | a lookup table of the map (fast inner loops) |
| `const char* colormapName(Colormap map)` | its name |
| `bool parseColormap(const std::string& name, Colormap& map)` | name to map; false if unknown |
| `std::vector<Colormap> allColormaps()` | every map, in declaration order (menus) |

### Theme

The colours of an interface, by role. Every widget draws with the App's
theme.

```cpp
gfx::Theme t = gfx::theme("blue");
t.accent = gfx::hex(0xff3080);
app.setTheme(t);
```

| Field | Used for |
|-------|----------|
| `std::string name` | the theme's name |
| `Rgb background` | screen background |
| `Rgb panel` | panels and frames background |
| `Rgb text` | normal text |
| `Rgb dim` | secondary text, labels, grid lines, disabled widgets |
| `Rgb accent` | highlights, values, active elements |
| `Rgb accentText` | text on an accent background |
| `Rgb border` | frame lines |
| `Rgb focus` | focused widget border / selection |
| `Rgb good` | OK / on (green-ish) |
| `Rgb warn` | warning (amber-ish) |
| `Rgb bad` | error / overload (red-ish) |
| `Colormap colormap` | matching map for plots, waterfalls and heat maps |

| Function | Meaning |
|----------|---------|
| `Theme theme(const std::string& name)` | a built-in theme: `"amber"` (default, also for unknown names), `"orange"`, `"lime"`, `"green"`, `"cyan"`, `"vfd"`, `"blue"`, `"violet"`, `"rose"`, `"mono"`, `"light"` |
| `std::vector<std::string> themeNames()` | the built-in names |

---

## canvas.h

Pixel drawing on an `Image`. Everything is clipped to the image and to an
optional clip rectangle. Details and pictures in [GRAPHICS.md](GRAPHICS.md).

### Point, Rect

```cpp
struct Point { int x, y; };
struct Rect  { int x, y, width, height; ... };
```

| Member | Meaning |
|--------|---------|
| `Point::x`, `Point::y` | coordinates |
| `Point point(int x, int y)` | builds a Point |
| `Rect::x`, `Rect::y` | top-left corner |
| `Rect::width`, `Rect::height` | size (may be 0) |
| `int Rect::right() const` | `x + width`: one past the last column (saturating: never overflows `int`) |
| `int Rect::bottom() const` | `y + height`: one past the last row (saturating) |
| `static int Rect::addClamped(int a, int b)` | `a + b` limited to the `int` range |
| `bool Rect::empty() const` | width or height <= 0 |
| `bool Rect::contains(int px, int py) const` | the point is inside |
| `Rect rect(int x, int y, int width, int height)` | builds a Rect |
| `bool operator==(const Rect&, const Rect&)`, `operator!=` | all four fields compared |
| `Rect intersect(const Rect& a, const Rect& b)` | the overlap |
| `Rect inset(const Rect& r, int by)` | `r` shrunk by `by` on every side (grows when negative) |

### Font, Align, text measures

| Item | Meaning |
|------|---------|
| `Font::Font5x7` | 5 x 7 pixels in a 6 x 8 box: full printable ASCII |
| `Font::Font3x5` | 3 x 5 pixels in a 4 x 6 box: every character from space to `_` (lower case drawn as capitals) |
| `int textWidth(const std::string& text, Font font = Font::Font5x7, int scale = 1)` | width in pixels (letter spacing included, minus the last) |
| `int textHeight(Font font = Font::Font5x7, int scale = 1)` | height in pixels |
| `Align::Left`, `Align::Center`, `Align::Right` | horizontal alignment (used by canvas text, Painter, widgets) |

### Canvas

Draws on a `gfx::Image` it refers to (the image must outlive it). Angles are
degrees, 0 = 3 o'clock, counter-clockwise.

```cpp
gfx::Image img(160, 96);
gfx::Canvas c(img);
c.clear(gfx::hex(0x101018));
c.fillCircle(40, 48, 30, gfx::hex(0xffb000));
c.lineAA(0, 95, 159, 0, gfx::hex(0x40d0ff));
c.text(90, 10, "HELLO", gfx::hex(0xffffff), gfx::Font::Font5x7, 2);
```

| Member | Meaning |
|--------|---------|
| `explicit Canvas(Image& image)` | a canvas on `image` |
| `Image& image()` | the image |
| `int width() const`, `int height() const` | its size |
| `void setClip(const Rect& clip)` | limit drawing to `clip` (and the image) |
| `void resetClip()` | clip = the whole image |
| `const Rect& clip() const` | current clip |
| `void clear(Rgb color)` | fill the clip with a colour |
| `void pixel(int x, int y, Rgb color)` | one pixel |
| `void pixel(int x, int y, Rgb color, double alpha)` | one pixel blended at opacity 0-1 |
| `Rgb get(int x, int y) const` | pixel colour (black outside) |
| `void hline(int x0, int x1, int y, Rgb color)` | horizontal line, both ends included |
| `void vline(int x, int y0, int y1, Rgb color)` | vertical line |
| `void line(int x0, int y0, int x1, int y1, Rgb color)` | line (Bresenham) |
| `void lineAA(double x0, double y0, double x1, double y1, Rgb color)` | anti-aliased line (Xiaolin Wu), sub-pixel ends |
| `void thickLine(double x0, double y0, double x1, double y1, double thickness, Rgb color)` | `thickness` pixels wide, round ends |
| `void dashedLine(int x0, int y0, int x1, int y1, Rgb color, int on = 4, int off = 3)` | dashes: `on` pixels drawn, `off` skipped |
| `void polyline(const std::vector<Point>& points, Rgb color, bool antialiased = false)` | connected lines |
| `void rect(const Rect& r, Rgb color)` | outline |
| `void fillRect(const Rect& r, Rgb color)` | filled |
| `void fillRect(const Rect& r, Rgb color, double alpha)` | filled, blended |
| `void roundRect(const Rect& r, int radius, Rgb color)` | rounded outline |
| `void fillRoundRect(const Rect& r, int radius, Rgb color)` | rounded, filled |
| `void circle(int cx, int cy, int radius, Rgb color)` | outline |
| `void fillCircle(int cx, int cy, int radius, Rgb color)` | filled |
| `void circleAA(double cx, double cy, double radius, Rgb color)` | anti-aliased outline |
| `void ellipse(int cx, int cy, int rx, int ry, Rgb color)` | outline |
| `void fillEllipse(int cx, int cy, int rx, int ry, Rgb color)` | filled |
| `void arc(double cx, double cy, double radius, double startDeg, double endDeg, Rgb color)` | circular arc |
| `void pie(double cx, double cy, double radius, double startDeg, double endDeg, Rgb color)` | filled pie slice |
| `void triangle(Point a, Point b, Point c, Rgb color)` | outline |
| `void fillTriangle(Point a, Point b, Point c, Rgb color)` | filled |
| `void polygon(const std::vector<Point>& points, Rgb color)` | closed outline |
| `void fillPolygon(const std::vector<Point>& points, Rgb color)` | filled, even-odd rule |
| `void gradient(const Rect& r, Rgb from, Rgb to, bool vertical = false)` | left to right (`from` left), or top to bottom |
| `void gradient(const Rect& r, Colormap map, bool vertical = false)` | every column (or row) coloured by the map, t from 0 to 1 |
| `void drawImage(const Image& source, int x, int y)` | copy at (x, y) |
| `void drawImage(const Image& source, int x, int y, double alpha)` | blended copy |
| `void drawImage(const Image& source, const Rect& target, bool smooth = true)` | scaled to `target` (bilinear when smooth, else nearest) |
| `void drawSprite(const Image& source, int x, int y, Rgb transparent)` | copy skipping pixels equal to `transparent` |
| `int text(int x, int y, const std::string& text, Rgb color, Font font = Font::Font5x7, int scale = 1)` | bitmap text at (x, y) top-left; returns the x after it |
| `void text(const Rect& box, const std::string& text, Rgb color, Align align, Font font = Font::Font5x7, int scale = 1)` | aligned in `box`, vertically centred |
| `void scroll(const Rect& r, int dx, int dy, Rgb fill)` | moves the content of `r` by dx columns / dy rows; the uncovered strip is filled (waterfalls, oscilloscopes) |

---

## image_io.h

Reading picture files (JPEG, PNG, BMP, GIF first frame, TGA, PSD, HDR, PIC,
PNM) through the bundled stb_image. Not included by `tui.h`.

### ImageError, loadImage

Limits are checked on the header, before any pixel is decoded. For pictures
from outside always pass `untrustedImageLimits()` (see
[ADVANCED.md](ADVANCED.md#untrusted-text-and-pictures)).

```cpp
#include <graphicx/image_io.h>
try {
    gfx::Image photo = gfx::loadImage("photo.jpg");
    gfx::Image slide = gfx::loadImageFromMemory(data, size, gfx::rgb(0, 0, 0), gfx::untrustedImageLimits());
} catch (const gfx::ImageError& e) {
    std::cerr << e.what();
}
```

| Item | Meaning |
|------|---------|
| `class ImageError : public std::runtime_error` | thrown with a readable message ("cannot open ...", "unsupported format", a limit broken ...) |
| `ImageError(const std::string& message)` | constructor |
| `enum ImageFormat : unsigned` | `FormatJpeg = 1`, `FormatPng = 2`, `FormatBmp = 4`, `FormatGif = 8`, `FormatTga = 16`, `FormatPsd = 32`, `FormatHdr = 64`, `FormatPic = 128`, `FormatPnm = 256`, `FormatAny = 511`; combine with `\|` |
| `struct ImageLimits` | what a load accepts |
| `ImageLimits()` | the defaults below |
| `int ImageLimits::maxWidth` | pixels (default 16384) |
| `int ImageLimits::maxHeight` | pixels (default 16384) |
| `long long ImageLimits::maxPixels` | width x height (default `1 << 26`, 64 M) |
| `unsigned ImageLimits::formats` | `ImageFormat` bits (default `FormatAny`) |
| `ImageLimits untrustedImageLimits()` | JPEG and PNG only, at most 4096 x 4096 and `1 << 22` (4 M) pixels |
| `unsigned detectImageFormat(const void* data, size_t size)` | the format the bytes' signature shows, or 0 when unknown (TGA has no signature: tried only when allowed) |
| `Image loadImage(const std::string& path, Rgb background = rgb(0, 0, 0))` | loads a file with the default limits; transparent areas blended onto `background`; throws `ImageError` |
| `Image loadImage(const std::string& path, Rgb background, const ImageLimits& limits)` | with limits |
| `Image loadImageFromMemory(const void* data, size_t size, Rgb background = rgb(0, 0, 0))` | the same from bytes in memory |
| `Image loadImageFromMemory(const void* data, size_t size, Rgb background, const ImageLimits& limits)` | with limits |

---

## png.h

PNG writing with no library: own deflate (LZ77 + fixed Huffman), the best
of the five PNG filters per row, CRC-32, Adler-32. Grey images (every pixel
r = g = b) are written as 8-bit greyscale.

### encodePng, savePng, zlibCompress

```cpp
std::string error;
if (!gfx::savePng("chart.png", image, error)) std::cerr << error;
```

| Function | Meaning |
|----------|---------|
| `std::string encodePng(const Image& image)` | the PNG file's bytes (empty for an empty image) |
| `bool savePng(const std::string& path, const Image& image, std::string& error)` | writes the file atomically (a temporary file, then `rename`: never partial, never through a link); false and `error` on failure |
| `std::string zlibCompress(const unsigned char* data, size_t size)` | zlib-format (RFC 1950/1951) compression |

---

## terminal.h

Namespace `gfx::terminal`. Terminal size, full-screen mode, keys, mouse and
resize events. POSIX only (macOS, Linux).

### Size, size, isTerminal

| Item | Meaning |
|------|---------|
| `struct Size { int columns; int rows; }` | a terminal size in cells |
| `Size size()` | size of the terminal on standard output (80 x 24 if unknown) |
| `bool isTerminal()` | standard output is a terminal (not a file or pipe) |

### Key

`enum Key`: values returned for special keys (printable keys are their
Unicode code point, e.g. `'q'`, `' '`).

| Value | Meaning |
|-------|---------|
| `KeyNone = -1` | timeout, no key |
| `KeyTab = 9`, `KeyEnter = 13`, `KeyEscape = 27`, `KeyBackspace = 127` | as named |
| `KeyUp = 1000`, `KeyDown`, `KeyLeft`, `KeyRight` | arrows (`readKey()` and `readEvent()`) |
| `KeyHome`, `KeyEnd`, `KeyPageUp`, `KeyPageDown`, `KeyInsert`, `KeyDelete` | `readEvent()` only |
| `KeyBackTab` | Shift+Tab (`readEvent()` only) |
| `KeyF1` ... `KeyF12` | function keys (`readEvent()` only) |

### EventType, MouseButton, MouseAction

| Value | Meaning |
|-------|---------|
| `EventType::None`, `Key`, `Mouse`, `Resize` | the kind of event |
| `MouseButton::None`, `Left`, `Middle`, `Right`, `WheelUp`, `WheelDown` | the button (wheel notches arrive as Press) |
| `MouseAction::Press`, `Release`, `Drag`, `Move` | what happened; `Move` (pointer motion with no button held) only with `enableMouse(true, true)` / `App::mouseMotion` |

### Event

```cpp
gfx::terminal::Event e;
if (session.readEvent(e, 16)) {
    if (e.isKey(gfx::terminal::KeyF5)) refresh();
    if (e.type == gfx::terminal::EventType::Mouse && e.button == gfx::terminal::MouseButton::Left) click(e.x, e.y);
}
```

| Member | Meaning |
|--------|---------|
| `Event()` | type None, key KeyNone, no modifiers, button None |
| `EventType type` | the kind |
| `int key` | Key: a code point (`'a'`, `'A'`, `0x20AC`) or a `Key` value; Ctrl+letter arrives as the lower-case letter with `ctrl` |
| `bool shift, alt, ctrl` | modifiers (Shift is reported for special keys; a shifted letter arrives as its upper-case character) |
| `MouseButton button` | Mouse: the button |
| `MouseAction action` | Mouse: the action |
| `int x, y` | Mouse: 0-based cell column and row (widget-local inside `Widget::handle`) |
| `bool isKey(int k) const` | a Key event with key `k` |
| `bool isChar(int c) const` | a Key event with key `c` and no Ctrl / Alt |

### parseEvent, keyName

| Function | Meaning |
|----------|---------|
| `bool parseEvent(std::string& bytes, Event& event)` | parses the first event from raw terminal input (consumed from the front); false when empty or only the start of a sequence (a lone Esc is a complete Escape key). Defensive: malformed, overlong or unknown sequences are skipped, numbers saturate, invalid UTF-8 gives U+FFFD |
| `std::string keyName(const Event& event)` | a key's name for help texts: `"F5"`, `"PgUp"`, `"Ctrl+X"`, `"a"` |
| `struct termios` | forward declaration of `<termios.h>`'s type |
| `void makeRaw(::termios& settings)` | the input mode Session uses, applied to `settings` (from `tcgetattr`): clears ICANON, ECHO, IEXTEN, IXON, IXOFF, ICRNL, INLCR, IGNCR and ISTRIP; VMIN = VTIME = 0; keeps ISIG. Include `<termios.h>` to call it |

### Session

Full-screen terminal mode for the lifetime of the object (RAII): alternate
screen, hidden cursor, no line wrap, keys without Enter and without echo
(`makeRaw`: no flow control, so Ctrl+S and Ctrl+Q reach the program). Ctrl+C
only sets a flag. Not copyable.

```cpp
gfx::terminal::Session session;
session.enableMouse(true);
gfx::terminal::Event e;
while (!gfx::terminal::Session::interrupted()) {
    if (session.readEvent(e, 16) && e.isChar('q')) break;
}
```

| Member | Meaning |
|--------|---------|
| `explicit Session(bool alternateScreen = true)` | enters full-screen mode; false = draw over the current screen |
| `~Session()` | restores everything (mouse reporting off too) |
| `void write(const std::string& bytes)` | writes all bytes to standard output |
| `int readKey(int timeoutMs)` | waits up to `timeoutMs` (0 = check, -1 = forever); returns a key or `KeyNone` (original key set only) |
| `void enableMouse(bool on)` | mouse reporting (clicks, drags, wheel; SGR 1006); off by default |
| `void enableMouse(bool on, bool motion)` | the same, with `motion` also reporting movement with no button held (`MouseAction::Move`: hover, `Heatmap::onHover`) |
| `bool readEvent(Event& event, int timeoutMs)` | waits up to `timeoutMs` (0 = check, -1 = forever) for an event; false on timeout; a pending resize is reported first; bracketed paste and focus events are ignored, unknown sequences skipped |
| `static bool resized()` | the terminal was resized since the last call (clears the flag) |
| `static bool interrupted()` | Ctrl+C, SIGTERM or SIGHUP happened |

---

## ui.h

Namespace `gfx::ui`. The cell layer: what the screen should show, drawing
on it, and sending it to the terminal.

### Attr

`enum Attr : std::uint8_t`, combined with `|`: `Plain = 0`, `Bold = 1`,
`Dim = 2`, `Italic = 4`, `Underline = 8`, `Reverse = 16`, `Blink = 32`,
`Strike = 64`.

### Cell

| Member | Meaning |
|--------|---------|
| `std::uint32_t ch` | Unicode code point (`' '` = empty); `Painter` stores it through `safeCodePoint()`; set it directly only through `safeCodePoint()` too |
| `Rgb fg`, `Rgb bg` | foreground, background |
| `std::uint8_t attrs` | `Attr` values |
| `bool operator==(const Cell&, const Cell&)`, `operator!=` | all fields compared |

### UTF-8 helpers

Every glyph counts as one column (double-width CJK / emoji not handled).
No control character ever reaches the terminal: Painter stores every code
point through `safeCodePoint()`, and Display / `renderLines()` filter again
when they write bytes.

```cpp
std::string line = gfx::ui::sanitize(received);          // safe for a log file
std::uint32_t c = gfx::ui::safeCodePoint(0x1B);           // ' '
```

| Function | Meaning |
|----------|---------|
| `void appendUtf8(std::string& out, std::uint32_t codePoint)` | appends the UTF-8 bytes (surrogates and values above U+10FFFF written as U+FFFD) |
| `std::uint32_t nextCodePoint(const std::string& text, size_t& pos)` | decodes at `pos` and advances it; strict: invalid bytes, overlong forms, surrogates and values above U+10FFFF give U+FFFD (one byte consumed) |
| `std::uint32_t safeCodePoint(std::uint32_t codePoint)` | what may be stored in a Cell and sent: C0 controls U+0000-U+001F, DEL U+007F, C1 controls U+0080-U+009F and U+2028 / U+2029 become `' '`; bidi embeddings / overrides / isolates U+202A-U+202E, U+2066-U+2069, surrogates and values above U+10FFFF become U+FFFD; everything else unchanged |
| `bool isSafeCodePoint(std::uint32_t codePoint)` | `safeCodePoint(codePoint) == codePoint` |
| `std::string sanitize(const std::string& text, bool keepNewlines = true)` | `text` decoded and re-encoded through `safeCodePoint()` (invalid UTF-8 -> U+FFFD), for untrusted text going somewhere other than a Painter (a log, a file, a window title); `keepNewlines` keeps `'\n'` instead of a space |
| `int columns(const std::string& text)` | columns taken (= code points) |
| `std::string truncate(const std::string& text, int width)` | at most `width` columns, `"…"` added when cut (and width > 1) |
| `std::vector<std::string> wrap(const std::string& text, int width)` | word wrap; `'\n'` starts a new line |

### Surface

A grid of cells: what the screen should show.

```cpp
gfx::ui::Surface s(80, 24);
s.at(0, 0).ch = 'A';
std::string row0 = s.rowText(0);
```

| Member | Meaning |
|--------|---------|
| `Surface(int width = 0, int height = 0, Rgb background = rgb(0, 0, 0))` | a grid of spaces |
| `int width() const`, `int height() const` | size in cells |
| `void resize(int width, int height, Rgb background = rgb(0, 0, 0))` | new size, cleared |
| `void clear(Rgb background, Rgb foreground = rgb(255, 255, 255))` | every cell a space in these colours |
| `bool inside(int x, int y) const` | (x, y) is on the grid |
| `Cell& at(int x, int y)`, `const Cell& at(int x, int y) const` | a cell; not range checked |
| `std::string rowText(int y) const` | the characters of row y (tests, screen readers) |

### Border

| Value | Look |
|-------|------|
| `Border::None` | nothing (the frame cells are still reserved) |
| `Border::Single` | `┌─┐` |
| `Border::Double` | `╔═╗` |
| `Border::Rounded` | `╭─╮` |
| `Border::Heavy` | `┏━┓` |
| `Border::Dashed` | `┌╌┐` |
| `Border::Ascii` | `+-+` |
| `Border::Block` | `▛▀▜` (thick half-block frame) |

### PixelMode

How `Painter::image` turns pixels into cells.

| Value | Pixels per cell | Meaning |
|-------|-----------------|---------|
| `PixelMode::HalfBlocks` | 1 x 2 | `▀` with two exact colours (default, best colour) |
| `PixelMode::Quadrants` | 2 x 2 | quadrant blocks, two colours |
| `PixelMode::Braille` | 2 x 4 | braille dots, two colours (finest detail) |
| `PixelMode::Ascii` | 1 x 2 | characters by brightness, coloured |
| `PixelMode::Dots` | 2 x 4 | braille dots only, the background left as it is: a dot where the picture is bright (one cut for the whole picture, dithered), coloured by the cell's lit pixels; the fastfetch-logo look (`DotOptions`) |
| `enum class Dither { None, Ordered, Diffuse }` | how `Dots` lights a dot: a hard cut; a 4 x 4 Bayer screen (default); Floyd-Steinberg error diffusion |
| `struct DotOptions { int threshold = 128; Dither dither = Ordered; bool invert = false; }` | the brightness cut (0-255, the mid-tone when dithered), the dithering, and dots on the dark parts instead (a dark logo on white) |
| `void pixelsPerCell(PixelMode mode, int& across, int& down)` | pixels per cell for a mode |

### Painter

Draws on a Surface inside a clipped rectangle, with local coordinates
((0, 0) = the rectangle's top-left). Drawing outside the clip is ignored.

```cpp
gfx::ui::Painter p(surface);
p.fill(gfx::hex(0x101010));
p.box(gfx::rect(0, 0, 40, 10), gfx::hex(0xffb000), gfx::ui::Border::Rounded, " Title ");
p.text(2, 2, "Bold", gfx::hex(0xffffff), gfx::ui::Bold);
p.bar(gfx::rect(2, 4, 30, 1), 0.65, gfx::hex(0x40d060), gfx::hex(0x202020));
gfx::ui::Painter inner = p.sub(gfx::rect(1, 1, 38, 8));
```

| Member | Meaning |
|--------|---------|
| `explicit Painter(Surface& surface)` | the whole surface |
| `Painter(Surface& surface, const Rect& area)` | `area` (absolute) of the surface, clipped to it |
| `Painter sub(const Rect& local) const` | a painter for a rectangle in this painter's coordinates, clipped to this one too |
| `int width() const`, `int height() const` | size of the area |
| `Rect bounds() const` | `rect(0, 0, width, height)` |
| `const Rect& area() const` | absolute position and size |
| `Surface& surface()` | the surface |
| `bool inside(int x, int y) const` | local (x, y) is drawable (in the area and the clip) |
| `Cell* cell(int x, int y)` | the cell at local (x, y), or null outside |
| `void put(int x, int y, std::uint32_t ch, Rgb fg, Rgb bg, std::uint8_t attrs = Plain)` | sets a cell |
| `void put(int x, int y, std::uint32_t ch, Rgb fg, std::uint8_t attrs = Plain)` | sets a cell keeping its background |
| `void setBackground(int x, int y, Rgb bg)` | one cell's background |
| `void setForeground(int x, int y, Rgb fg)` | one cell's foreground |
| `void fill(const Rect& r, Rgb bg, std::uint32_t ch = ' ', Rgb fg = rgb(255, 255, 255))` | every cell of r |
| `void fill(Rgb bg)` | the whole area |
| `void tint(const Rect& r, Rgb bg)` | backgrounds only, text stays |
| `void darken(const Rect& r, double factor)` | darkens both colours of r (factor 0-1) |
| `int text(int x, int y, const std::string& text, Rgb fg, std::uint8_t attrs = Plain)` | one line (no `'\n'` handling), background kept; returns the column after |
| `int text(int x, int y, const std::string& text, Rgb fg, Rgb bg, std::uint8_t attrs = Plain)` | the same with a background |
| `void text(const Rect& r, const std::string& text, Rgb fg, Align align, std::uint8_t attrs = Plain)` | aligned in r, vertically centred, cut with `"…"` |
| `int paragraph(const Rect& r, const std::string& text, Rgb fg, std::uint8_t attrs = Plain)` | word-wrapped into r; returns lines used |
| `void hline(int x, int y, int length, Rgb fg, Border border = Border::Single)` | horizontal line |
| `void vline(int x, int y, int length, Rgb fg, Border border = Border::Single)` | vertical line |
| `void box(const Rect& r, Rgb fg, Border border = Border::Single, const std::string& title = std::string(), Align titleAlign = Align::Left, std::uint8_t titleAttrs = Bold)` | a frame on the edge of r, optional title (`" Title "` looks best) |
| `void panel(const Rect& r, Rgb fg, Rgb bg, Border border = Border::Rounded, const std::string& title = std::string())` | frame plus background |
| `void shadow(const Rect& r)` | darkens the cells right of and below r |
| `void image(const Rect& r, const Image& image, PixelMode mode = PixelMode::HalfBlocks, Filter filter = Filter::Box, const DotOptions& dots = DotOptions())` | a picture scaled into r (cells); `dots` is for `PixelMode::Dots` only |
| `void bar(const Rect& r, double fraction, Rgb fg, Rgb bg)` | horizontal bar, `fraction` 0-1 of r filled, 1/8-cell resolution |
| `void columnBar(const Rect& r, double fraction, Rgb fg, Rgb bg)` | vertical bar from the bottom, 1/8-cell resolution |

### DotCanvas

A braille plotting canvas: 2 x 4 dots per cell, one colour per cell (the
last dot drawn), painted over the existing background.

```cpp
gfx::ui::DotCanvas dots(40, 10);          // 80 x 40 dots
dots.line(0, 39, 79, 0, gfx::hex(0x40d0ff));
dots.paint(painter, 0, 0);
```

| Member | Meaning |
|--------|---------|
| `DotCanvas(int columns = 0, int rows = 0)` | a canvas of that many cells |
| `void resize(int columns, int rows)` | new size, cleared |
| `void clear()` | no dots |
| `int columns() const`, `int rows() const` | size in cells |
| `int dotWidth() const`, `int dotHeight() const` | size in dots (`2 * columns`, `4 * rows`) |
| `void set(int x, int y, Rgb color)` | sets a dot (and the cell's colour) |
| `void unset(int x, int y)` | clears a dot |
| `bool get(int x, int y) const` | a dot is set |
| `void line(int x0, int y0, int x1, int y1, Rgb color)` | a line of dots |
| `void column(int x, int y0, int y1, Rgb color)` | every dot of column x between y0 and y1 (inclusive) |
| `void paint(Painter& painter, int x = 0, int y = 0, std::uint8_t attrs = Plain) const` | writes the cells that have dots at (x, y) of the painter, keeping backgrounds |

### renderLines

A Surface as plain lines of text, for printing to a pipe, a file or a
terminal without taking it over (no full-screen mode, no cursor moves).

```cpp
gfx::ui::Surface s(60, 12);
gfx::ui::Painter p(s);
p.box(p.bounds(), gfx::hex(0xffb000), gfx::ui::Border::Rounded, " Report ");
std::cout << gfx::ui::renderLines(s);
```

| Function | Meaning |
|----------|---------|
| `std::string renderLines(const Surface& surface, ColorMode mode = ColorMode::TrueColor, bool colors = true)` | one line per row ending in `"\n"`; colours and attributes as escape codes only when they change, reset at each line's end; `colors` false = characters only |

### Display

Turns a Surface into the escape sequences that update the terminal, sending
only the changed cells. `App` owns one; use it directly for programs without
an App.

```cpp
gfx::ui::Display display;          // truecolor
std::string out;
display.render(surface, out);
session.write(out);
```

| Member | Meaning |
|--------|---------|
| `explicit Display(ColorMode mode = ColorMode::TrueColor)` | a display |
| `void setColorMode(ColorMode mode)` | truecolor or nearest xterm-256 colour; a change repaints everything |
| `ColorMode colorMode() const` | the mode |
| `void render(const Surface& surface, std::string& out)` | appends the update (from the origin, row 1, column 1 by default): changed cells only (all on the first call, after a size change or `invalidate()`), in synchronized output; every code point filtered through `safeCodePoint()`; after a character of uncertain width the cursor is moved explicitly |
| `void invalidate()` | forget what the terminal shows |
| `void setOrigin(int x, int y)` | where the surface's top-left cell goes on the terminal (0-based column, row; default 0, 0): a picture inside another program's screen; a change redraws everything |
| `void setSynchronized(bool on)` | wrap each `render()` in `?2026h` … `?2026l` (default true); false for a program that wraps its whole frame itself |
| `void hideCursor()` | no cursor after the frame (default) |
| `void showCursor(int x, int y)` | cursor shown at (x, y), 0-based, after the frame |

### Extent

| Item | Meaning |
|------|---------|
| `struct Extent { int width, height; }` | a size in cells (preferred sizes) |
| `Extent extent(int width, int height)` | builds one |

### Size (layout sizes)

A size along one axis for `splitRows` / `splitColumns` and layouts.
(Not to be confused with `gfx::terminal::Size`.)

| Member | Meaning |
|--------|---------|
| `enum Kind { Fixed, Percent, Flex, Fit } kind` | the kind |
| `double value` | cells, percent or share |
| `int min, max` | limits in cells; 0 = none |
| `Size atLeast(int cells) const` | a copy with `min` |
| `Size atMost(int cells) const` | a copy with `max` |
| `Size fixed(int cells)` | exactly `cells` |
| `Size percent(double pct)` | `pct` % of the space |
| `Size flex(double share = 1)` | a share of what is left |
| `Size fit()` | the widget's `preferredSize()` (layouts only; `split*()` treats it as flex) |

### splitRows, splitColumns, centered

```cpp
std::vector<gfx::Rect> r = gfx::ui::splitRows(area, {gfx::ui::fixed(1), gfx::ui::flex(), gfx::ui::fixed(1)});
```

| Function | Meaning |
|----------|---------|
| `std::vector<Rect> splitRows(const Rect& r, const std::vector<Size>& sizes, int gap = 0)` | r split top to bottom; always `sizes.size()` rectangles covering r minus gaps; parts that do not fit get height 0 |
| `std::vector<Rect> splitColumns(const Rect& r, const std::vector<Size>& sizes, int gap = 0)` | the same left to right |
| `Rect centered(const Rect& outer, int width, int height)` | a rectangle of that size centred in `outer` (clipped) |

---

## widgets.h

Namespace `gfx::ui`. The App and the basic widgets. `using terminal::Event;`
makes `gfx::ui::Event` the same type as `gfx::terminal::Event`.

### Widget

The base class of every widget. The program owns widgets; the App, layouts
and containers keep pointers. A widget removes itself from its App when
destroyed. Full contract: [ADVANCED.md](ADVANCED.md#the-widget-contract).

```cpp
class Dot : public gfx::ui::Widget {
public:
    gfx::ui::Extent preferredSize(int, int) const { return gfx::ui::extent(1, 1); }
    void draw(gfx::ui::Painter& p, const gfx::Theme& t, bool) { p.put(0, 0, 0x25CF, t.accent); }
};
```

| Member | Meaning |
|--------|---------|
| `Widget()` | bounds empty, visible, enabled, no App |
| `virtual ~Widget()` | removes it from its App (do not destroy a widget from inside its own callback; defer with `app.after(0, ...)`) |
| `Rect bounds` | position and size in screen cells (set by a layout, `App::onLayout` or a container) |
| `bool visible` | hidden widgets are not drawn, get no events and collapse in layouts (default true) |
| `bool enabled` | disabled widgets are drawn dimmed and get no events (default true) |
| `std::string tooltip` | optional help text, shown at the right of a `StatusBar` while the widget has the focus |
| `virtual bool focusable() const` | takes the keyboard focus (default false; most controls: `enabled`) |
| `virtual bool focusOnClick() const` | a click gives it the focus (default `focusable()`; `Toolbar`: false) |
| `virtual Extent preferredSize(int availableWidth, int availableHeight) const` | wanted size in cells given the space on offer; 0 = no preference (default 0 x 0) |
| `virtual void draw(Painter& p, const Theme& theme, bool focused) = 0` | draws inside `p` (local coordinates, clipped to bounds) |
| `virtual bool handle(const Event& event)` | an event (mouse x / y local to bounds); true when used (default false) |
| `App* app() const` | the App it belongs to (null if none) |

### Tone

`enum class Tone { Normal, Good, Warn, Bad }`: the colour of a notice
(`App::notify`) or a value (`KeyValue`): theme accent/text, good, warn, bad.

### App

Owns the screen Surface and Display and the Theme; keeps the widgets (in a
normal layer and a popup layer), the keyboard focus, mouse capture, key
bindings, timers, notices, actions and dialogs; produces each frame.

```cpp
gfx::ui::App app(gfx::theme("cyan"));
gfx::ui::Button quit("Quit");
quit.onPress = [&]() { app.quit(); };
app.setLayout(gfx::ui::column().add(quit, gfx::ui::fit()));
app.bindKey('q', [&]() { app.quit(); });
app.run();
```

**Construction and theme**

| Member | Meaning |
|--------|---------|
| `explicit App(const Theme& theme = gfx::theme("amber"))` | an App with this theme |
| `~App()` | detaches every widget it was given (their `app()` becomes null): widgets may outlive the App |
| `void setTheme(const Theme& theme)` | changes the theme (next frame) |
| `const Theme& theme() const` | the theme |
| `void setColorMode(ColorMode mode)` | output colours: `TrueColor` (default) or `Palette256` |

**Widgets, popups and focus**

| Member | Meaning |
|--------|---------|
| `void add(Widget& widget)` | adds to the normal layer (drawn in order added, later on top); not owned; ignored if already added; with `autoFocus`, the first focusable widget (that takes clicks) gets the focus |
| `void remove(Widget& widget)` | removes it (from popups and focus too) |
| `void openPopup(Widget& widget, bool modal = false)` | shows a popup on top (set its bounds first); it gets the focus and every key; a click outside closes it unless modal; modal ones darken the screen |
| `void closePopup(Widget& widget)` | closes it; the focus returns to the widget that had it when the popup opened (by pick, Esc or click outside) |
| `void adopt(Widget& widget)` | gives a widget this App (focus, popups, timers, theme) without adding it to the drawn list: for containers that draw their own children (Form, ScrollView, yours) |
| `bool popupOpen() const` | any popup open |
| `bool attached(const Widget* widget) const` | `widget` is added, adopted or a popup of this App; only compares the pointer (safe for a widget that may be gone) |
| `void focus(Widget& widget)` | focuses it (if focusable) |
| `void clearFocus()` | no widget focused: keys go to bindings, actions, `onUnhandled` |
| `Widget* focused() const` | the focused widget or null |
| `bool autoFocus` | `add()` focuses the first focusable widget (default true) |
| `void focusNext(bool backwards = false)` | as Tab / Shift+Tab (visible, enabled, focusable widgets with non-empty bounds, in order added) |
| `const std::vector<Widget*>& widgets() const` | the normal layer, in drawing order |

Callbacks (`onPress`, `onPick`, `onClose`, actions, timers, key bindings)
run on a copy of the `std::function`: they may replace themselves, open
dialogs, add or cancel timers, replace actions, or clear a Form / Toolbar.

**Keys and events**

| Member | Meaning |
|--------|---------|
| `void bindKey(int key, std::function<void()> action, bool ctrl = false, bool alt = false)` | a global key, checked after the focused widget declined it (key, ctrl and alt must match exactly) |
| `std::function<void(const Event&)> onUnhandled` | called with every event nobody used (optional) |
| `std::function<bool(const Event&)> eventFilter` | sees every event first; return true to swallow it (optional) |
| `bool dispatch(const Event& event)` | routes one event (key, mouse, resize); true if used |

**Layout and drawing**

| Member | Meaning |
|--------|---------|
| `void relayout()` | calls `onLayout` again on the next frame |
| `std::function<void(const Rect& screen)> onLayout` | called with the screen rectangle when the size changes (hand placement) |
| `std::function<void(Painter& p)> onDrawBackground` | called each frame before the widgets are drawn |
| `std::function<void(Painter& p)> onDrawOverlay` | called each frame after everything (overlays) |
| `void setLayout(const Layout& root)` | a layout tree (layout.h) applied to the screen every frame; its widgets are added in tree order; widgets of a previous tree that are not in the new one are removed |
| `void setScreenSize(int columns, int rows)` | a fixed screen size (offscreen use, tests); 0 x 0 = the terminal's |
| `Rect screen() const` | the screen rectangle |
| `void frame(std::string& out)` | runs timers, lays out, draws everything and appends the terminal update to `out` |
| `void invalidate()` | forget what the terminal shows (repaint all next frame) |
| `Surface& surface()` | the cells of the last frame |
| `Display& display()` | the display |
| `void setCursor(int x, int y)` | text fields: show the terminal cursor at screen (x, y) this frame |

**Running**

| Member | Meaning |
|--------|---------|
| `void run(terminal::Session& session, int fps = 30, std::function<void()> onTick = ...)` | main loop on your session: frames at `fps`, events in between, `onTick` before every frame; returns after `quit()` or Ctrl+C |
| `void run(int fps = 30, std::function<void()> onTick = ...)` | the same with a session of its own (alternate screen, mouse on, restored on return) |
| `bool mouseMotion` | `run()` without a Session also reports pointer movement with no button held (hover, `MouseAction::Move`; default false) |
| `void quit()` | ends `run()` |
| `bool quitting() const` | `quit()` was called |

**Time and timers**

| Member | Meaning |
|--------|---------|
| `double now() const` | monotonic seconds, or the time source's |
| `void setTimeSource(std::function<double()> source)` | a clock of your own (tests); existing timers keep their time left on the new clock |
| `int every(double seconds, std::function<void()> action)` | repeating timer (first run after `seconds`); returns an id |
| `int after(double seconds, std::function<void()> action)` | one-shot timer; returns an id |
| `void cancelTimer(int id)` | stops a timer |

**Notices**

| Member | Meaning |
|--------|---------|
| `void notify(const std::string& text, double seconds = 4, Tone tone = Tone::Normal)` | a short message: at the left of a `StatusBar`, or as a toast at the bottom right |
| `bool noticeActive() const` | a notice is showing |
| `const std::string& notice() const` | its text |
| `Tone noticeTone() const` | its tone |
| `void noticeShown()` | called by a StatusBar that showed the notice (no toast then) |

**Actions and dialogs**

| Member | Meaning |
|--------|---------|
| `Actions& actions()` | the action registry (actions.h; include it or `tui.h`) |
| `bool trigger(const std::string& id)` | runs an action; false if unknown or disabled |
| `void message(const std::string& title, const std::string& text, std::function<void()> onClose = ...)` | modal message box with OK |
| `void ask(const std::string& title, const std::string& label, const std::string& initial, std::function<void(const std::string&)> onOk, const std::string& hint = "", std::function<std::string(const std::string&)> validate = ...)` | modal one-line input; `validate` returns an error text to keep it open, `""` to accept |
| `void confirm(const std::string& title, const std::string& text, std::function<void()> onYes, const std::string& yes = "Yes", const std::string& no = "No")` | modal Yes / No (No selected first); `onYes` on Yes |

### Label

One line of text (or several with `wrap`).

```cpp
gfx::ui::Label title("Status", gfx::Align::Center);
title.setAttrs(gfx::ui::Bold).setColor(gfx::hex(0xffd000));
```

| Member | Meaning |
|--------|---------|
| `explicit Label(const std::string& text = "", Align align = Align::Left)` | |
| `std::string text` | the text |
| `Align align` | alignment (single line) |
| `bool wrap` | word-wrap over several rows (default false) |
| `bool useColor`, `Rgb color` | a fixed colour instead of the theme's text colour |
| `std::uint8_t attrs` | text attributes (default Plain) |
| `setText(s)`, `setAlign(a)`, `setWrap(on = true)`, `setColor(c)`, `setAttrs(a)` | chainable setters |
| Widget overrides | `preferredSize` (text width x 1, or the wrapped lines at the width), `draw` |

### Panel

A titled frame; children go inside `inner()` (or use `framed(panel, layout)`).

```cpp
gfx::ui::Panel box("Settings", gfx::ui::Border::Rounded);
app.setLayout(gfx::ui::framed(box, gfx::ui::column().add(form)));
```

| Member | Meaning |
|--------|---------|
| `explicit Panel(const std::string& title = "", Border border = Border::Rounded)` | |
| `std::string title` | shown on the top border |
| `Border border` | frame style |
| `bool filled` | paint the theme's panel colour inside (default true) |
| `std::function<void()> onTitleClick` | a click on the top border (optional) |
| `Rect inner() const` | `bounds` minus the frame |
| `setTitle(s)` | chainable |
| Widget overrides | `draw`, `handle` |

### Separator

| Member | Meaning |
|--------|---------|
| `explicit Separator(bool vertical = false)` | a line across (or down) its bounds |
| `bool vertical` | direction |
| Widget overrides | `preferredSize` (1 thick), `draw` |

### Splitter

A bar the mouse drags to share space between two panes; place it with
`split(splitter, first, second)` (layout.h). It draws a line with a grip
(`═` or `║`) in its middle, lit while dragged.

| Member | Meaning |
|--------|---------|
| `explicit Splitter(bool vertical = false)` | `vertical`: panes side by side, the bar a column dragged left / right; else one above the other, the bar a row dragged up / down |
| `bool onBorder` | default false. True: the bar takes no cell of its own but lies on the first pane's last row (column), the bottom (right) border of a framed panel; only its grip is drawn until dragged |
| `double fraction` | the first pane's share of the room (the area less the bar), 0 … 1; default 0.5; NaN or out of range = 0.5 |
| `int minFirst, minSecond` | cells each pane keeps (default 3) |
| `std::function<void(double)> onChange` | runs when a drag ends with a new fraction (save it) |
| `bool dragging() const` | while the left button holds it |
| `int firstLength(int room) const` | the first pane's length for `room` cells |
| Widget overrides | `preferredSize` (1 thick, 0 on a border), `draw`, `handle` (left press, drag, release; other buttons and the wheel are not used) |

### StatusBar

One row of segments, left-aligned then right-aligned; shows App notices at
its left.

```cpp
gfx::ui::StatusBar status;
status.addLeft("Ready");
status.addRight("F1 help");
```

| Member | Meaning |
|--------|---------|
| `struct Segment { std::string text; Rgb fg, bg; bool useColors; }` | a segment (`useColors` false = theme colours) |
| `std::vector<Segment> left, right` | the segments |
| `bool showNotices` | show `App::notify` notices at the left (default true) |
| `bool showTooltips` | show the focused widget's `tooltip` at the right (default true) |
| `StatusBar()` | |
| `void clear()` | removes every segment |
| `void addLeft(const std::string& text)`, `addLeft(text, Rgb fg, Rgb bg)` | a left segment |
| `void addRight(const std::string& text)`, `addRight(text, Rgb fg, Rgb bg)` | a right segment |
| Widget overrides | `preferredSize` (full width x 1), `draw` |

### Led

`● label`: on (coloured) or off (dim).

| Member | Meaning |
|--------|---------|
| `explicit Led(const std::string& label = "")` | |
| `std::string label` | |
| `bool on` | lit (default false) |
| `bool useColor`, `Rgb color` | a fixed colour when lit (default: theme good) |
| `setOn(b)`, `setColor(c)` | chainable |
| Widget overrides | `preferredSize`, `draw` |

### Spinner

An activity indicator (braille animation) with an optional label.

| Member | Meaning |
|--------|---------|
| `Spinner()` | |
| `std::string label` | right of the spinner |
| `bool active` | animating (default true); advances every frame |
| Widget overrides | `draw` |

### ProgressBar

| Member | Meaning |
|--------|---------|
| `ProgressBar()` | |
| `double value` | 0-1 |
| `bool showPercent` | the percentage at the right (default true) |
| `std::string label` | left of the bar |
| `setValue(v)` | chainable |
| Widget overrides | `preferredSize` (height 1), `draw` |

### Meter

A level bar with colour zones, peak hold and a scale (S-meters, VU meters).

```cpp
gfx::ui::Meter cpu;
cpu.setLabel("CPU").setRange(0, 100).setZones(70, 90);
cpu.update(load);                   // each frame: value + falling peak
```

| Member | Meaning |
|--------|---------|
| `Meter()` | range 0-1, no zones, no peak, segmented |
| `double min, max` | value range (default 0, 1) |
| `double value` | current level |
| `double peak` | peak marker (NaN = none) |
| `double warnAt, badAt` | zone starts (values); NaN = none |
| `std::string label` | left of the bar |
| `std::string valueText` | right of the bar |
| `std::vector<std::pair<double, std::string> > scale` | marks on the row below the bar (when height >= 2) |
| `bool segmented` | `▮▮▮` blocks (default true) or a smooth bar |
| `void update(double newValue, double decayPerCall = 0.5)` | sets the value; the peak jumps up and falls by `decayPerCall` per call |
| `setRange(lo, hi)`, `setZones(warn, bad)`, `setLabel(s)` | chainable |
| Widget overrides | `preferredSize` (1 row, 2 with a scale), `draw` |

### Sparkline

| Member | Meaning |
|--------|---------|
| `Sparkline()` | |
| `std::vector<double> values` | newest last; drawn right-aligned |
| `double min, max` | range; equal = automatic (default 0, 0) |
| `bool useColor`, `Rgb color` | a fixed colour (default theme accent) |
| `void push(double v, size_t keep = 256)` | appends, keeping the last `keep` |
| Widget overrides | `preferredSize` (height 1), `draw` (uses every row it has) |

### BarChart

| Member | Meaning |
|--------|---------|
| `BarChart()` | |
| `struct Bar { std::string label; double value; Rgb color; bool useColor; }` | one bar: `Bar(label, value)` in the theme's accent, `Bar(label, value, color)` in its own colour; `{label, value}` still works |
| `std::vector<Bar> bars` | the bars |
| `double min, max` | range; equal = automatic |
| `int barWidth, gap` | cells per bar and between bars (default 2, 1) |
| `double reference` | a dim dotted tick in every gap at this value (a threshold); NaN (default) = none; never drawn over a bar |
| Widget overrides | `draw` |

### Plot

Line / area chart in braille dots with axes, grid, several series, markers
and bands.

```cpp
gfx::ui::Plot plot;
plot.setXRange(0, 100).setYRange(-100, 0);
plot.series.push_back(gfx::ui::Plot::Series(data, true));                    // theme accent, filled
plot.series.push_back(gfx::ui::Plot::Series(other, gfx::hex(0x40d0ff)));     // own colour
plot.markers.push_back(gfx::ui::Plot::Marker(30, gfx::hex(0xff4060), "tuned"));
plot.bands.push_back(gfx::ui::Plot::BandArea(60, 80, gfx::hex(0x203040)));
plot.onMouse = [&](double x, double y, const gfx::ui::Event& e) { tune(x); };
```

| Member | Meaning |
|--------|---------|
| `Plot()` | x 0-1, automatic y, axes and grid on, 4 x 4 ticks, peak-preserving |
| `struct Series { std::vector<double> y; Rgb color; bool fill; bool useColor; }` | values spread evenly over [xMin, xMax]; `fill` shades down to the bottom; `useColor` false = theme accent |
| `Series()` | no values, white, not filled, theme colour |
| `Series(const std::vector<double>& values, bool filled = false)` | theme accent colour |
| `Series(const std::vector<double>& values, Rgb c, bool filled = false)` | colour `c` (`useColor` true) |
| `struct Marker { double x; Rgb color; std::string label; }` | a vertical line at x with an optional label on top |
| `Marker(double atX = 0, Rgb c = rgb(255, 255, 255), const std::string& text = "")` | `= {x, colour, label}` also works |
| `struct BandArea { double x0, x1; Rgb color; }` | a shaded background between x0 and x1 |
| `BandArea(double from = 0, double to = 0, Rgb c = rgb(64, 64, 64))` | `= {x0, x1, colour}` also works |
| `struct Span { double x0, x1; Rgb color; std::string label; }` | a labelled stretch of x in the spans' strip |
| `Span(double from = 0, double to = 0, Rgb c = rgb(64, 64, 64), const std::string& text = "")` | |
| `std::vector<Series> series` | |
| `std::vector<Marker> markers` | |
| `std::vector<BandArea> bands` | |
| `std::vector<Span> spans` | one row at the top of the plot area: each span its colour, its label centred when it fits (black or white ink by the colour's luminance); later spans over earlier ones; drawn under the markers (a band plan) |
| `bool spansAtBottom` | the strip on the bottom row instead (default false) |
| `bool markerLabelsAtBottom` | marker labels on the bottom row (default false); a label moves one row inwards when the strip is on its edge |
| `enum class Style { AsSeries, Line, Filled, Shaded, Ascii, AsciiLine, Dots }` | how the series are drawn (below) |
| `Style style` | `AsSeries` (default): each series by its `fill`; `Line`: every series a thin dotted line; `Filled`: every series filled with dots; `Shaded`: a thin dotted line over a soft glow of its own colour for series with `fill` (the cells' background, only under the line, 45 % of the colour at the top of the plot to 5 % at the floor, blended into the theme); `Ascii`: the same glow under a plain ASCII line (`'` `-` `_` by the height in the cell, `|` on steep steps; no braille); `AsciiLine`: the ASCII line alone, background untouched; `Dots`: the thin dotted line over a halftone of braille dots for every series with fill (a 4 x 4 Bayer screen, denser and brighter higher up), the background untouched |
| `double xMin, xMax` | x range (default 0, 1) |
| `double yMin, yMax` | y range; equal = automatic (default 0, 0) |
| `bool showAxes, showGrid` | axis labels left and bottom; grid lines (default true) |
| `int xTicks, yTicks` | grid divisions (default 4) |
| `std::function<std::string(double)> formatX, formatY` | axis label text |
| `bool maxDecimation` | with more points than dots, each dot column shows the maximum (spectra) (default true) |
| `bool symmetric` | automatic range: -m..+m around 0 with 15 % headroom (oscilloscopes) (default false) |
| `double rangeFall` | automatic range: 0 = follow at once (default); else grows at once and shrinks by this fraction per frame |
| `double minSpan` | automatic range: never narrower than this (default 0) |
| `setXRange(lo, hi)`, `setYRange(lo, hi)` | chainable |
| `Plot& setAutoRange(bool symmetricAroundZero = false, double fall = 0.05, double minimumSpan = 0)` | automatic y range with those options |
| `std::function<void(double x, double y, const Event& e)> onMouse` | clicks / drags / wheel on the plot area, with the values under the pointer |
| `Rect plotArea() const` | the area inside the axes, widget-local cells |
| `double xAt(int column) const` | x value at a local column |
| `int columnOf(double x) const` | local column of an x value |
| Widget overrides | `draw`, `handle` |

### Waterfall

A scrolling spectrogram: each `addRow()` pushes a line at the top, coloured
through a colormap between `low` and `high`.

```cpp
gfx::ui::Waterfall wf;
wf.low = -110;  wf.high = -30;
wf.keepRows = 500;                       // keep raw rows for exports
wf.addRow(std::vector<float>(bins.begin(), bins.end()));
```

**Row marks.** A line across a row (`markRow`) and short labels on a row
(`labelRow`) belong to that row: they scroll down with it and drop off the
bottom with it. `rowsAgo` puts them on an older row (0 = the newest), for
things known a little after their moment (a decode written at the end of its
slot). Label text is drawn exactly as given (never parsed; no control
character can reach a cell), in its colour over the theme's background.

```cpp
wf.addRow(row);
wf.markRow(theme.dim);                            // a line: a slot begins here
wf.labelRow(1234.0 / 3000, "K1ABC", theme.good, 12);  // on the row 12 rows back
```

**Scale.** With `showScale` the top cell row is a scale, `scaleTicks`
divisions from `scaleMin` to `scaleMax`, each label from `formatScale`
(centred on its tick; the first at the left edge, the last ending at the
right edge; one that would touch another is left out); the picture is under it.

| Member | Meaning |
|--------|---------|
| `Waterfall()` | low -110, high -30, theme colormap |
| `double low, high` | value range mapped to the colormap |
| `bool useThemeMap` | theme colormap (default true) or `map` |
| `Colormap map` | used when `!useThemeMap` |
| `std::vector<Plot::Marker> markers` | vertical lines (x as a fraction 0-1) |
| `std::function<void(double fraction, const Event& e)> onMouse` | mouse events with x as 0-1 |
| `void addRow(const std::vector<float>& values)` | a new row (any number of bins, spread over the width; max per pixel when reducing); 2 rows per cell. Rows added before the widget has a size are kept and drawn when it gets one; kept rows are redrawn sharply after a resize |
| `void clear()` | |
| `const Image& history() const` | the drawn picture: one pixel per column, two per cell row, newest at the top |
| `size_t keepRows` | raw rows kept for exports (default 0) |
| `const std::deque<std::vector<float> >& rows() const` | the kept raw rows, newest first |
| `bool markRow(Rgb color, int rowsAgo = 0)` | a line across that row (one pixel row: half a cell); false when the row is not in the picture (none added yet, or scrolled off) |
| `bool labelRow(double x, const std::string& text, Rgb color, int rowsAgo = 0)` | `text` on that row's cell from x (0-1 of the width), cut at the right edge; false when the row is not in the picture, x is outside 0-1 (or NaN) or the text is empty |
| `void clearMarks()`, `size_t markCount() const` | `clear()` also drops the marks |
| `size_t maxMarks` | marks kept at most, the oldest dropped (default 512) |
| `bool showScale` | the top cell row is a scale (default false) |
| `double scaleMin, scaleMax`, `int scaleTicks` | the scale's range and divisions (default 0, 1, 4) |
| `std::function<std::string(double)> formatScale` | a tick's label (default `"%g"`) |
| Widget overrides | `draw`, `handle` |

### BigText

Large text from the built-in bitmap fonts (clocks, frequency displays).

```cpp
gfx::ui::BigText freq("14.074");
freq.font = gfx::Font::Font5x7;  freq.mode = gfx::ui::PixelMode::HalfBlocks;
```

| Member | Meaning |
|--------|---------|
| `explicit BigText(const std::string& text = "")` | Font3x5 in Quadrants (2 cells per character, 3 rows) |
| `std::string text` | |
| `Font font` | `Font3x5` (default) or `Font5x7` (6 x 4 cells per character in HalfBlocks) |
| `int scale` | every font pixel `scale` x `scale` (default 1; 1 ... `kMaxScale` = 8, outside: the nearest): Font5x7 at 2 in HalfBlocks is 12 x 8 cells per character |
| `PixelMode mode` | default `Quadrants` |
| `Align align` | default Left |
| `bool useColor`, `Rgb color` | a fixed colour (default theme accent) |
| `void measure(int& width, int& height) const` | cells needed |
| `setText(s)` | chainable |
| Widget overrides | `preferredSize` (= measure), `draw` |

### SegmentDisplay

Digits as an old seven-segment LCD: dark segments on grey-green glass, the unlit segments
faintly visible, points between the digits. Every segment is a separate bar (the corners stay
glass), as on a real LCD; digits under 5 columns join the corners to stay legible. Any size: `digitWidth` x `digitHeight`; big digits (7 x 7 and more)
get bars two thick.

```cpp
gfx::ui::SegmentDisplay dial("  14.074.000");   // ' ' = an unlit digit (its ghost 8 shows)
dial.digitWidth = 6;
dial.digitHeight = 5;
```

| Member | Meaning |
|--------|---------|
| `explicit SegmentDisplay(const std::string& text = "")` | |
| `std::string text` | digits, `-`, `.`, ` ` (others: unlit) |
| `int digitWidth` | columns per digit, at least 3 (default 3); each digit also has a gap column, each point its width plus one |
| `int digitHeight` | rows, at least 3 (default 3): a margin pixel row on top and (4 rows and more) one at the bottom, the digit between; the middle bar is a row thicker when that keeps the upper and lower sides equal |
| `std::string unit` | text on the glass after the digits, on the last row (`"MHz"`; default none) |
| `Rgb glass, lit, ghost` | background, lit segments, unlit segments |
| `int columnsFor(const std::string& s) const` | columns `s` takes (the unit and its margin included) |
| `static int segments(char c)` | bits a (0) … g (6) lit for `c` |
| Widget overrides | `preferredSize` (= columnsFor(text) x digitHeight), `draw` |

### ImageView

| Member | Meaning |
|--------|---------|
| `ImageView()` | |
| `Image image` | the picture |
| `PixelMode mode` | default HalfBlocks |
| `Filter filter` | default Box |
| `bool keepAspect` | keep the proportions, centred (default true) |
| `DotOptions dots` | for `PixelMode::Dots`: threshold, dithering, invert |
| Widget overrides | `draw` |

### Button

```cpp
gfx::ui::Button save("Save");
save.onPress = [&]() { doSave(); };
```

| Member | Meaning |
|--------|---------|
| `explicit Button(const std::string& label = "")` | |
| `std::string label` | |
| `bool active` | drawn highlighted (toggle buttons, mode selectors) |
| `bool brackets` | `"[ label ]"` (default true) or `" label "` |
| `bool padded` | plain labels: a space each side (default true); false: the label alone, e.g. a 3-column `"[-]"` |
| `bool solid` | a button's colour even when idle (the accent, toned down; default false) |
| `std::function<void()> onPress` | Enter, Space, or a click released on it |
| `setLabel(s)`, `setOnPress(f)` | chainable |
| Widget overrides | `preferredSize` (label + 4, + 2 or + 0 x 1), `focusable` (= enabled), `draw`, `handle` |

### Toggle

A check box `[✔] label`.

| Member | Meaning |
|--------|---------|
| `explicit Toggle(const std::string& label = "", bool checked = false)` | |
| `std::string label` | |
| `bool checked` | |
| `std::function<void(bool)> onChange` | after Space / Enter / a click |
| `setChecked(b)`, `setOnChange(f)` | chainable (`setChecked` does not call onChange) |
| Widget overrides | `preferredSize`, `focusable`, `draw`, `handle` |

### RadioGroup

One choice of several: segmented buttons (default) or a vertical list.

```cpp
gfx::ui::RadioGroup mode;
mode.setOptions({"AM", "FM", "USB"}).setSelected(1).setOnChange([&](int i) { setMode(i); });
```

| Member | Meaning |
|--------|---------|
| `RadioGroup()` | |
| `std::vector<std::string> options` | |
| `std::vector<bool> disabled` | per option (optional, same size) |
| `int selected` | default 0 |
| `bool vertical` | a vertical list of `(•)` options (default false) |
| `std::function<void(int)> onChange` | |
| `setOptions(o)`, `setSelected(i)`, `setOnChange(f)` | chainable |
| `int optionAt(int x, int y) const` | option under a local position (-1 none) |
| Widget overrides | `preferredSize`, `focusable`, `draw`, `handle` |

### Slider

```cpp
gfx::ui::Slider volume("Volume", 0, 100, 50);
volume.setStep(5).setFormat([](double v) { return std::to_string(int(v)) + "%"; });
```

| Member | Meaning |
|--------|---------|
| `Slider(const std::string& label = "", double min = 0, double max = 1, double value = 0)` | |
| `std::string label` | |
| `double min, max, value` | |
| `double step` | per key / wheel notch; 0 (default) = range / 50; Shift = 10 steps |
| `int labelWidth` | columns for the label (0 = its length + 1) |
| `std::function<std::string(double)> format` | value text (default `"%g"`: 100, 0.75) |
| `std::function<void(double)> onChange` | |
| `setRange(lo, hi)`, `setValue(v)`, `setStep(s)`, `setFormat(f)`, `setOnChange(f)` | chainable (`setValue` does not call onChange) |
| `void set(double v)` | sets the value clamped, calls onChange when it changed |
| Widget overrides | `preferredSize` (height 1), `focusable`, `draw`, `handle` |

### TextInput

A one-line editor: ←/→, Home/End, Backspace/Delete, typing; Enter submits,
Esc cancels.

```cpp
gfx::ui::TextInput host("host name");
host.label = "Host:";
host.onSubmit = [&](const std::string& s) { connect(s); };
```

| Member | Meaning |
|--------|---------|
| `explicit TextInput(const std::string& placeholder = "")` | |
| `std::string text` | the content (use `setText` to move the cursor too) |
| `std::string placeholder` | shown dim while empty |
| `std::string label` | drawn before the field |
| `size_t maxLength` | in code points (0 = no limit) |
| `std::function<bool(std::uint32_t)> accept` | filters typed characters (optional) |
| `std::function<void(const std::string&)> onSubmit` | Enter |
| `std::function<void()> onCancel` | Esc |
| `std::function<void(const std::string&)> onChange` | after every edit |
| `void setText(const std::string& s)` | replaces the text, cursor at the end |
| `size_t cursor() const` | cursor position in code points |
| Widget overrides | `preferredSize` (height 1), `focusable`, `draw`, `handle` |

### ListBox

| Member | Meaning |
|--------|---------|
| `ListBox()` | no selection, no border |
| `struct Item { std::string text; std::string right; bool useColor; Rgb color; }` | `right`: right-aligned extra text |
| `std::vector<Item> items` | |
| `int selected` | -1 = none |
| `bool border` | a frame with `title` |
| `std::string title` | |
| `std::function<void(int)> onSelect` | selection moved |
| `std::function<void(int)> onActivate` | Enter, double click, or a click on the selected item |
| `void setItems(const std::vector<std::string>& texts)` | replaces the items |
| `void ensureVisible()` | scrolls to the selection |
| Widget overrides | `focusable`, `draw`, `handle` |

### Table

A table with a header, sortable columns, selection and scrolling.

```cpp
gfx::ui::Table files;
files.addColumn("Name", -1);
files.addColumn("Size", 8, gfx::Align::Right);
files.addColumn("Path");
files.rows.push_back({"a.txt", "12 kB", "/tmp/a.txt"});
files.sortBy(1, false);
```

| Member | Meaning |
|--------|---------|
| `Table()` | border on, sortable, auto sort, unsorted |
| `struct Column` | see below |
| `Column(const std::string& title = "", int width = 0, Align align = Align::Left)` | |
| `Column::title` | header text |
| `Column::width` | > 0 fixed cells; 0 a share of what fixed and fitted columns leave; -1 fit to the widest of title (+ sort indicator) and cells |
| `Column::align` | title and cells (default Left) |
| `Column::sortable` | a header click sorts by it (default true) |
| `Column::less` | `std::function<bool(const std::string&, const std::string&)>` cell order (optional; default: numbers by value when both start with a number, else case-insensitive text; numbers before text) |
| `std::vector<Column> columns` | |
| `std::vector<std::vector<std::string> > rows` | the cells |
| `int selected` | selected row (-1 = none) |
| `bool border` | rounded frame with the title (default true) |
| `std::string title` | |
| `std::function<void(int)> onSelect` | selection moved |
| `std::function<void(int)> onActivate` | Enter / Space / click on the selected row |
| `bool sortable` | header clicks and `<` `>` `/` keys sort (default true) |
| `bool autoSort` | the table reorders `rows` itself (default true); false: only `sortColumn` / `sortAscending` change and `onSort` is called |
| `int sortColumn` | -1 = unsorted (default); while >= 0 rows are kept sorted when drawn |
| `bool sortAscending` | default true |
| `std::function<void(int column, bool ascending)> onSort` | after a sort change |
| `void addColumn(const std::string& title, int width = 0, Align align = Align::Left)` | |
| `void sortBy(int column, bool ascending = true)` | sorts (-1 = unsorted; out of range ignored) and calls onSort |
| `Table& setColumnWidth(int column, int width)` | chainable |
| `setSortable(on = true)`, `setOnSort(f)` | chainable |
| `std::vector<Rect> columnRects() const` | where each column is (local cells, header row) |
| `int columnAt(int x) const` | column under a local x (-1 none) |
| Widget overrides | `preferredSize` (column widths x header + rows + border), `focusable`, `draw`, `handle` |

Keys: ↑/↓, PgUp/PgDn, Home/End move; `<` / `>` move the sort column; `/`
reverses it.

### Tabs

A row of tabs; ←/→ or a click select; optionally closable.

| Member | Meaning |
|--------|---------|
| `Tabs()` | selected 0, not closable, remove on close |
| `std::vector<std::string> tabs` | the names |
| `int selected` | |
| `bool closable` | a `×` on every tab; also Delete or Ctrl+W on the selected tab |
| `bool removeOnClose` | true: removed from `tabs` before onClose; false: only onClose |
| `std::function<void(int)> onChange` | selected tab changed |
| `std::function<void(int)> onClose` | tab `index` was closed |
| `setClosable(on = true)`, `setOnClose(f)` | chainable |
| `void close(int index)` | as if its `×` was clicked |
| Widget overrides | `preferredSize` (one row; give height 2 for a line under the tabs), `focusable`, `draw`, `handle` |

### Menu

A popup menu with shortcuts and ✓ marks. Fill it (or use `fillMenu`), place
it, open it with `App::openPopup`.

```cpp
gfx::ui::Menu menu;
menu.addItem("Open", "Ctrl+O");
menu.addSeparator();
menu.addItem("Grid", "g", gridOn);
menu.onPick = [&](int i) { ... };
menu.place(x, y, app.screen());
app.openPopup(menu);
```

| Member | Meaning |
|--------|---------|
| `Menu()` | |
| `struct Item { std::string text; std::string shortcut; bool separator; bool disabled; bool checked; }` | |
| `std::vector<Item> items` | |
| `int selected` | |
| `std::string title` | |
| `std::function<void(int)> onPick` | item index; the menu closes itself first |
| `void addItem(const std::string& text, const std::string& shortcut = "", bool checked = false)` | |
| `void addSeparator()` | |
| `void place(int x, int y, const Rect& screen)` | sets bounds to fit the items at (x, y), inside `screen` |
| Widget overrides | `focusable` (true), `draw`, `handle` |

### Dialog

A modal message box with buttons. `App::message` and `App::confirm` use it.

| Member | Meaning |
|--------|---------|
| `Dialog()` | buttons `{"OK"}` |
| `std::string title, message` | |
| `std::vector<std::string> buttons` | |
| `int selected` | highlighted button |
| `std::function<void(int)> onClose` | button index (-1 = Esc) |
| `void place(const Rect& screen, int width = 50)` | centres itself, height fitting the text |
| Widget overrides | `focusable` (true), `draw`, `handle` (←/→ or Tab choose, Enter, Esc) |

---

## layout.h

Layouts: where widgets go, described once as a tree and applied every
frame by the App. Rules in [ADVANCED.md](ADVANCED.md#the-layout-engine).

### Layout

A cheap handle: copies share the same node.

```cpp
using namespace gfx::ui;
app.setLayout(column()
    .add(toolbar, fit())
    .add(row().gap(1).add(chart, flex()).add(side, fixed(30)), flex())
    .add(status, fixed(1)));
```

| Member | Meaning |
|--------|---------|
| `enum class Kind { Spacer, Widget, Column, Row, Stack, Overlay, Grid, Framed, Responsive }` | node kinds |
| `Layout()` | an empty spacer |
| `Layout(Widget& widget)` | a widget node (implicit, so `add(widget)` works) |
| `Layout& add(const Layout& child, Size size = flex())` | adds a child; the size is along a column's height / a row's width (ignored by other kinds) |
| `Layout& gap(int cells)` | cells between children |
| `Layout& padding(int cells)` | empty cells inside every edge |
| `Layout& padding(int top, int right, int bottom, int left)` | per edge |
| `Layout& showIf(std::function<bool()> condition)` | collapsed while it returns false |
| `Layout& page(std::function<int()> index)` | `stack()`: which child to show (default 0) |
| `Layout& when(int minWidth, const Layout& node)` | `responsive()`: a choice for widths >= minWidth (first fitting wins) |
| `Layout& otherwise(const Layout& node)` | `responsive()`: the fallback |
| `void apply(const Rect& r) const` | places every widget of the tree inside r (others get empty bounds) |
| `Extent preferredSize(int availableWidth, int availableHeight) const` | the tree's preferred size |
| `bool collapsed() const` | nothing in it would take space now |
| `void widgets(std::vector<Widget*>& out) const` | every widget in tree order |
| `Kind kind() const` | |
| `struct Node` | internal |

### node functions

| Function | Meaning |
|----------|---------|
| `Layout column()` | children top to bottom |
| `Layout row()` | children left to right |
| `Layout stack()` | children on top of each other, one shown (`page()`) |
| `Layout overlay()` | every child gets the whole rectangle |
| `Layout grid(int columns)` | children row by row in equal cells |
| `Layout framed(Panel& panel, const Layout& inner)` | the panel gets the rectangle, `inner` its inside |
| `Layout responsive()` | `.when(...)` / `.otherwise(...)` by width |
| `Layout split(Splitter& s, const Layout& first, const Layout& second)` | two panes and a bar the mouse drags between them (`s.vertical`: side by side); one pane collapsed: the other gets all, no bar |
| `Layout spacer()` | empty space |

---

## actions.h

Actions: commands written once, reachable by key, menu and toolbar.
Internals: [ADVANCED.md](ADVANCED.md#actions-internals).

### KeyChord

| Member | Meaning |
|--------|---------|
| `int key` | a Unicode character or a `terminal::Key` |
| `bool ctrl, alt, shift` | modifiers (`shift` false: printable keys match with or without Shift, special keys only without) |

### Action

| Member | Meaning |
|--------|---------|
| `Action()` | |
| `std::string id` | |
| `std::string label` | menus, buttons, help |
| `std::function<std::string()> labelFn` | a label that changes (optional) |
| `std::vector<KeyChord> keys` | none, one or several |
| `std::string keyText` | text shown for the keys (default: the first key's name) |
| `std::function<void()> run` | |
| `std::function<bool()> checked` | a ✓ in menus (optional) |
| `std::function<bool()> enabled` | false: dimmed, keys ignored (optional) |
| `std::string group` | heading in help texts |
| `std::string help` | a longer line for help texts |
| `std::string currentLabel() const` | `labelFn()` or `label` |
| `bool isChecked() const` | `checked` set and true |
| `bool isEnabled() const` | `enabled` unset or true |
| `std::string shortcut() const` | `"Ctrl+S"`, `"F1"`, `"→"` ... (`keyText`, else the first key's name) |

### ActionRef

A chainable handle returned by `Actions::add`.

```cpp
app.actions().add("file.save", "Save", [&]() { save(); })
             .ctrlKey('s').key(gfx::terminal::KeyF2)
             .enabled([&]() { return dirty; }).group("File");
```

| Member | Meaning |
|--------|---------|
| `explicit ActionRef(Action* a)` | |
| `ActionRef& key(int key, const std::string& text = "")` | a key; `text` (if given and none set yet) sets how keys are shown |
| `ActionRef& ctrlKey(int key)` | Ctrl+key |
| `ActionRef& altKey(int key)` | Alt+key |
| `ActionRef& shiftKey(int key)` | Shift+key (arrows, F-keys ...) |
| `ActionRef& keyText(const std::string& text)` | how the keys are shown (`"Enter, f"`) |
| `ActionRef& label(std::function<std::string()> fn)` | a changing label |
| `ActionRef& checked(std::function<bool()> fn)` | |
| `ActionRef& enabled(std::function<bool()> fn)` | |
| `ActionRef& group(const std::string& g)` | |
| `ActionRef& help(const std::string& text)` | |
| `Action& action()` | the action itself |

### Actions

The registry (`App::actions()`).

| Member | Meaning |
|--------|---------|
| `ActionRef add(const std::string& id, const std::string& label, std::function<void()> run)` | adds, or replaces (resetting keys and functions) the action `id` |
| `Action* find(const std::string& id)`, `const Action* find(...) const` | null if unknown |
| `bool trigger(const std::string& id)` | runs it if enabled; false if unknown, disabled or without `run` |
| `bool handleKey(const Event& e)` | runs the first enabled action bound to this key (disabled ones are skipped, later ones tried) |
| `const std::vector<std::unique_ptr<Action> >& all() const` | every action in the order added |
| `std::string helpText(int keyColumn = 14) const` | one line per action with keys (`"  key   label"`), grouped under group names, in the order added |

### fillMenu

| Function | Meaning |
|----------|---------|
| `void fillMenu(Menu& menu, App& app, const std::vector<std::string>& ids)` | fills `menu` from action ids (`"-"` = separator), with labels, keys, ✓ and disabled states; picking runs the action. Call it each time before opening |

### Toolbar

A row of buttons and drop-down menus of actions that wraps onto more rows
when narrow.

```cpp
gfx::ui::Toolbar bar;
bar.action("file.save").menu("View ▾", {"view.grid", "-", "view.zoom"})
   .button("About", [&]() { app.message("About", "v1"); });
app.setLayout(gfx::ui::column().add(bar, gfx::ui::fit()).add(body));
```

| Member | Meaning |
|--------|---------|
| `Toolbar()` | gap 1, wrap on |
| `Toolbar& action(const std::string& id, const std::string& label = "")` | a button for an action (its label unless given) |
| `Toolbar& alert(const std::string& id, const std::string& label = "")` | an action button that always stands out: bold on the theme's `bad` colour; inverted (`bad` on `text`) while the action is checked or the button held |
| `Toolbar& button(const std::string& label, std::function<void()> run)` | a plain button |
| `Toolbar& menu(const std::string& label, const std::vector<std::string>& ids)` | a drop-down menu of actions (`" ▾"` added) |
| `Toolbar& menu(const std::string& label, std::function<void(Menu&)> fill)` | a drop-down menu filled by a function each time it opens |
| `void clear()` | removes every item |
| `int gap` | columns between items (default 1) |
| `bool wrap` | onto more rows when narrow (default true); else items that do not fit are hidden |
| `bool bar` | one colour side to side behind the items (the gaps and the row's end too), as a menu bar (default false: each item on its own patch) |
| `void activate(int index)` | runs item `index` or opens its menu |
| Widget overrides | `preferredSize` (rows needed at that width), `focusable` (enabled and not empty), `focusOnClick` (false), `draw`, `handle` (←/→ select, Enter/Space/↓ activate) |

---

## dialogs.h

### InputDialog

A framed popup asking for one line of text, with OK / Cancel. `App::ask`
uses one; use it directly for custom placement.

```cpp
gfx::ui::InputDialog d;
d.title = "Rename";  d.label = "Name:";  d.input.setText(old);
d.onOk = [&](const std::string& s) { rename(s); };
d.place(app.screen(), 50);
app.openPopup(d, true);
```

| Member | Meaning |
|--------|---------|
| `InputDialog()` | input limited to 200 code points |
| `std::string title, label, hint, error` | `hint` under the field; `error` replaces it (set by validate) |
| `TextInput input` | the field |
| `std::function<void(const std::string&)> onOk` | |
| `std::function<void()> onCancel` | |
| `std::function<std::string(const std::string&)> validate` | returns an error text to stay open, `""` to accept |
| `void place(const Rect& screen, int width = 64)` | centres itself, `width` columns, 6 rows |
| `void accept()` | as Enter / OK |
| `void cancel()` | as Esc / Cancel |
| Widget overrides | `focusable` (true), `preferredSize`, `draw`, `handle` (keeps every key while open) |

---

## views.h

Views for data that keeps arriving: logs, scrolling rasters, pictures
received row by row, tall content, audio levels. The views keep their own
data; a program pushes new data in (from the UI thread) and the App draws
the newest state every frame.

### FrameBase

The frame shared by `TextView`, `StripView`, `RasterView` and `ScrollView`: a
border (Rounded by default) with an optional title, the theme's panel colour
inside, and padding columns. With `Border::None` a title becomes a heading
row. The frame uses the theme's focus colour while a focusable view has the
focus. Not constructible on its own (protected constructor).

| Member | Meaning |
|--------|---------|
| `std::string title` | on the frame; empty = none |
| `Border border` | default `Border::Rounded`; `None` = no frame |
| `bool filled` | paint `Theme::panel` behind the content (default true) |
| `int padding` | empty columns left and right of the content; -1 (default) = 1 with a frame, 0 without |
| `std::function<void()> onTitleClick` | a click on the title row (optional) |
| `Rect contentRect() const` | where the content goes, widget-local, from `bounds`' size |
| `Extent frameSize() const` | cells the frame takes (left + right, top + bottom) |
| `FrameBase(const std::string& title, Border border)` | protected |
| `Rect drawFrame(Painter& p, const Theme& t, bool focused) const` | protected: paints background and frame, returns the content rectangle |
| `bool handleTitleClick(const Event& e)` | protected: true when the event was a title click and `onTitleClick` is set |
| `Rect contentRectFor(int width, int height) const` | protected: `contentRect()` for a given size |

### FramedView

`template <class Derived> class FramedView : public FrameBase`: the frame
setters returning the concrete view, so chains keep their type
(`log.setTitle("Log").setBorder(Border::Double)` is a `TextView&`).

| Member | Meaning |
|--------|---------|
| `Derived& setTitle(const std::string& s)` | |
| `Derived& setBorder(Border b)` | |
| `Derived& setFilled(bool on = true)` | |
| `Derived& setPadding(int columns)` | |
| `Derived& setOnTitleClick(std::function<void()> f)` | |
| `FramedView(const std::string& t, Border b)` | protected |
| `Derived& self()` | protected |

### TextView

A scrolling text log with RichText markup, word wrap and a scroll bar. It
follows the newest line until the user scrolls up (wheel, ↑/↓/PgUp/PgDn/Home
while focused); End, or scrolling back to the bottom, follows again.

```cpp
gfx::ui::TextView log("Log");
log.appendLine("[good]connected[/] to [accent]radio.local[/]");
log.appendLine("plain text, [[brackets]] doubled");
log.setMaxLines(1000);
```

| Member | Meaning |
|--------|---------|
| `explicit TextView(const std::string& title = "", Border border = Border::Rounded)` | |
| `bool markup` | interpret RichText tags (default true) |
| `bool wrap` | word-wrap (default true); false = cut at the width |
| `bool scrollBar` | when there is more than fits (default true) |
| `size_t maxBytes` | oldest text dropped beyond this (default 16384; 0 = no limit) |
| `size_t maxLines` | oldest lines dropped beyond this (default 0 = no limit) |
| `int maxPreferredRows` | `preferredSize()` asks for at most this many rows (default 20) |
| `bool useColor`, `Rgb color` | base text colour instead of `Theme::text` |
| `std::string placeholder` | shown dim while empty |
| `setMarkup(on = true)`, `setWrap(on = true)`, `setScrollBar(on = true)`, `setMaxBytes(n)`, `setMaxLines(n)`, `setColor(c)`, `setPlaceholder(s)` | chainable |
| `TextView& append(const std::string& text)` | adds text at the end (no newline added) |
| `TextView& appendLine(const std::string& line)` | adds text and `'\n'` |
| `TextView& append(const std::string& text, Rgb color)`, `appendLine(line, color)` | the same in a colour of its own; **never markup**, even with `markup` on: `"[bad]"` stays `"[bad]"`, `"[["` stays two brackets, so text from outside (a received message) can be coloured safely. The colour stays with its text when old text is dropped (`maxLines`, `maxBytes`); `setText` / `clear` forget it. A tag left open before coloured text does not continue after it |
| `TextView& setText(const std::string& text)` | replaces everything, follows the end |
| `void clear()` | removes everything, follows the end |
| `const std::string& text() const` | everything kept (markup included) |
| `bool following() const` | follows the newest line |
| `void follow()` | scrolls to the end and follows |
| `int scrollTop() const` | first row shown (wrapped rows) |
| `void scrollTo(int row)` | shows from `row` (stops following unless at the end) |
| `void scrollBy(int rows)` | negative = up |
| `int rowCount() const` | wrapped rows at the last draw's width |
| `int visibleRows() const` | rows shown |
| Widget overrides | `preferredSize` (rows for the text + frame, at most `maxPreferredRows`), `focusable`, `draw`, `handle` |

### StripView

A horizontal strip of columns pushed in at the right, older ones moving left
(Feld-Hellschreiber, any scrolling raster). Values 0-1 top to bottom, two per
cell row, coloured from `Theme::panel` (0) to `Theme::text` (1) or through a
colormap.

```cpp
gfx::ui::StripView hell("Hell");
hell.pushColumn(std::vector<float>(14, 0.f));
```

| Member | Meaning |
|--------|---------|
| `explicit StripView(const std::string& title = "", Border border = Border::Rounded)` | |
| `size_t maxColumns` | columns kept (default 2000) |
| `int rows` | strip height in cells: 0 (default) = column height / 2; -1 = all the height; n = n cells (values stretched or averaged) |
| `bool useColormap`, `Colormap map` | colour through `map` (default false, Grey) |
| `setMaxColumns(n)`, `setRows(cells)`, `setColormap(m)` | chainable |
| `StripView& pushColumn(const std::vector<float>& values)` | one column at the right (values clamped to 0-1) |
| `StripView& pushColumns(const std::vector<std::vector<float> >& columns)` | several, oldest first |
| `void clear()` | |
| `const std::deque<std::vector<float> >& columns() const` | kept columns, oldest first |
| `int columnHeight() const` | the longest kept column |
| Widget overrides | `preferredSize` (strip rows + frame; 0 when `rows == -1`), `draw`, `handle` |

### RasterView

A picture that arrives row by row (fax, SSTV, scanners). Rows are RGB bytes
(3 per pixel) or `Rgb` pixels; longer rows are cut, shorter padded with
black. With unknown height the newest rows that fit are shown at full width;
with known height the whole picture is scaled and centred.

```cpp
gfx::ui::RasterView fax("FAX");
fax.beginPicture(1809);
fax.addRow(rgbBytes);                         // each decoded line
std::string error;
gfx::savePng("fax.png", fax.picture(), error);
```

| Member | Meaning |
|--------|---------|
| `explicit RasterView(const std::string& title = "", Border border = Border::Rounded)` | |
| `std::string placeholder` | shown while empty (default `"waiting for a picture..."`) |
| `size_t maxPixels` | most pixels kept (default `1 << 24`, 16 M): a wider picture is cut, `setRow()` past it is ignored, and `addRow()` on a picture of unknown height drops the oldest rows |
| `Filter filter` | scaling filter (default Box) |
| `PixelMode mode` | how pixels become cells (default `HalfBlocks`; any `PixelMode`: the picture keeps the same cells, finer or coarser inside them); `setMode(m)` |
| `DotOptions dots` | for `PixelMode::Dots` |
| `setPlaceholder(s)`, `setFilter(f)` | chainable |
| `RasterView& beginPicture(int width, int height = 0)` | a new empty picture; `height > 0` when known |
| `RasterView& setRow(int row, const std::vector<std::uint8_t>& rgbBytes)` | row `row` (0 = top); the picture grows to it; without `beginPicture` the first row sets the width |
| `RasterView& setRow(int row, const std::vector<Rgb>& pixels)` | the same from pixels |
| `int addRow(const std::vector<std::uint8_t>& rgbBytes)`, `int addRow(const std::vector<Rgb>& pixels)` | the next row; returns its index |
| `RasterView& setPicture(const Image& image)` | a finished picture at once |
| `void clear()` | removes the picture |
| `Image picture() const` | what has arrived (`pictureWidth() x rowCount()`) |
| `int pictureWidth() const` | |
| `int rowCount() const` | highest row set + 1 |
| `int expectedHeight() const` | the height given to `beginPicture` (0 = unknown) |
| `bool empty() const` | no rows yet |
| Widget overrides | `preferredSize` (picture size in cells at the width + frame; 0 x 0 when empty), `draw`, `handle` |

### ScrollView

A window on content taller than the space: a child widget with a virtual
height, or a function drawing one line at a time. Wheel, ↑/↓/PgUp/PgDn/Home/End
(when focused) and the scroll bar scroll it. Keys go to the child first;
mouse events reach it in its own scrolled coordinates. The ScrollView adopts
the child (`App::adopt`), so a Form with `choice()` fields or a Dropdown
works inside it. Do not also add the child to the App or a layout.

```cpp
gfx::ui::ScrollView sv("Settings");
sv.setContent(form, 60);                      // form is 60 rows tall
// or lines drawn on demand:
sv.setLines(1000, [](gfx::ui::Painter& p, int line, const gfx::Theme& t) {
    p.text(0, 0, "line " + std::to_string(line), t.text);
});
```

| Member | Meaning |
|--------|---------|
| `explicit ScrollView(const std::string& title = "", Border border = Border::Rounded)` | |
| `Widget* content` | the child (not owned) or null |
| `int contentHeight` | the child's height in rows; 0 = its `preferredSize()` height at the view's width |
| `std::function<void(Painter& p, int line, const Theme& t)> drawLine` | draws line `line` into a one-row painter (when there is no child) |
| `int lineCount` | lines `drawLine` can draw |
| `bool scrollBar` | when the content is taller (default true) |
| `int wheelStep` | rows per wheel notch (default 3) |
| `ScrollView& setContent(Widget& child, int height = 0)` | chainable |
| `ScrollView& setLines(int count, std::function<void(Painter&, int, const Theme&)> f)` | chainable; removes the child |
| `ScrollView& setScrollBar(bool on = true)` | chainable |
| `int totalRows() const` | rows of content |
| `int visibleRows() const` | rows shown |
| `int scrollTop() const` | first content row shown |
| `void scrollTo(int row)` | clamped |
| `void scrollBy(int rows)` | |
| `void ensureVisible(int y, int height = 1)` | the least scrolling that shows rows y .. y + height - 1 |
| Widget overrides | `preferredSize` (content height + frame, at most `availableHeight`), `focusable`, `draw`, `handle` |

### LevelMeter

Several level meters stacked (L / R audio, channels), with a shared range,
zones, falling peak hold, labels, value texts and an optional scale row.
Default range dB -60 to 0, warn from -12, bad from -3.

```cpp
gfx::ui::LevelMeter vu;
vu.setChannels({"L", "R"}).setScaleEvery(10);
vu.set(0, -6.0, "-6 dB");
vu.set(1, -9.5, "-9.5 dB");
```

| Member | Meaning |
|--------|---------|
| `struct Channel { std::string label; double value; double peak; std::string valueText; }` | one row; `peak` NaN = none |
| `LevelMeter()` | |
| `std::vector<Channel> channels` | top to bottom |
| `double min, max` | range (default -60, 0) |
| `double warnAt, badAt` | zone starts; NaN = none (default -12, -3) |
| `bool segmented` | `▮▮▮` (default true) or smooth |
| `bool peakHold` | keep and draw peaks (default true) |
| `double peakDecay` | peak fall per `set()` call, in value units (default 0.5) |
| `std::vector<std::pair<double, std::string> > scale` | marks on a row below (empty = no row) |
| `int labelWidth` | label columns (0 = widest label) |
| `int valueWidth` | value text columns (0 = widest text) |
| `LevelMeter& setChannels(const std::vector<std::string>& labels)` | replaces the channels (values at min, no peaks) |
| `setRange(lo, hi)`, `setZones(warn, bad)`, `setSegmented(on = true)`, `setPeakHold(on = true, decay = 0.5)`, `setScale(marks)` | chainable |
| `LevelMeter& setScaleEvery(double step)` | marks every `step` from min to max, labelled with the number |
| `LevelMeter& set(size_t index, double value, const std::string& text)` | level and text (the channel is added if past the end); updates the peak |
| `LevelMeter& set(size_t index, double value)` | level only |
| `void resetPeaks()` | |
| Widget overrides | `preferredSize` (one row per channel, + 1 with a scale), `draw` |

---

## richtext.h

### markup

| Markup | Meaning |
|--------|---------|
| `[b]`, `[i]`, `[u]`, `[s]`, `[r]` ... `[/b]` etc. | bold, italic, underline, strike, reverse |
| `[text]`, `[dim]`, `[accent]`, `[good]`, `[warn]`, `[bad]` | theme colours (looked up when drawn) |
| `[#rrggbb]` | a 24-bit colour |
| `[on #rrggbb]`, `[on accent]` ... `[/on]` | a background: any of the colours above (`[/]` closes it too) |
| `[/]` | closes the most recent open tag |
| `[/name]` | closes the most recent tag of that name (`[/#]` any colour) |
| `[[` | a literal `[` |

Anything else in brackets (`[INFO]`, `[12:00]`) is ordinary text. Styles
nest. Unmatched close tags are ignored.

### RichColor

`enum class RichColor { Base, Text, Dim, Accent, Good, Warn, Bad, Custom }`:
a colour role. `Base` = the drawing call's base colour; `Custom` = the exact
`RichStyle::rgb`.

### RichStyle

| Member | Meaning |
|--------|---------|
| `RichColor color` | role (default Base) |
| `Rgb rgb` | the colour when `Custom` |
| `std::uint8_t attrs` | `Attr` values (default Plain) |
| `RichColor background` | background role (default Base: the cells keep theirs); set by `[on ...]` |
| `Rgb bgRgb` | the background when `background` is `Custom` |
| `RichStyle richStyle(RichColor color = RichColor::Base, std::uint8_t attrs = Plain)` | builds one |
| `RichStyle richStyle(Rgb color, std::uint8_t attrs = Plain)` | with an exact colour |
| `bool operator==(const RichStyle&, const RichStyle&)`, `operator!=` | |

### RichSpan, RichLine

| Item | Meaning |
|------|---------|
| `struct RichSpan { std::string text; RichStyle style; }` | a run of UTF-8 text in one style (may contain `'\n'` before wrapping) |
| `typedef std::vector<RichSpan> RichLine` | one screen line, no `'\n'` inside |

### parsing functions

| Function | Meaning |
|----------|---------|
| `std::vector<RichSpan> parseRich(const std::string& markup)` | styled spans (tags removed, `[[` -> `[`, unknown tags kept); adjacent same-style text merged |
| `std::string stripRich(const std::string& markup)` | the visible text |
| `std::string escapeRich(const std::string& text)` | every `[` doubled: safe to mix outside text with tags |
| `int richColumns(const std::string& markup)` | width of the widest line |
| `int richColumns(const RichLine& line)` | width of one line |
| `Rgb richColor(const RichStyle& style, const Theme& theme, Rgb base)` | the colour of a style in a theme |
| `bool richBackground(const RichStyle& style, const Theme& theme, Rgb& background)` | the background a style sets (`[on ...]`); false when it sets none |

### wrapping functions

| Function | Meaning |
|----------|---------|
| `std::vector<RichLine> wrapRich(const std::vector<RichSpan>& spans, int width)` | word wrap keeping styles; breaks exactly where `ui::wrap()` breaks the plain text; width <= 0 gives no lines |
| `std::vector<RichLine> wrapRich(const std::string& markup, int width)` | parse, then wrap |
| `std::vector<RichLine> splitRichLines(const std::vector<RichSpan>& spans)` | split at `'\n'` only |

### drawing functions

All keep the background already there, except under text in an `[on ...]` tag, and are clipped by the painter.

```cpp
gfx::ui::drawRich(p, 1, 0, "[good]connected[/] to [accent]host[/]", theme);
```

| Function | Meaning |
|----------|---------|
| `int drawRichLine(Painter& p, int x, int y, const RichLine& line, const Theme& theme, Rgb base, std::uint8_t baseAttrs = Plain)` | one line of spans; returns the column after |
| `int drawRich(Painter& p, int x, int y, const std::string& markup, const Theme& theme)` | one row of markup (stops at `'\n'`), unstyled text in `theme.text` |
| `int drawRich(Painter& p, int x, int y, const std::string& markup, const Theme& theme, Rgb base, std::uint8_t baseAttrs = Plain)` | with a base colour and attributes |
| `void drawRich(Painter& p, const Rect& r, const std::string& markup, const Theme& theme, Align align, Rgb base, std::uint8_t baseAttrs = Plain)` | first line in r, aligned, vertically centred, cut with `"…"` |
| `int drawRichParagraph(Painter& p, const Rect& r, const std::string& markup, const Theme& theme)` | word-wrapped into r; returns lines drawn |
| `int drawRichParagraph(Painter& p, const Rect& r, const std::string& markup, const Theme& theme, Rgb base, std::uint8_t baseAttrs = Plain)` | with a base colour and attributes |

### RichLabel

A Label whose text is markup.

```cpp
gfx::ui::RichLabel hint("[dim]Press[/] [accent]F1[/] [dim]for help[/]");
```

| Member | Meaning |
|--------|---------|
| `explicit RichLabel(const std::string& markup = "", Align align = Align::Left)` | |
| `std::string text` | the markup |
| `Align align` | per line |
| `bool wrap` | word-wrap (default false: one line per `'\n'`, each cut with `"…"`) |
| `bool useColor`, `Rgb color` | base colour instead of the theme's text |
| `std::uint8_t attrs` | added to every character |
| `setText(m)`, `setAlign(a)`, `setWrap(on = true)`, `setColor(c)`, `setAttrs(a)` | chainable |
| Widget overrides | `preferredSize` (widest line x lines, or wrapped at the width), `draw` |

---

## controls.h

### PopupList

A framed scrolling list shown as a popup (what a `Dropdown` opens). ↑/↓,
PgUp/PgDn, Home/End move; a letter jumps to the next item starting with it;
Enter, Space or a click picks; Esc cancels. While open it takes every key.

```cpp
gfx::ui::PopupList list;
list.items = {"Red", "Green", "Blue"};
list.onPick = [&](int i) { choose(i); };
list.place(anchorRect, app.screen());
app.openPopup(list);
```

| Member | Meaning |
|--------|---------|
| `PopupList()` | no selection, 10 rows |
| `std::vector<std::string> items` | |
| `int selected` | highlighted (-1 = none) |
| `int maxRows` | most items shown at once (default 10) |
| `std::function<void(int)> onPick` | picked index (after closing) |
| `std::function<void()> onCancel` | closed with Esc (after closing) |
| `void place(const Rect& anchor, const Rect& screen)` | under `anchor` (screen cells), at least as wide, above it when there is no room, inside `screen` |
| `int itemAt(int y) const` | item at a local row (-1 none) |
| `void ensureVisible()` | |
| Widget overrides | `preferredSize`, `focusable` (true), `draw`, `handle` |

### Dropdown

A combo box `Label: [ value ▾ ]`. Click, Enter, Space, Alt+↓ or F4 open the
list; ↑/↓/←/→ change the value without opening; Home/End first/last; the
wheel changes the value.

```cpp
gfx::ui::Dropdown mode("Mode", {"Slow", "Normal", "Fast"}, 1);
mode.onChange = [&](int i) { setMode(i); };
```

| Member | Meaning |
|--------|---------|
| `explicit Dropdown(const std::string& label = "", const std::vector<std::string>& options = {}, int selected = 0)` | |
| `std::string label` | shown before the box with `": "` (empty = none) |
| `std::vector<std::string> options` | |
| `int selected` | -1 = none (placeholder shown) |
| `std::string placeholder` | default `"-"` |
| `int labelWidth` | columns before the box (0 = label + `": "`) |
| `PopupList popup` | the list it opens (`maxRows` etc. can be changed) |
| `std::function<void(int)> onChange` | the chosen option changed |
| `setLabel(s)`, `setOptions(o)`, `setSelected(i)` (no onChange), `setPlaceholder(s)`, `setLabelWidth(n)`, `setOnChange(f)` | chainable |
| `std::string value() const` | text of the chosen option (`""` when none) |
| `void select(int index)` | chooses (out of range ignored); onChange when changed |
| `void open()`, `void close()` | the list (needs `app()`) |
| `bool isOpen() const` | |
| Widget overrides | `preferredSize` (label + longest option + frame x 1), `focusable`, `draw`, `handle` |

### SpinBox

A number `Label: ◀ 42 ▶`. Click the arrows or turn the wheel; ←/↓ and →/↑
step (Shift or PgUp/PgDn: 10 steps); Home/End min/max; typing a digit, `-`
or `.` starts editing (Enter or leaving takes it, Esc cancels).

```cpp
gfx::ui::SpinBox port("Port", 1, 65535, 8080);
gfx::ui::SpinBox gain("Gain", -10, 10, 0, 0.5);
gain.setDecimals(1).setFormat([](double v) { return std::to_string(v) + " dB"; });
```

| Member | Meaning |
|--------|---------|
| `SpinBox(const std::string& label = "", double min = 0, double max = 100, double value = 0, double step = 1)` | |
| `std::string label` | shown with `": "` (empty = none) |
| `double min, max` | inclusive limits |
| `double value` | |
| `double step` | per arrow / key / notch (default 1) |
| `int decimals` | digits after the point; values are rounded to it (default 0) |
| `bool wrap` | past max goes to min and back (default false) |
| `int labelWidth` | columns before the arrows (0 = label + `": "`) |
| `std::function<std::string(double)> format` | value text (default: `decimals` digits) |
| `std::function<void(double)> onChange` | |
| `setRange(lo, hi)`, `setValue(v)` (no onChange), `setStep(s)`, `setDecimals(d)`, `setWrap(on = true)`, `setLabelWidth(n)`, `setFormat(f)`, `setOnChange(f)` | chainable |
| `void set(double v)` | limited, rounded; onChange when changed |
| `void stepBy(double steps)` | `value + steps * step` (wrapping when `wrap`) |
| `std::string text() const` | the value as shown |
| `bool editing() const` | a typed value is being edited |
| `const std::string& editText() const` | what was typed |
| `void commit()` | takes the typed value |
| `void cancelEdit()` | forgets it |
| Widget overrides | `preferredSize`, `focusable`, `draw`, `handle` |

### CheckList

A list with a check box per item `[✔] Logging`. ↑/↓, PgUp/PgDn, Home/End
move; Space or Enter toggles; a click toggles; the wheel scrolls.

```cpp
gfx::ui::CheckList features;
features.add("Logging", true).add("Metrics").add("Tracing");
features.onChange = [&](int i, bool on) { ... };
```

| Member | Meaning |
|--------|---------|
| `CheckList()` | |
| `struct Item { std::string text; bool checked; bool disabled; }` | `disabled`: dim, cannot be toggled |
| `std::vector<Item> items` | |
| `int selected` | highlighted (-1 = none) |
| `bool border`, `std::string title` | rounded frame with a title (default false) |
| `std::function<void(int index, bool checked)> onChange` | an item was toggled |
| `std::function<void(int)> onSelect` | highlight moved |
| `CheckList& add(const std::string& text, bool checked = false)` | appends |
| `CheckList& setItems(const std::vector<std::string>& texts)` | replaces (all unchecked) |
| `CheckList& setBorder(bool on = true, const std::string& frameTitle = "")` | |
| `CheckList& setOnChange(std::function<void(int, bool)> f)` | |
| `void setChecked(int index, bool checked)` | onChange when changed (out of range ignored) |
| `bool isChecked(int index) const` | |
| `void toggle(int index)` | unless disabled, with onChange |
| `void checkAll(bool checked = true)` | every enabled item, onChange for each change |
| `std::vector<int> checkedIndices() const` | in order |
| `void ensureVisible()` | |
| Widget overrides | `preferredSize`, `focusable`, `draw`, `handle` |

### TreeNode

One node of a tree. `add()` returns the new child (chains downwards),
`leaf()` returns this node (chains across siblings). Not copyable.

```cpp
gfx::ui::TreeNode& src = tree.root.add("src");
src.leaf("main.cpp").leaf("app.cpp");
tree.root.add("docs").add("api").leaf("index.md");
```

| Member | Meaning |
|--------|---------|
| `explicit TreeNode(const std::string& label = "", int id = 0, const std::string& key = "")` | |
| `~TreeNode()` | frees the subtree without recursion (any depth is safe) |
| `std::string label` | text shown |
| `int id` | program data (default 0) |
| `std::string key` | program data (a path, a database key ...) |
| `bool expanded` | children shown (default false) |
| `bool useColor`, `Rgb color` | label colour instead of the theme's text |
| `TreeNode* parent` | null for a root |
| `std::vector<std::unique_ptr<TreeNode> > children` | |
| `TreeNode& add(const std::string& label, int id = 0, const std::string& key = "")` | appends a child, returns it |
| `TreeNode& leaf(const std::string& label, int id = 0, const std::string& key = "")` | appends a child, returns this node |
| `TreeNode& setExpanded(bool on = true)`, `TreeNode& setColor(Rgb c)` | chainable |
| `void expandAll(bool on = true)` | this node and every node below |
| `bool hasChildren() const` | |
| `size_t count() const` | number of children |
| `TreeNode& child(size_t index)` | |
| `void clear()` | removes every child |
| `void remove(size_t index)` | removes one (out of range ignored) |
| `int depth() const` | levels above (a root's children: 1) |
| `std::string path(const std::string& separator = "/") const` | labels from the top (root excluded) |
| `TreeNode* find(const std::string& key)` | first node (this or below) with that key |
| `TreeNode* findId(int id)` | the same by id |

### TreeView

A scrolling tree. ↑/↓, PgUp/PgDn, Home/End move; → expands or goes to the
first child; ← collapses or goes to the parent; Space or +/- expand /
collapse; `*` expands everything below; Enter activates. Mouse: click ▸/▾
toggles, a label selects, the selected label activates; the wheel scrolls.

```cpp
gfx::ui::TreeView tree;
tree.setBorder(true, "Files");
tree.root.add("src").leaf("main.cpp");
tree.onActivate = [&](gfx::ui::TreeNode& n) { open(n.path()); };
```

| Member | Meaning |
|--------|---------|
| `TreeView()` | |
| `TreeNode root` | its children are the top level (root hidden unless `showRoot`) |
| `bool showRoot` | draw the root as the only top-level row (default false) |
| `bool border`, `std::string title` | rounded frame (default false) |
| `int indent` | columns per level (default 2) |
| `std::function<void(TreeNode&)> onSelect` | selection moved |
| `std::function<void(TreeNode&)> onActivate` | Enter / click on the selected node |
| `std::function<void(TreeNode&)> onToggle` | a node expanded or collapsed |
| `TreeView& setBorder(bool on = true, const std::string& frameTitle = "")` | |
| `TreeNode* selectedNode() const` | null = none (call `select(nullptr)` after removing nodes that may include it) |
| `void select(TreeNode* node)` | selects (expanding its parents); onSelect |
| `void setExpanded(TreeNode& node, bool on)` | onToggle when changed |
| `std::vector<TreeNode*> visibleNodes() const` | rows shown now, top to bottom |
| `void ensureVisible()` | |
| Widget overrides | `preferredSize`, `focusable`, `draw`, `handle` |

### KeyValue

An aligned property list; keys take the width of the longest key (or
`keyWidth`), values wrap under their column. Not focusable; the wheel
scrolls when the entries do not fit.

```cpp
gfx::ui::KeyValue info;
info.heading("Network").add("Host", "radio.local").add("Status", "online", gfx::ui::Tone::Good);
info.set("Status", "offline", gfx::ui::Tone::Bad);
```

| Member | Meaning |
|--------|---------|
| `KeyValue()` | |
| `struct Entry { std::string key, value; Tone tone; bool useColor; Rgb color; bool heading; }` | `heading`: a section title (key only, accent, bold) |
| `std::vector<Entry> entries` | |
| `int keyWidth` | key column (0 = longest key) |
| `int gap` | columns between keys and values (default 2) |
| `Align keyAlign` | Left (default) or Right |
| `bool wrapValues` | long values wrap (default true; false: cut with `…`) |
| `bool border`, `std::string title` | rounded frame (default false) |
| `KeyValue& add(const std::string& key, const std::string& value, Tone tone = Tone::Normal)` | |
| `KeyValue& add(const std::string& key, const std::string& value, Rgb color)` | value in a fixed colour |
| `KeyValue& set(const std::string& key, const std::string& value, Tone tone = Tone::Normal)` | changes the first entry with that key, or adds it |
| `KeyValue& heading(const std::string& title)` | a section title |
| `setKeyWidth(n)`, `setKeyAlign(a)`, `setBorder(on = true, title = "")` | chainable |
| `void clear()` | |
| `std::string value(const std::string& key) const` | `""` when absent |
| `int valueColumn() const` | column where values start (local) |
| Widget overrides | `preferredSize`, `draw`, `handle` |

---

## form.h

### Form

A settings screen in a few lines: labelled fields laid out by the form, each
bound to one of the program's variables. Edits write the variable at once
(then `onChange`); `refresh()` (and, with `autoRefresh`, every frame) shows
values the program changed. The Form is one widget for the App: it owns the
widgets it creates, places them in screen cells inside itself, draws them
and routes events to them. Not copyable.

```cpp
std::string name = "radio";
int port = 8080, mode = 0;
double volume = 40;
bool enabled = true;
gfx::ui::Form form;
form.separator("Connection")
    .text("Name", &name)
    .number("Port", &port, 1, 65535)
    .choice("Mode", {"Fast", "Safe"}, &mode)
    .separator("Sound")
    .slider("Volume", 0, 100, &volume)
    .check("Enabled", &enabled)
    .note("Changes apply at once.")
    .button("Save", [&]() { save(); });
```

Keys: Tab / Shift+Tab and ↑/↓ move between fields (Tab leaves the form after
the last field when other widgets can take the focus); ←/→ change sliders,
numbers and choices; Enter in a text field goes to the next field. A click
on a label focuses its field; the wheel scrolls a form taller than its
area.

| Member | Meaning |
|--------|---------|
| `Form()`, `~Form()` | |
| `Form& text(const std::string& label, std::string* value, const std::string& placeholder = "")` | a `TextInput` |
| `Form& number(const std::string& label, int* value, int min, int max, int step = 1)` | a `SpinBox` |
| `Form& number(const std::string& label, double* value, double min, double max, double step = 1, int decimals = 2)` | a `SpinBox` with decimals |
| `Form& slider(const std::string& label, double min, double max, double* value, double step = 0)` | a `Slider` (step 0 = smooth, 50 key steps per range) |
| `Form& slider(const std::string& label, int min, int max, int* value, int step = 1)` | an integer `Slider` |
| `Form& check(const std::string& label, bool* value)` | a `Toggle` |
| `Form& choice(const std::string& label, const std::vector<std::string>& options, int* value)` | a `Dropdown` bound to the index |
| `Form& button(const std::string& label, std::function<void()> onPress)` | a `Button`; consecutive buttons share a row, wrapping onto the next row when they do not fit |
| `Form& separator(const std::string& title = "")` | a section title line (empty row above unless first); empty = a plain line |
| `Form& section(const std::string& title, bool open = true)` | a collapsible section: `▼ title` / `▶ title`; a click on it folds or unfolds the fields up to the next separator or section (closed fields take no rows and no focus) |
| `bool setSectionOpen(title, open)` / `bool sectionOpen(title) const` | open or close a section by its title / whether it is open |
| `std::vector<std::string> sectionTitles() const` | every collapsible section's title, top to bottom (open all / close all) |
| `std::function<void(const std::string& title, bool open)> onSectionToggle` | a click opened or closed a section |
| `Form& note(const std::string& text)` | dim wrapped help text under the field column |
| `Form& add(const std::string& label, Widget& widget, int height = 1)` | a program-owned widget, `height` rows, in the field column (whole width when label is empty); gets keys first, ↑/↓ included; do not also add it to the App |
| `void clear()` | removes every field (deleting the widgets the form made); safe from a field's own callback (deleted when the form's event handling returns) |
| `void refresh()` | variables to widgets (fields being edited keep their text) |
| `std::function<void()> onChange` | after any field wrote its variable |
| `std::function<void(const std::string& label)> onFieldChange` | the same with the field's label |
| `bool autoRefresh` | `refresh()` before every frame, skipping the field being edited (default true) |
| `int labelWidth` | label column (0 = longest label + 2) |
| `int fieldWidth` | most columns a field gets (0 = all that is left) |
| `int gap` | empty rows between fields (default 0) |
| `setOnChange(f)`, `setLabelWidth(n)`, `setFieldWidth(n)`, `setGap(n)`, `setAutoRefresh(on = true)` | chainable |
| `int fieldCount() const` | |
| `Widget* widget(const std::string& label) const` | the (first) widget of that field: SpinBox, Slider, Toggle, Dropdown, TextInput or Button (cast to change it); null if none |
| `Widget* focusedWidget() const` | the focused field's widget |
| `bool focusField(const std::string& label)` | focuses that field (false if it cannot) |
| `void focusFirst()` | the first focusable field |
| `int contentHeight(int width) const` | rows the fields take at that width |
| `int scroll() const` | scroll offset in rows |
| Widget overrides | `preferredSize` (labels + widest field, at least 24 for text and sliders; every field's height), `focusable` (any field can be focused), `draw`, `handle` |

---

## charts.h

### Heatmap

A grid of values drawn as colours: two data rows per cell (half blocks),
optional row and column labels, a colour scale, a fixed or automatic range,
and hover / click callbacks with the data cell. NaN values are drawn in the
panel colour ("no data").

```cpp
gfx::ui::Heatmap usage;
usage.setData(24, 7, hoursByDay)
     .setRowLabels({"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"})
     .setRange(0, 100)
     .setColormap(gfx::Colormap::Inferno)
     .setShowScale();
usage.onClick = [&](int column, int row) { show(column, row); };
```

| Member | Meaning |
|--------|---------|
| `Heatmap()` | empty, automatic range, theme colormap |
| `Heatmap& setData(int columns, int rows, const std::vector<double>& values)` | the whole grid, row by row, top first (missing = NaN, extra ignored) |
| `Heatmap& resizeData(int columns, int rows)` | new size, keeping what fits (new cells NaN) |
| `Heatmap& setValue(int column, int row, double value)` | one value (outside ignored) |
| `double value(int column, int row) const` | NaN outside |
| `int dataColumns() const`, `int dataRows() const` | grid size |
| `const std::vector<double>& values() const` | row by row |
| `Heatmap& setRange(double lo, double hi)` | values at the colormap's ends; equal (default 0, 0) = automatic |
| `Heatmap& setAutoRange()` | `setRange(0, 0)` |
| `Heatmap& setColormap(Colormap m)` | a fixed map |
| `Heatmap& setThemeColormap()` | follow `Theme::colormap` (default) |
| `void range(double& lo, double& hi) const` | the range actually used (lo < hi) |
| `Rgb colorOf(double value, const Theme& theme) const` | a value's colour |
| `Heatmap& setRowLabels(const std::vector<std::string>& labels)` | left of the rows (labels sharing a cell row with the previous are skipped) |
| `Heatmap& setColumnLabels(const std::vector<std::string>& labels)` | under the columns, centred (overlapping ones skipped); all empty = no label row |
| `Heatmap& setShowScale(bool on = true)` | a scale row: low value, gradient, high value |
| `Heatmap& setCellWidth(int cells)` | cells per data column: 0 (default) stretch; n fixed, left aligned |
| `Heatmap& setFormat(std::function<std::string(double)> f)` | number format (default `"%.4g"`) |
| `std::function<void(int column, int row)> onHover` | the data cell under a moving pointer (-1, -1 off the grid); needs motion reports: set `app.mouseMotion = true` before `run()` (or `session.enableMouse(true, true)`) |
| `std::function<void(int column, int row)> onClick` | a left click on a data cell |
| `bool cellAt(int x, int y, int& column, int& row, bool upperHalf = true) const` | the data cell at a local cell (upper or lower half); false off the grid |
| `int hoverColumn() const`, `int hoverRow() const` | last cell reported to onHover |
| `Rect gridArea() const` | the colour grid, local cells |
| fields `low, high, useThemeMap, map, rowLabels, columnLabels, showScale, cellWidth, format` | behind the setters (may be set directly) |
| Widget overrides | `preferredSize` (one cell per data column + labels; rows / 2 + label and scale rows), `draw`, `handle` |

### Gauge

A round dial in braille dots: an arc from `min` (lower left) clockwise over
the top to `max` (lower right), coloured by zones, with a needle or a lit
arc, the value and label in the middle, and min / max under the ends.
Best at 16 x 7 cells or larger.

```cpp
gfx::ui::Gauge cpu;
cpu.setRange(0, 100).setZones(70, 90).setLabel("CPU").setUnits("%");
cpu.setValue(42);
gfx::ui::Gauge battery;
battery.setZones(30, 15).setReversed().setStyle(gfx::ui::Gauge::Style::Arc);
gfx::ui::Gauge target;  // a value the user types: click it, type, Enter
target.setRange(0, 8000).setUnits(" rpm").setEditable();
target.setValidator([](double v) { return v == (long)v ? std::string() : std::string("whole rpm only"); });
target.setOnChange([](double v) { /* use v */ });
```

**Typing the value** (`setEditable`, off by default): a click on the value,
Enter, or a digit typed while the gauge has the focus opens it (the current
number filled in; a digit starts afresh). Enter takes the text only when it
is valid — an optional sign, digits, at most one `.` or `,`, optionally the
gauge's own units; finite; inside min ... max, both included; accepted by the
validator — and then sets `value` and calls `onChange`. Anything else is
refused: the field turns red and the reason ("not a number", "below 0%",
"above 100%", the validator's text) shows in the label's place; the value
never changes. Esc cancels; leaving the field keeps a valid entry and drops
a refused one. At most 32 characters.

| Member | Meaning |
|--------|---------|
| `enum class Style { Needle, Arc }` | needle (default) or lit arc |
| `Gauge()` | 0-100, value 0, no zones, needle, 240 degrees, limits shown |
| `Gauge& setRange(double lo, double hi)` | |
| `Gauge& setValue(double v)` | clamped when drawn; NaN = no needle and `"-"` |
| `Gauge& setZones(double warn, double bad)` | zone starts; NaN = none (default) |
| `Gauge& setReversed(bool on = true)` | low is bad: values at or below warnAt / badAt are warn / bad |
| `Gauge& setLabel(const std::string& s)` | under the value |
| `Gauge& setUnits(const std::string& s)` | after the number (`"%"`, `" dB"`) |
| `Gauge& setFormat(std::function<std::string(double)> f)` | value, min and max text (default `"%.4g"`) |
| `Gauge& setNoValue(const std::string& s)` | the text for a NaN value (default `"-"`; field `noValue`) |
| `Gauge& setShowLimits(bool on = true)` | min and max under the arc (default true) |
| `Gauge& setStyle(Style s)` | |
| `Gauge& setSweep(double degrees)` | arc length 30-360 (default 240) |
| `Gauge& setTicks(int count)` | tick divisions (0 = none, default) |
| `Gauge& setColor(Rgb c)` | a fixed needle / arc colour |
| `Gauge& setEditable(bool on = true)` | the value can be typed (default false; field `editable`) |
| `Gauge& setOnChange(std::function<void(double)> f)` | a typed value was taken (field `onChange`) |
| `Gauge& setValidator(std::function<std::string(double)> f)` | the program's own check: why refused, or `""` (field `validator`) |
| `std::string check(const std::string& text, double& out) const` | `""` and the number, or why `text` is refused |
| `bool editing() const`, `const std::string& editText() const`, `const std::string& editError() const` | the edit in progress and why the last Enter was refused |
| `void beginEdit()`, `void cancelEdit()`, `bool commitEdit()` | open, drop, take (true: taken) |
| `std::string valueText() const` | formatted value + units |
| `Rgb zoneColor(double v, const Theme& theme) const` | good / warn / bad colour of a value |
| `double fraction() const` | value as 0-1 of the range (NaN stays NaN) |
| fields `min, max, value, warnAt, badAt, reversed, label, units, format, showLimits, style, sweep, ticks, useColor, color` | behind the setters |
| Widget overrides | `preferredSize` (20 x 8), `draw`, `handle`, `focusable` (when editable) |

### Scatter

Points on a plane in braille dots, kept square: a constellation (I/Q), an
error map, any cloud of (x, y). Coloured by how many points fall on each dot
(a colormap) or in one colour; ideal positions can be marked with small
crosses, and a dim cross drawn through (0, 0).

```cpp
gfx::ui::Scatter iq;
std::vector<gfx::ui::Scatter::Point> cells;
for (size_t i = 0; i < received.size(); ++i) {
    gfx::ui::Scatter::Point p = {received[i].real(), received[i].imag()};
    cells.push_back(p);
}
iq.setPoints(cells).setReferences(qpsk).setRange(1.5).setTitle("QPSK");
```

| Member | Meaning |
|--------|---------|
| `Scatter()` | empty, fitted range, axes on, density colouring (Inferno) |
| `std::vector<Point> points` | the data (`Point{x, y}`) |
| `std::vector<Point> references` | ideal positions, drawn as small crosses |
| `struct Circle { double x, y, radius; Rgb color; bool useColor; std::string label; }` | a ring (an accuracy circle: CEP, 2DRMS); `Circle(x, y, radius, label)`; colour default the theme's dim; the label just outside the ring, upper right |
| `std::vector<Circle> circles` | drawn under the points; a fitted range takes them in; NaN, infinite, non-positive or absurdly large ones are skipped |
| `double range` | half-width of the square shown around (0, 0); 0 = fitted to the points |
| `bool axes` | a dim cross through (0, 0) |
| `bool density` | colour by count (default); false = one colour |
| `Colormap colormap` | for density |
| `Rgb color`, `bool useColor` | the single colour (density off); default the theme's accent |
| `std::string title` | written top-left (empty: none) |
| `setPoints`, `setReferences`, `setCircles`, `setRange`, `setAxes`, `setDensity`, `setColormap`, `setColor`, `setTitle` | chainable setters for the fields |
| Widget overrides | `preferredSize` (keeps the square: about 1 cell across per 2 down), `draw` |

### PolarPlot

A sky plot: the half sphere seen from above, the zenith in the middle, the
horizon at the edge, north up and east right. Rings at chosen elevations
(30 and 60 by default), a dotted ring at the elevation mask, a dotted cross
through the zenith, N E S W around. Markers are labels (a satellite's
number) at their azimuth and elevation, each in its own colour, bold when
`filled`, dim when not (a predicted position); a marker may carry a trail
(its path) in braille dots. A click on a marker calls `onSelect` with its
index; the selected marker is drawn reversed. Directions below the horizon,
or not finite, are not drawn.

```cpp
gfx::ui::PolarPlot sky;
sky.setMask(10).setTitle("Sky");
sky.markers.push_back(gfx::ui::PolarPlot::Marker(262, 41, "25", theme.good));
sky.onSelect = [&](int i) { select(sky.markers[i].label); };
```

| Member | Meaning |
|--------|---------|
| `PolarPlot()` | rings at 30 and 60, no mask, nothing selected |
| `struct Marker { double azimuth, elevation; std::string label; Rgb color; bool useColor; bool filled; std::vector<Step> trail; }` | degrees (azimuth from north through east); `Marker(az, el, label, color)`; `Step{azimuth, elevation}` oldest first |
| `std::vector<Marker> markers` | drawn in order, the selected one last |
| `std::vector<double> rings` | elevations of the rings, degrees |
| `double mask` | elevation mask, degrees (<= 0 or NaN: none), a dotted ring in a dim warn colour |
| `int selected` | index into markers (-1: none) |
| `std::string title` | written top-left |
| `std::function<void(int)> onSelect` | a click on a marker |
| `bool cellOf(az, el, x, y) const` | the cell a direction is drawn at (false: not drawn) |
| `int markerAt(x, y) const` | the marker drawn at a local cell, or -1 |
| `setMask`, `setTitle` | chainable setters |
| Widget overrides | `preferredSize` (round: about twice as many columns as rows), `draw`, `handle` |

### Timeline

What happened when: lanes (rows) of coloured spans along an axis (seconds,
say), with the lane names on the left, numbers under the axis, an optional
cursor line ("now") and a selected span drawn highlighted. A click on a span
calls `onSelect` with its index.

```cpp
gfx::ui::Timeline tl;
tl.lanes = {"data", "control", "tone"};
gfx::ui::Timeline::Span beacon(2.9, 4.1, 0, "L2");
beacon.color = theme.good;
beacon.useColor = true;
tl.spans.push_back(beacon);
tl.setRange(0, 120).setCursor(now).setUnits("s");
tl.onSelect = [&](int i) { tl.selected = i; show(tl.spans[i]); };
```

| Member | Meaning |
|--------|---------|
| `Timeline()` | no lanes, fitted axis, no cursor, nothing selected |
| `struct Span { double start, end; int lane; Rgb color; bool useColor; std::string label; }` | one span (`Span(start, end, lane, label)`); the label is written on it when it fits; colour default the theme's accent |
| `std::vector<std::string> lanes` | lane names, drawn in a column on the left |
| `std::vector<Span> spans` | the data, in any order |
| `double from, to` | the axis; equal = fitted to the spans |
| `double cursor` | a marker line (NaN: none) |
| `int selected` | index into `spans` (-1: none), drawn highlighted |
| `std::string units` | written after the axis numbers |
| `std::function<void(int)> onSelect` | a left click on a span |
| `setRange(a, b)`, `setCursor(c)`, `setUnits(u)` | chainable setters |
| Widget overrides | `preferredSize` (one row per lane plus the axis), `draw`, `handle` (clicks); not focusable |

### LogicView

A logic analyzer / multi-channel oscilloscope: one lane per channel along a
shared time axis, with the channel names and an info text (measurements) in
a label column on the left. Digital channels are drawn as levels (a raised
bar for high, a baseline for low, `│` at an edge) and the shade `▒` where
there are more changes than fit in a column; analog ones as braille traces
joined into an envelope. Also: a division grid, cursors with labels on the
axis row, a selected channel (↑/↓ while focused, a click), and the time under
the pointer for clicks, drags and the wheel (cursors, zoom, pan). When the
lanes do not fit, the view scrolls to keep the selected channel in sight.

```cpp
gfx::ui::LogicView scope;
scope.setRange(-0.001, 0).setUnits("s");
gfx::ui::LogicView::Channel d6("D6");
d6.values = levels;                     // 0 / 1, ideally traceColumns() of them
d6.info = "976Hz 25%";
scope.channels.push_back(d6);
gfx::ui::LogicView::Channel a0("A0", true);
a0.rows = 3;
a0.values = volts;
scope.channels.push_back(a0);
scope.cursors.push_back(gfx::ui::LogicView::Cursor(-0.0005, theme.warn, "A"));
scope.onMouse = [&](double t, int ch, const gfx::Event& e) { /* cursors, zoom */ };
```

| Member | Meaning |
|--------|---------|
| `LogicView()` | axis -1 .. 0, 10 divisions, nothing selected, label column fitted |
| `struct Channel` | `Channel(name, analog = false)`; `name` (bold), `info` (dim, cut to fit), `analog`, `values` (spread evenly over the axis, any count is resampled; digital: >= 0.5 high, NaN no data), `changes` (digital, optional: level changes inside each sample, >= 3 shades), `rows` (lane height, default 1, analog 2), `lo, hi` (analog range; equal: fitted), `color` + `useColor` (default the theme's accent), `hidden` |
| `struct Cursor { double t; Rgb color; std::string label; }` | a time marked across every lane, the label after a `▲` on the axis row |
| `std::vector<Channel> channels`, `std::vector<Cursor> cursors` | the data |
| `double from, to` | the time axis; `from >= to` draws no traces |
| `int divisions` | grid divisions across the traces (0: none) |
| `std::string units`, `std::function<std::string(double)> formatTime` | axis labels (default `%g` and the units) |
| `int selected` | highlighted channel (-1: none) |
| `int labelWidth` | label column in cells; 0: fitted, at most 2/5 of the width |
| `bool showAxis` | the time axis on the last row (default true) |
| `int top` | first channel shown when the lanes do not fit (kept up to date by `draw`) |
| `std::function<void(int)> onSelect`, `onActivate` | the selection moved; Enter or a click on the selected label |
| `std::function<void(double t, int channel, const Event& e)> onMouse` | clicks, drags and wheel over the traces: the time and the lane under the pointer (-1: the axis row) |
| `setRange(a, b)`, `setUnits(u)`, `setDivisions(n)` | chainable setters |
| `Rect traceArea()`, `int traceColumns()` | where the traces are, in local cells, and how many columns |
| `double timeAt(int column)`, `int columnOf(double t)`, `int channelAt(int y)` | conversions between cells, times and channels |
| Widget overrides | `preferredSize` (every visible lane and the axis row), `draw`, `handle` (↑/↓, Enter, mouse); focusable |

---

## maps.h

### MapView

A map of the earth in braille dots with things placed on it live: lines in
latitude / longitude (coastlines, borders, lakes, routes), markers with an
arrow by heading, a label, a detail line and a trail, range rings around a
home position with their distances, a dotted grid of meridians and
parallels on wide views, and a scale bar. The projection is equirectangular
around the view's centre (longitude scaled by the cosine of its latitude),
right near the centre from a few km across to the whole world; longitudes
wrap at ±180°. Lines keep their bounding boxes, so only what is in view is
drawn; segments are clipped before they are rastered.

```cpp
gfx::ui::MapView map;
map.setLines(coast).setHome(52.30, 4.76).setCenter(52.30, 4.76).setSpanKm(400).setRings(50);
gfx::ui::MapView::Marker m(52.5, 4.9, "KLM1023");
m.heading = 85;
m.detail = "FL380 450 kt";
m.trail.push_back(gfx::ui::MapView::Point(52.45, 4.70));
map.markers.push_back(m);
map.onSelect = [&](int i) { show(map.markers[i]); };
```

Mouse: the wheel zooms keeping the place under the pointer still, a drag
pans, a click within two cells of a marker selects it (`onSelect`). Keys
(when focused): arrows pan, `+` / `-` zoom, Home centres on home.

| Member | Meaning |
|--------|---------|
| `MapView()` | the whole world (20 000 km tall), centred on 0°, 0°; no home, no rings |
| `struct Point { double lat, lon; }` | a place in degrees (`Point(lat, lon)`) |
| `enum class LineStyle { Coast, Border, Water, Route }` | a line's theme colour (dim, fainter, dim towards accent, accent) |
| `struct Line { std::vector<Point> points; LineStyle style; Rgb color; bool useColor; }` | one polyline |
| `struct Marker { lat, lon, heading, label, detail, color, useColor, highlight, trail }` | something on the map: `heading` in degrees clockwise from north (NaN: a dot), `highlight` draws it in the theme's bad colour with a bold label (an emergency), `trail` oldest first |
| `setLines(lines)`, `lines()` | the background lines (their boxes are computed here) |
| `std::vector<Marker> markers` | drawn in order, the selected one on top |
| `int selected` | index into `markers` (-1: none), its label always shown |
| `setCenter(lat, lon)`, `centerLat()`, `centerLon()` | the middle of the view (latitude clamped to ±85°, NaN ignored) |
| `setSpanKm(km)`, `spanKm()` | the view's height in km (0.5 .. 40 000) |
| `zoom(factor, x, y)` | closer by `factor` (> 1), keeping cell (x, y) on the same place (x, y < 0: the middle) |
| `pan(dx, dy)` | moves by cells (dx > 0 shows what is east, dy > 0 what is south) |
| `setHome(lat, lon)`, `homeLat`, `homeLon` | a `+` there, the rings' centre, Home's target (NaN: none) |
| `setRings(km)`, `ringKm` | a ring every `km` (0: none; negative: about three rings in view, round numbers) |
| `bool showLabels, showTrails, showGrid` | marker labels, trails, the grid on views wider than 2000 km (all default true) |
| `std::string title` | written top-left |
| `cellOf(lat, lon, x, y)` | where a place is drawn (fractional cells); false outside the widget |
| `placeAt(x, y, lat, lon)` | the place under a (fractional) cell |
| `markerAt(x, y)` | the marker nearest a cell within two cells, or -1 |
| `std::function<void(int)> onSelect` | a click on a marker |
| `std::function<void()> onViewChange` | after a pan or zoom by the user |
| Widget overrides | focusable; `preferredSize` (what is offered), `draw`, `handle` |

---

## export.h

Pictures (and PNG files) of what a program shows.

### ScreenshotOptions

| Member | Meaning |
|--------|---------|
| `ScreenshotOptions()` | 8 x 16, bold thicker |
| `int cellWidth, cellHeight` | pixels per cell (default 8 x 16; at least 2); text is the 5x7 font scaled by `cellWidth / 6` and `cellHeight / 8` |
| `bool boldThicker` | Bold drawn twice, one pixel apart (default true); Dim, Reverse, Underline, Strike always applied; Italic, Blink ignored |

### screenshot functions

```cpp
std::string error;
gfx::ui::saveScreenshot(app, "screen.png", error);
gfx::Image part = gfx::ui::screenshotWidget(app, plot);
```

| Function | Meaning |
|----------|---------|
| `void drawCell(Image& out, const Rect& box, const Cell& cell, const ScreenshotOptions& options = ScreenshotOptions())` | one cell into the pixel box (background, glyph, underline / strike), clipped |
| `Image screenshot(const Surface& surface, const Rect& cells, const ScreenshotOptions& options = ...)` | the cells of `cells` (clipped) as a picture; empty when nothing is left |
| `Image screenshot(const Surface& surface, const ScreenshotOptions& options = ...)` | the whole surface |
| `Image screenshot(App& app, const ScreenshotOptions& options = ...)` | the App's last frame (empty before the first) |
| `Image screenshot(App& app, const Rect& cells, const ScreenshotOptions& options = ...)` | a rectangle of it |
| `Image screenshotWidget(App& app, const Widget& widget, const ScreenshotOptions& options = ...)` | one widget as drawn last frame (empty if not shown) |
| `bool saveScreenshot(App& app, const std::string& path, std::string& error, const ScreenshotOptions& options = ...)` | `screenshot(app)` as a PNG; false + error on failure or before the first frame |

### ChartImageOptions

What `renderImage()` draws besides the data.

| Member | Meaning |
|--------|---------|
| `ChartImageOptions()` | everything on, 1-pixel lines, fill 0.35, Font5x7 x 1 |
| `static ChartImageOptions from(const Plot& plot)` | grid and axes as the widget's `showGrid` / `showAxes` |
| `bool background` | fill with `Theme::background` first (default true) |
| `bool grid` | dotted grid at the plot's ticks (default true) |
| `bool axes` | number labels left and below (default true) |
| `bool markers` | marker lines and labels (default true) |
| `bool bands` | shaded bands (default true) |
| `int lineWidth` | series line width in pixels (default 1) |
| `double fillAlpha` | filled series' area opacity over the background (default 0.35) |
| `Font font` | labels (default Font5x7) |
| `int fontScale` | default 1 |

### chart export functions

| Function | Meaning |
|----------|---------|
| `void plotRange(const Plot& plot, double& lo, double& hi)` | the y range an export uses: yMin..yMax when set, else the data's with `symmetric` / `minSpan` (no `rangeFall` smoothing) |
| `void renderImage(const Plot& plot, Image& out, const Rect& area, const Theme& theme)` | the plot at pixel resolution into `area` of `out` (options from the plot) |
| `void renderImage(const Plot& plot, Image& out, const Rect& area, const Theme& theme, const ChartImageOptions& options)` | with options |
| `void renderImage(const Waterfall& waterfall, Image& out, const Rect& area, const Theme& theme)` | raw rows (when `keepRows > 0`) through the colormap, newest at the top, stretched; else `history()` scaled; else the background |
| `int waterfallRows(const Waterfall& waterfall)` | natural export height: `rows().size()`, else `history().height()` |

Geometry of `renderImage(plot ...)` without axes: the data area is `area`; a
value v is at row `top + (h - 1) - round((v - lo) / (hi - lo) * (h - 1))`;
pixel column c shows values `floor(c * n / w)` .. `floor((c + 1) * n / w) - 1`.

### ImageComposer

A report picture made of sections stacked top to bottom, all `width` pixels
wide, on the theme's background. Each section is drawn when added. Heights
in pixels. Every adder returns `*this`.

```cpp
gfx::ui::ImageComposer c(1024, app.theme());
c.caption("14.074 MHz USB", 14, "2026-11-29 12:00 UTC")
 .plot(spectrum, 200)
 .waterfall(waterfall, 300)
 .text("Notes", 1);
std::string error;
if (!c.save("snapshot.png", error)) app.notify(error);
```

| Member | Meaning |
|--------|---------|
| `explicit ImageComposer(int width, const Theme& theme = gfx::theme("amber"))` | width at least 1 |
| `ImageComposer& caption(const std::string& text, int heightPx = 14, const std::string& right = "")` | a bar in the panel colour, `text` in accent at the left (scale `max(1, (heightPx - 4) / 8)`), `right` in the text colour |
| `ImageComposer& text(const std::string& text, int scale = 1, Align align = Align::Left, int heightPx = 0)` | lines (`'\n'`) in the text colour, 5x7 font, 2-pixel margin; 0 = just tall enough |
| `ImageComposer& text(const std::string& text, Rgb color, int scale = 1, Align align = Align::Left, int heightPx = 0)` | in a colour |
| `ImageComposer& plot(const Plot& plot, int heightPx)` | via `renderImage` with the plot's options |
| `ImageComposer& plot(const Plot& plot, int heightPx, const ChartImageOptions& options)` | with options |
| `ImageComposer& waterfall(const Waterfall& waterfall, int heightPx = 0)` | 0 = one pixel row per kept row; nothing added when that is 0 |
| `ImageComposer& image(const Image& picture, int heightPx = 0, bool keepAspect = true)` | scaled to the width; 0 = proportional height; otherwise fitted and centred (or stretched) |
| `ImageComposer& gap(int heightPx)` | empty space |
| `ImageComposer& custom(int heightPx, std::function<void(Canvas& canvas, const Rect& area)> draw)` | your own drawing, clip set to the section |
| `ImageComposer& setBackground(Rgb color)` | background of what is not covered (default `Theme::background`) |
| `int width() const` | |
| `int height() const` | sum of the sections |
| `int sections() const` | number added (gaps included) |
| `Rect section(int index) const` | where section i is |
| `const Theme& theme() const` | |
| `const Image& result() const` | the picture (empty while nothing added) |
| `std::string png() const` | PNG bytes |
| `bool save(const std::string& path, std::string& error) const` | false + error on failure or when empty |
| `void clear()` | start again |

---

## testing.h

### TestScreen

Runs an App offscreen at a fixed size with a clock the test moves; every
input draws a frame afterwards. Patterns:
[ADVANCED.md](ADVANCED.md#testing-without-a-terminal).

```cpp
gfx::ui::App app;
gfx::ui::Button ok("OK");
bool pressed = false;
ok.onPress = [&]() { pressed = true; };
app.setLayout(gfx::ui::column().add(ok, gfx::ui::fixed(1)));
gfx::ui::TestScreen screen(app, 40, 10);
assert(screen.contains("[ OK ]"));
screen.clickText("OK");
assert(pressed);
screen.advance(2.0);
```

| Member | Meaning |
|--------|---------|
| `TestScreen(App& app, int columns, int rows)` | fixes the App's size and clock (t = 1000 s) and draws |
| `void frame()` | draws (after changing widgets directly) |
| `void advance(double seconds)` | moves the clock (timers run, notices expire) and draws |
| `double time() const` | the clock |
| `void resize(int columns, int rows)` | as a terminal resize; draws |
| `void key(int key, bool shift = false, bool ctrl = false, bool alt = false)` | one key |
| `void type(const std::string& text)` | each code point as a key |
| `void click(int x, int y, terminal::MouseButton button = terminal::MouseButton::Left)` | press and release |
| `bool clickText(const std::string& text)` | clicks the middle of the first place `text` is shown; false if not shown |
| `void drag(int x0, int y0, int x1, int y1)` | press, drag in steps, release |
| `void wheel(int x, int y, bool up)` | one wheel notch |
| `int columns() const`, `int rows() const` | screen size |
| `std::string row(int y) const` | a row's text, trailing spaces trimmed |
| `std::string text() const` | every row, `'\n'` between |
| `bool contains(const std::string& text) const` | |
| `bool find(const std::string& text, int& x, int& y) const` | where `text` starts |
| `const Cell& at(int x, int y) const` | a cell (colours, attributes); not range checked |
| `App& app()` | |

---

## tui.h

One include for the whole interface toolkit: `canvas.h`, `color.h`,
`graphicx.h`, `png.h`, `terminal.h`, `ui.h`, `widgets.h`, `actions.h`,
`charts.h`, `controls.h`, `dialogs.h`, `export.h`, `form.h`, `layout.h`,
`richtext.h`, `testing.h`, `views.h`. Not `image_io.h` (include it to load
picture files).

```cpp
#include <graphicx/tui.h>
int main() {
    gfx::ui::App app;
    gfx::ui::Button quit("Quit");
    quit.onPress = [&]() { app.quit(); };
    app.setLayout(gfx::ui::column().add(quit, gfx::ui::fit()));
    app.run();
}
```
