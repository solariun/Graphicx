<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="logos/graphicx-logo-on-dark.svg">
    <img alt="Graphicx" src="logos/graphicx-logo-on-light.svg" width="440">
  </picture>
</p>

<p align="center"><b>Pictures, video and complete user interfaces in any text terminal.</b><br>
C++11 · zero dependencies · MIT · Linux &amp; macOS</p>

# Graphicx

Draw pictures, animations, video **and complete user interfaces** in a text
terminal, in C++11, with no dependencies.

It is made for every level of experience: a beginner gets a good-looking,
mouse-and-keyboard program in ten lines with the defaults; an expert can
change everything, write new widgets, run their own main loop and test the
whole interface offscreen.

Use only the layers you need:

| Layer | Headers | What it gives you |
|-------|---------|-------------------|
| Pictures | `graphicx.h`, `image_io.h`, `png.h` | any `gfx::Image` as terminal text (half blocks, ASCII, colored ASCII), `gfx::Screen` for 60 fps animation and video with only the changed cells sent; load JPG/PNG/BMP/GIF, save PNG |
| Drawing | `canvas.h`, `color.h` | a pixel canvas: lines (anti-aliased, thick, dashed), rectangles, rounded rectangles, circles, ellipses, arcs, pies, polygons, gradients, images, two bitmap fonts; colors, colormaps (Turbo, Inferno, Viridis ...) and themes |
| Cells | `ui.h` | a cell surface with boxes, text and pictures in half blocks, quadrants or braille; a diff renderer; braille dot plotting |
| Interfaces | `widgets.h`, `views.h`, `controls.h`, `charts.h`, `richtext.h` | an `App` (focus, mouse, keys, popups, timers, notices) and ~40 widgets: buttons, toggles, sliders, inputs, drop-downs, spin boxes, check lists, trees, tables (sortable), tabs (closable), menus, dialogs, text logs, rich (colored) text, meters, level meters, gauges, heatmaps, plots, waterfalls, strips and raster pictures, big text |
| Composition | `layout.h`, `actions.h`, `dialogs.h`, `form.h` | layouts that adapt to the window (no coordinates), actions shared by keys, menus and toolbars, ready-made dialogs, forms bound to your variables |
| Tools | `testing.h`, `export.h` | `TestScreen` to test an interface offscreen; screenshots and high-resolution chart exports to PNG |

```
********************++++++++++++++++++++++++====================
******************++++++++++++++++++++++++======================
*****************++++++++++++++++++++++++=======================
***************++++++++++++++++++++++++=========================
*************+++++++++++++++++++++++++========================--
************++++++++++++++++++++++++========================----
```

(`examples/hello.cpp`, ASCII style.)

Graphicx turns any picture (photo, game screen, video frame, generated
image) into terminal text, in one of three styles:

| Style | Looks like | Use it for |
|-------|------------|------------|
| `Blocks` (default) | `▀` half blocks with a foreground **and** a background color: 2 pixels per character, full color | the best picture |
| `AsciiColor` | ASCII characters (` .:-=+*#%@`) chosen by brightness, each in its pixels' color, no background | a retro look that keeps the colors |
| `Ascii` | the same characters with **no escape codes at all** | plain text: files, e-mail, any terminal, logs |

Colors are sent as the xterm 256-color palette (works almost everywhere) or
as 24-bit truecolor.

Graphicx was extracted from [TBoyEmu](https://github.com/solariun/TBoyEmu), a
Game Boy / GBA emulator that runs in the terminal, which uses it for every
frame.

---

## Quick start

```bash
make            # library + tools + examples
make test       # unit tests
./bin/gfx-convert photo.jpg                 # show a picture
./bin/gfx-convert -s ascii -w 80 -o photo.txt photo.jpg
./bin/gfx-play movie.mp4                    # play a video (needs ffmpeg)
./bin/example-animation                     # a full-screen animation
```

A complete program:

```cpp
#include <graphicx/graphicx.h>
#include <graphicx/image_io.h>
#include <iostream>

int main() {
    gfx::Image photo = gfx::loadImage("cat.jpg");   // JPG, PNG, BMP, GIF...
    gfx::Options options;
    options.columns = 80;                           // 80 characters wide
    std::cout << gfx::render(photo, options);
}
```

```bash
c++ -std=c++11 -Igraphicx/include main.cpp graphicx/build/libgraphicx.a -o show
```

A complete interface (mouse and keyboard, any window size):

```cpp
#include <graphicx/tui.h>   // the whole interface toolkit

int main() {
    gfx::ui::App app;                                       // the amber theme
    gfx::ui::Label hello("Hello! Press the button or q.");
    gfx::ui::Button quit("Quit");
    quit.onPress = [&]() { app.quit(); };
    app.actions().add("quit", "Quit", [&]() { app.quit(); }).key('q');
    app.setLayout(gfx::ui::column().padding(1).add(hello, gfx::ui::fixed(1)).add(quit, gfx::ui::fit()));
    app.run();                                              // until Quit, q or Ctrl+C
}
```

### Where to go next

| Read | When |
|------|------|
| [docs/GUIDE.md](docs/GUIDE.md) | you are new: a step-by-step tutorial, from the first app to a dashboard |
| [docs/GRAPHICS.md](docs/GRAPHICS.md) | pictures, drawing, colormaps, animation, PNG |
| [docs/COOKBOOK.md](docs/COOKBOOK.md) | "how do I ...?" recipes |
| [docs/ADVANCED.md](docs/ADVANCED.md) | custom widgets, layout and action internals, your own main loop, testing, performance |
| [docs/REFERENCE.md](docs/REFERENCE.md) | every class and function |
| [CONTRIBUTING.md](CONTRIBUTING.md) | the rules for changing Graphicx |
| [spec.md](spec.md) | the specification: decisions, requirements, evidence, open problems |
| `examples/` | small programs: `ui-*` for interfaces, `gfx-*` for pictures |

Requirements: a C++11 compiler. The core has no dependencies. Image loading
bundles stb_image. The terminal helpers need a POSIX system (macOS, Linux).
The video player needs `ffmpeg` and `ffprobe` installed.

---

## Using Graphicx in your project

Pick one:

1. **Copy the files.** Add `include/` to your include path and compile the
   `.cpp` files you need (or simply all of `src/*.cpp`):
   - `src/graphicx.cpp`: always (the core).
   - `src/image_io.cpp`: to load picture files. Add `-isystem third_party`.
   - `src/terminal.cpp`: for full-screen mode, terminal size and keys.
   - everything else in `src/` for interfaces (they need each other).
2. **Static library.** Run `make lib`, then build with
   `-I<path>/include` and link `<path>/build/libgraphicx.a`.
3. **Git submodule.** This is how TBoyEmu uses it:
   ```bash
   git submodule add https://github.com/solariun/Graphicx.git external/Graphicx
   ```
   Then compile `external/Graphicx/src/graphicx.cpp` with
   `-Iexternal/Graphicx/include`.

---

## API

Everything is in namespace `gfx`. The headers are fully commented; this is
the overview.

### Pictures: `gfx::Image`, `gfx::Rgb`

```cpp
gfx::Image img(320, 200);                        // black 320 x 200
img.set(10, 20, gfx::rgb(255, 128, 0));          // one pixel
gfx::Rgb c = img.get(10, 20);
gfx::Rgb* line = img.row(20);                    // fast access to a row

gfx::Image a = gfx::Image::fromRgb24(bytes, w, h);     // R,G,B bytes (ffmpeg rgb24)
gfx::Image b = gfx::Image::fromRgba32(bytes, w, h);    // R,G,B,A bytes
gfx::Image c = gfx::Image::fromRgb555(words, w, h);    // 15-bit (Game Boy Color, GBA)
gfx::Image d = gfx::loadImage("file.png");             // image_io.h; throws gfx::ImageError
```

### Options: `gfx::Options`

| Field | Default | Meaning |
|-------|---------|---------|
| `style` | `Style::Blocks` | `Blocks`, `AsciiColor` or `Ascii` |
| `colorMode` | `ColorMode::Palette256` | `Palette256` or `TrueColor` |
| `filter` | `Filter::Box` | `Box` averages (photos, video). `Nearest` keeps crisp pixels (pixel art) |
| `columns`, `rows` | `0`, `0` | size in characters. Both 0: 1 column per pixel. One set: the other follows the aspect ratio. Both set: exact size |
| `ramp` | `" .:-=+*#%@"` | ASCII characters, emptiest first |
| `invert` | `false` | ASCII for light terminal backgrounds |
| `contrast` | `0` | contrast change: `0.10` = +10%, `-0.10` = -10%, `-1` = flat gray (every style) |
| `brightness` | `0` | brightness change: `0.10` = +10%, `-0.10` = -10%, `1` = white, `-1` = black (applied after contrast) |

Helpers:
- `gfx::fit(w, h, maxColumns, maxRows, columns, rows)`: the largest size
  that fits, keeping proportions.
- `gfx::gridSize(...)`: the size render() will use.
- `gfx::styleName()` / `gfx::parseStyle()`: convert a style to and from
  `"blocks"`, `"ascii-color"` or `"ascii"`.

A terminal character is about twice as tall as it is wide, so one character
stands for 1×2 pixels. That's why a 160×144 picture becomes 160×72
characters.

### One picture: `gfx::render()`

```cpp
std::string text = gfx::render(image, options);
```

It returns complete lines with no cursor movement. You can print the text,
save it to a file, or `cat` it later. Each line ends with a color reset and
`\n`. `Style::Ascii` output is pure text.

### Animation and video: `gfx::Screen`

```cpp
gfx::Screen screen(options);
screen.setOrigin(1, 1);             // terminal row / column of the top-left corner
for (;;) {
    update(frame);                  // your gfx::Image
    std::string out = screen.draw(frame);  // only the cells that changed
    write(1, out.data(), out.size());
}
```

- **Diffing:** `Screen` remembers what each cell shows and sends only the
  differences, which makes 60 fps practical.
- **Synchronized output:** each frame is wrapped in `CSI ?2026h … CSI ?2026l`,
  so terminals that support it show the frame all at once. Turn this off
  with `setSynchronized(false)` if you add your own text to the frame.
- **`invalidate()`:** forces a full repaint, e.g. after you clear the screen.
- **`invalidateCells(row, col, rows, cols)`:** repaints a rectangle, e.g.
  after drawing a message over the picture.
- **`draw(frame, out)`:** appends to a string you reuse, so there's no
  allocation per frame.

`Screen` never writes to the terminal itself. Send the bytes wherever you
want: stdout, a socket, or a file to replay later (TBoyEmu records "movies"
this way).

### Palette: `paletteColor`, `nearestPaletteIndex`, `brightness`

- `paletteColor(i)`: the RGB value of xterm palette entry 16–255.
- `nearestPaletteIndex(rgb)`: the closest entry. It's exact, and fast
  thanks to a ~2 MB table built once, on first use (about 0.2 s).
- `brightness(rgb)`: perceived brightness, 0–255 (Rec. 601).

Entries 0–15 are never used, because every terminal theme changes them.

### Terminal helpers: `graphicx/terminal.h`

```cpp
gfx::terminal::Size s = gfx::terminal::size();        // columns, rows
gfx::terminal::Session session;     // alternate screen, hidden cursor, keys without Enter
session.write(text);
int key = session.readKey(16);      // waits up to 16 ms; 'q', KeyEscape, KeyUp, ...
if (gfx::terminal::Session::resized()) { /* the terminal changed size */ }
```

The terminal is restored when the `Session` object goes away.

Full input for interactive programs: keys with modifiers, function keys,
Unicode, and the mouse.

```cpp
session.enableMouse(true);                 // clicks, drags, wheel (SGR 1006)
gfx::terminal::Event e;
if (session.readEvent(e, 16)) {
    if (e.type == gfx::terminal::EventType::Key && e.key == gfx::terminal::KeyF5) { ... }
    if (e.type == gfx::terminal::EventType::Mouse && e.button == gfx::terminal::MouseButton::Left)
        click(e.x, e.y);                    // 0-based cell
    if (e.type == gfx::terminal::EventType::Resize) relayout();
}
```

`gfx::terminal::parseEvent(bytes, event)` parses raw input yourself (it is what
`readEvent` uses).

### Drawing: `graphicx/canvas.h` and `graphicx/color.h`

```cpp
gfx::Image img(160, 96);
gfx::Canvas c(img);
c.clear(gfx::hex(0x101018));
c.fillCircle(40, 48, 30, gfx::hex(0xffb000));
c.lineAA(0, 95, 159, 0, gfx::hex(0x40d0ff));          // anti-aliased
c.thickLine(10, 10, 150, 20, 3, gfx::hex(0xffffff));
c.fillRoundRect(gfx::rect(90, 40, 60, 30), 6, gfx::hex(0x3080ff));
c.pie(120, 60, 20, 0, 270, gfx::hex(0xff4060));        // degrees, counter-clockwise
c.fillPolygon(points, gfx::hex(0x40e080));             // even-odd rule
c.gradient(gfx::rect(0, 90, 160, 6), gfx::Colormap::Turbo);
c.text(4, 4, "HELLO", gfx::hex(0xffffff), gfx::Font::Font5x7, 2);   // scale 2
c.scroll(gfx::rect(0, 0, 160, 96), 0, 1, gfx::hex(0));               // waterfalls
std::cout << gfx::render(img);
```

Everything is clipped to the image and to `setClip()`. Save any `Image` as PNG with
`gfx::savePng(path, image, error)` (`graphicx/png.h`: its own deflate, no zlib; grey
images are written as greyscale). Colors:
`gfx::hex`, `gfx::hsv`, `gfx::lerp`, `gfx::blend`, `gfx::scale`;
`gfx::colormap(map, t)` for `Classic`, `Turbo`, `Inferno`, `Viridis`, `Ice`,
`Grey`, `Amber`, `Green`, `Hot`; `gfx::theme(name)` for the interface themes
`amber`, `orange`, `lime`, `green`, `cyan`, `vfd`, `blue`, `violet`, `rose`,
`mono`, `light`.

### Interfaces: `graphicx/ui.h`

The cell layer. A `Surface` is what the screen should show; a `Painter`
draws on part of it (clipped, local coordinates); a `Display` sends only the
cells that changed.

```cpp
gfx::ui::Surface surface(80, 24);
gfx::ui::Painter p(surface);
p.fill(gfx::hex(0x101010));
p.box(gfx::rect(0, 0, 80, 24), gfx::hex(0xffb000), gfx::ui::Border::Rounded, " Title ");
p.text(2, 2, "Bold text", gfx::hex(0xffffff), gfx::ui::Bold);
p.bar(gfx::rect(2, 4, 30, 1), 0.65, gfx::hex(0x40d060), gfx::hex(0x202020));  // 1/8-cell steps
p.image(gfx::rect(2, 6, 40, 12), img, gfx::ui::PixelMode::Braille);
gfx::ui::Display display;          // truecolor; Palette256 for older terminals
std::string out;
display.render(surface, out);      // only what changed since the last call
session.write(out);
```

| `PixelMode` | Pixels per cell | Best for |
|-------------|-----------------|----------|
| `HalfBlocks` | 1 x 2, two exact colors | photos, video, waterfalls |
| `Quadrants` | 2 x 2, two colors | sharper shapes, big text |
| `Braille` | 2 x 4, two colors | line art, plots, fine detail |
| `Ascii` | 1 x 2, one color | retro look |

`DotCanvas` plots braille dots directly (2x4 per cell, drawn over the
background that is there): the basis of the charts. Layout helpers split a
rectangle into rows or columns: `splitRows(r, {fixed(3), flex(), percent(25)}, gap)`.

### Widgets: `graphicx/widgets.h`

```cpp
using namespace gfx::ui;
App app(gfx::theme("amber"));
Slider volume("Volume", 0, 100, 50);
Toolbar toolbar;
StatusBar status;
app.actions().add("quit", "Quit", [&]() { app.quit(); }).key('q');     // a key ...
app.actions().add("louder", "Louder", [&]() { volume.set(volume.value + 5); }).key('+');
toolbar.action("louder").action("quit");                                // ... and a button
app.setLayout(column()
                  .add(toolbar, fit())                // as many rows as it needs
                  .add(Layout(volume).padding(1), fixed(3))
                  .add(spacer(), flex())              // what is left
                  .add(status, fixed(1)));
app.every(1.0, [&]() { app.notify("tick"); });      // timers; notices show in the status bar
app.run(30, [&]() { /* update values before each frame */ });
```

Older programs that place widgets themselves (`onLayout`, `bounds`) keep
working.

The `App` keeps the focus (Tab / Shift+Tab, or a click), sends keys to the
focused widget and then to `bindKey` bindings, sends mouse events to the
widget under the pointer (drags and the release go to the widget that got
the press), and draws popups (`openPopup`, for menus and modal dialogs) on
top. Programs with their own loop call `app.dispatch(event)` and
`app.frame(out)`.

| Widget | What it is |
|--------|------------|
| `Label`, `Panel`, `Separator`, `StatusBar` | text, titled frames, lines, a status row with left / right segments |
| `Splitter` (`split()` in layouts) | a bar the mouse drags to resize two panes, side by side or one above the other, on a cell of its own or on a frame's border |
| `Led`, `Spinner`, `ProgressBar` | on/off light, activity spinner, smooth progress bar |
| `Meter` | level meter with zones, peak hold and a scale (S-meters, VU) |
| `Sparkline`, `BarChart` | small history graph, vertical bars with labels |
| `Plot` | line / area chart in braille with axes, grid, several series, markers and shaded bands; peak-preserving for spectra; `onMouse(x, y, event)` gives the value under the pointer |
| `Waterfall` | scrolling spectrogram with a colormap, markers, `onMouse(fraction, event)` |
| `BigText` | large text from the built-in fonts (e.g. a frequency display) |
| `ImageView` | any `gfx::Image`, aspect kept |
| `Button`, `Toggle`, `RadioGroup` | push / toggle buttons, check boxes, segmented choices |
| `Slider`, `TextInput` | value with keys, wheel and drag; one-line editor with filter and cursor |
| `ListBox`, `Table`, `Tabs` | scrolling lists and tables with selection, tab bar (names lose their padding when they would not fit) |
| `Menu`, `Dialog` | popup menu with shortcuts and check marks, modal message box |
| `Toolbar` (`actions.h`) | buttons and drop-down menus from actions; wraps onto more rows |
| `InputDialog` (`dialogs.h`) | one-line question with OK / Cancel (what `app.ask` uses) |
| `TextView`, `StripView`, `RasterView`, `ScrollView`, `LevelMeter` (`views.h`) | a log that follows its tail, a strip of columns pushed in at the right, a picture built row by row, anything scrollable, several level meters |
| `RichLabel` (`richtext.h`) | text with `[b]bold[/b] [good]colors[/]` markup |
| `Dropdown`, `SpinBox`, `CheckList`, `TreeView`, `KeyValue` (`controls.h`) | combo box, number with arrows, list of check boxes, tree, aligned properties |
| `Form` (`form.h`) | labelled fields bound to your variables, laid out by itself |
| `Heatmap`, `Gauge`, `Scatter`, `PolarPlot`, `Timeline` (`charts.h`) | a grid of values in colour, a dial, a cloud of points (a constellation) with accuracy circles, a sky plot (azimuth / elevation), lanes of spans along a time axis |
| `MapView` (`maps.h`) | a map of the earth: coastlines and borders you give it, markers that move live with arrows, labels and trails, range rings, pan and zoom |

Every widget takes its colors from the `Theme`, so every theme works
everywhere, and everything clickable also works from the keyboard.

---

## Tools

### gfx-convert: a picture in the terminal, or saved as text

```
gfx-convert [options] IMAGE
  -s, --style S       blocks (default) | ascii-color | ascii
  -w, --width N       width in characters (default: terminal width, 80 if not a terminal)
  -H, --height N      height in lines (default: keeps the proportions)
      --fit           fit width AND height in the terminal
      --truecolor     24-bit colors
      --nearest       crisp resizing for pixel art
      --invert        ASCII styles on light backgrounds
      --contrast P    contrast change, e.g. 10% or -10%
      --brightness P  brightness change, e.g. 10% or -10%
      --ramp CHARS    ASCII characters from empty to dense
  -o, --output FILE   save instead of printing
```

### gfx-play: a demo video player (picture only, no sound)

```
gfx-play [options] VIDEO
  -s, --style S      blocks (default) | ascii-color | ascii
      --truecolor    24-bit colors
      --invert       ASCII styles on light backgrounds
      --contrast P   contrast change, e.g. 10% or -10%
      --brightness P brightness change, e.g. 10% or -10%
      --loop         start again at the end
      --ffmpeg PATH / --ffprobe PATH   programs to use (default: from the PATH)
keys: space = pause / resume, q or Esc = quit
```

- **Install ffmpeg:** `brew install ffmpeg` (macOS) or `apt install ffmpeg`
  (Debian/Ubuntu).
- **Decoding:** ffmpeg decodes the video and scales it to exactly the
  character grid that fits your terminal.
- **Timing:** frames play at the video's real frame rate. When the terminal
  can't keep up, frames are dropped rather than slowing down.
- **Resizing:** resizing the terminal restarts ffmpeg at the same position
  with the new size.
- **Speed:** full-color blocks in a big window can need several MB/s of
  text. If a video drops frames, use a smaller window or an ASCII style.

### gfx-snap: a terminal program's screen as a PNG

```
gfx-snap [options] -o FILE.png -- PROGRAM [ARGS...]
  -w N          columns (default 120)
  -h N          rows (default 36)
  -t S          seconds before the screenshot (default 2)
  -k S:TEXT     type TEXT at S seconds (repeatable; \e \r \n \t escapes)
  --cell WxH    pixels per cell (default 8x16)
  --trim        leave out the empty rows and columns (programs that print and end)
  --max-rows N  at most the first N rows
```

- **No terminal window needed:** the program runs in a pseudo-terminal; a
  small terminal emulator (UTF-8, cursor moves, erase, scrolling, the
  alternate screen, 16 / 256 / 24-bit colours) reads what it writes into a
  `gfx::ui::Surface`, and `gfx::ui::screenshot()` makes the picture.
- **When:** at `-t` seconds, or when the program ends if that is sooner; then
  the program gets `q`, and SIGTERM / SIGKILL if it does not quit.
- **Mouse:** `-k` can type SGR mouse reports (`\e[<0;X;YM` press,
  `\e[<32;X;YM` drag, `\e[<0;X;Ym` release) to click and drag.
- `make screenshots` uses it for every example (`tools/screenshots.sh`).

---

## Examples

`make examples` builds every program in `examples/` as `bin/example-<name>`.
Each one is short and commented for learners; the guides say which to read
when.

Every picture below is what the example really drew: `make screenshots` runs
each one in a 120 x 36 pseudo-terminal with `gfx-snap` (see Tools) and saves
its screen in `docs/img/examples/`. The examples that print and end show their
first 48 rows; `gfx-chart-image`, `gfx-png-save` and `ui-screenshot` show the
PNG file they write; `ui-custom-widget` has a sine wave drawn on it with the
mouse first, `ui-dialogs` has its message open, `ui-main-loop` has been
started.

**Interfaces** (`ui-*`, see [docs/GUIDE.md](docs/GUIDE.md) and [docs/COOKBOOK.md](docs/COOKBOOK.md))

| Screen | Example | Shows |
|--------|---------|-------|
| <img src="docs/img/examples/ui-hello.png" width="320" alt="ui-hello"> | `ui-hello` | the smallest complete interface (a label, buttons, a layout, `run()`) |
| <img src="docs/img/examples/ui-form.png" width="320" alt="ui-form"> | `ui-form` | a settings `Form` bound to variables, a notice on Save, confirm before quitting |
| <img src="docs/img/examples/ui-layout.png" width="320" alt="ui-layout"> | `ui-layout` | every layout container and size kind; a sidebar that disappears on narrow screens |
| <img src="docs/img/examples/ui-dialogs.png" width="320" alt="ui-dialogs"> | `ui-dialogs` | `message`, `ask` (with validation), `confirm`, a popup menu, notices in each tone |
| <img src="docs/img/examples/ui-actions-menus.png" width="320" alt="ui-actions-menus"> | `ui-actions-menus` | actions with keys, a toolbar with menus, a right-click menu, generated help |
| <img src="docs/img/examples/ui-controls.png" width="320" alt="ui-controls"> | `ui-controls` | every input control: drop-down, spin box, slider, toggles, radio groups, check list, closable tabs |
| <img src="docs/img/examples/ui-log-viewer.png" width="320" alt="ui-log-viewer"> | `ui-log-viewer` | a `TextView` that follows its tail, coloured markup, filtering |
| <img src="docs/img/examples/ui-charts.png" width="320" alt="ui-charts"> | `ui-charts` | `Plot` with markers and bands, `BarChart`, `Heatmap`, `Gauge` styles; the RPM gauge takes a typed value (click it), checked against its range |
| <img src="docs/img/examples/ui-dashboard.png" width="320" alt="ui-dashboard"> | `ui-dashboard` | gauges, level meters, sparklines, plots and a heatmap fed by timers |
| <img src="docs/img/examples/ui-spectrum.png" width="320" alt="ui-spectrum"> | `ui-spectrum` | a pretend radio: spectrum, waterfall and S-meter, tuned with the mouse |
| <img src="docs/img/examples/ui-file-browser.png" width="320" alt="ui-file-browser"> | `ui-file-browser` | a lazily loaded `TreeView`, a sortable `Table`, details in a `KeyValue` |
| <img src="docs/img/examples/ui-themes.png" width="320" alt="ui-themes"> | `ui-themes` | every theme, switched live; a custom theme; 256-colour mode |
| <img src="docs/img/examples/ui-custom-widget.png" width="320" alt="ui-custom-widget"> | `ui-custom-widget` | for experts: two widgets written from scratch (DotCanvas, Painter, mouse drag) |
| <img src="docs/img/examples/ui-main-loop.png" width="320" alt="ui-main-loop"> | `ui-main-loop` | your own main loop (`readEvent` → `dispatch` → `frame`) |
| <img src="docs/img/examples/ui-screenshot.png" width="320" alt="ui-screenshot"> | `ui-screenshot` | screenshots and an `ImageComposer` report as PNG, no terminal needed |
| <img src="docs/img/examples/ui-testing.png" width="320" alt="ui-testing"> | `ui-testing` | testing an interface offscreen with `TestScreen` (PASS/FAIL) |
| <img src="docs/img/examples/dashboard.png" width="320" alt="dashboard"> | `dashboard` | the original tour of the basic widgets |

**Pictures** (`gfx-*`, see [docs/GRAPHICS.md](docs/GRAPHICS.md))

| Screen | Example | Shows |
|--------|---------|-------|
| <img src="docs/img/examples/gfx-hello-picture.png" width="320" alt="gfx-hello-picture"> | `gfx-hello-picture` | an Image, a Canvas and `render()` in five lines |
| <img src="docs/img/examples/gfx-shapes.png" width="320" alt="gfx-shapes"> | `gfx-shapes` | every Canvas primitive in a gallery; `--png` export |
| <img src="docs/img/examples/gfx-text.png" width="320" alt="gfx-text"> | `gfx-text` | both built-in fonts, scales, alignment, effects |
| <img src="docs/img/examples/gfx-colormaps.png" width="320" alt="gfx-colormaps"> | `gfx-colormaps` | every colormap; a heat map with any of them |
| <img src="docs/img/examples/gfx-pixel-modes.png" width="320" alt="gfx-pixel-modes"> | `gfx-pixel-modes` | one picture in half blocks, quadrants, braille and ASCII |
| <img src="docs/img/examples/gfx-image-file.png" width="320" alt="gfx-image-file"> | `gfx-image-file` | load a picture file and fit it to the terminal, with options |
| <img src="docs/img/examples/gfx-palette.png" width="320" alt="gfx-palette"> | `gfx-palette` | the 256-colour palette, nearest colours, brightness and contrast |
| <img src="docs/img/examples/gfx-gauge-canvas.png" width="320" alt="gfx-gauge-canvas"> | `gfx-gauge-canvas` | dial gauges drawn with Canvas |
| <img src="docs/img/examples/gfx-png-save.png" width="320" alt="gfx-png-save"> | `gfx-png-save` | paint a picture and save it as PNG |
| <img src="docs/img/examples/gfx-chart-image.png" width="320" alt="gfx-chart-image"> | `gfx-chart-image` | a complete chart drawn into an image and saved as PNG |
| <img src="docs/img/examples/gfx-picture-panel.png" width="320" alt="gfx-picture-panel"> | `gfx-picture-panel` | pictures inside a text interface (`Painter::image`, `DotCanvas`) |
| <img src="docs/img/examples/gfx-clock.png" width="320" alt="gfx-clock"> | `gfx-clock` | an analogue clock, animated |
| <img src="docs/img/examples/gfx-plasma.png" width="320" alt="gfx-plasma"> | `gfx-plasma` | the animation loop with `gfx::Screen`: timing, resize, colour modes |
| <img src="docs/img/examples/gfx-starfield.png" width="320" alt="gfx-starfield"> | `gfx-starfield` | 3-D stars with anti-aliased streaks |
| <img src="docs/img/examples/gfx-sprite.png" width="320" alt="gfx-sprite"> | `gfx-sprite` | sprites with transparency over a background |
| <img src="docs/img/examples/gfx-mandelbrot.png" width="320" alt="gfx-mandelbrot"> | `gfx-mandelbrot` | a zoomable Mandelbrot set |
| <img src="docs/img/examples/gfx-life.png" width="320" alt="gfx-life"> | `gfx-life` | Conway's Game of Life in braille dots |
| <img src="docs/img/examples/gfx-waterfall.png" width="320" alt="gfx-waterfall"> | `gfx-waterfall` | a spectrum and scrolling waterfall drawn with Canvas |
| <img src="docs/img/examples/hello.png" width="320" alt="hello"> | `hello` | an Image printed in the three styles (an original example) |
| <img src="docs/img/examples/show-image.png" width="320" alt="show-image"> | `show-image` | a picture file filling the terminal (an original example) |
| <img src="docs/img/examples/animation.png" width="320" alt="animation"> | `animation` | 30 fps full-screen animation with `gfx::Screen` (an original example) |
| <img src="docs/img/examples/canvas.png" width="320" alt="canvas"> | `canvas` | every canvas primitive in the four pixel modes (an original example) |

------|-------|
| `examples/hello.cpp` | build a picture in memory and print it in all three styles |
| `examples/show-image.cpp` | load a file and fill the terminal with it |
| `examples/animation.cpp` | 30 fps full-screen animation with `gfx::Screen`; keys 1/2/3 switch style, q quits |
| `examples/canvas.cpp` | every canvas primitive, printed in the four pixel modes |
| `examples/dashboard.cpp` | a full interactive interface with every widget: live spectrum and waterfall, meters, controls, lists, a menu and a dialog; `t` changes the theme |

Build them with `make examples`. They become `bin/example-hello`,
`bin/example-show-image`, `bin/example-animation`, `bin/example-canvas` and
`bin/example-dashboard`.

---

## Project layout

```
include/graphicx/graphicx.h   core API (Image, Options, render, Screen, palette)
include/graphicx/image_io.h   loadImage (stb_image)
include/graphicx/terminal.h   size, full-screen Session, keys, mouse, events
include/graphicx/color.h      colors, colormaps, themes
include/graphicx/canvas.h     pixel drawing (shapes, lines, fonts, images)
include/graphicx/png.h        PNG writer (own deflate)
include/graphicx/ui.h         cell surface, painter, braille dots, display, sizes
include/graphicx/widgets.h    App and the basic widgets
include/graphicx/layout.h     layout trees
include/graphicx/actions.h    actions, menus from actions, Toolbar
include/graphicx/dialogs.h    InputDialog (App::message / ask / confirm)
include/graphicx/views.h      TextView, StripView, RasterView, ScrollView, LevelMeter
include/graphicx/richtext.h   color markup, RichLabel
include/graphicx/controls.h   Dropdown, SpinBox, CheckList, TreeView, KeyValue
include/graphicx/form.h       Form
include/graphicx/charts.h     Heatmap, Gauge, Scatter, PolarPlot, Timeline
include/graphicx/maps.h       MapView
include/graphicx/export.h     screenshots, chart images, ImageComposer
include/graphicx/testing.h    TestScreen
src/                          implementations (font_data.h: the bitmap fonts)
tools/                        gfx-convert, gfx-play, gfx-snap, screenshots.sh
examples/                     ui-* (interfaces), gfx-* (pictures), and the originals
docs/                         GUIDE, GRAPHICS, COOKBOOK, ADVANCED, REFERENCE;
                              img/examples: the examples' screenshots
logos/                        the logo set (see "Logo" below)
tests/                        test_graphicx, test_ui, test_core, test_views,
                              test_controls, test_export, test_security, test_maps (make test)
third_party/stb_image.h       image decoder (public domain / MIT, by Sean Barrett)
```

## Logo

![The Graphicx logo set](logos/graphicx-logo-sheet.png)

The name, with the mark on its right: one terminal character cell holding
2 x 4 pixels in eight colors, which is what Graphicx does: pictures inside text
cells. Everything is in [`logos/`](logos); every SVG is outlined (no font
needed), every PNG is rendered from its SVG.

| File | Use it for |
|------|------------|
| `graphicx-logo-on-dark.svg` / `.png` | the logo on dark backgrounds (light text) |
| `graphicx-logo-on-light.svg` / `.png` | the logo on light backgrounds (dark text) |
| `graphicx-logo-mono-white.svg` / `-mono-black` | one-color printing, or over photos and gradients |
| `graphicx-stacked-on-dark.svg` / `-on-light` | square-ish spaces: the mark above the name |
| `graphicx-mark.svg` / `.png` | the mark alone, transparent |
| `graphicx-icon-dark.svg` / `-light` (1024 px PNG) | avatars and app icons: the mark on a rounded tile |
| `favicon.svg`, `favicon-32.png`, `favicon-64.png` | web pages |
| `graphicx-banner-dark.png` / `-light` (1280 x 640) | GitHub's social preview, posts and slides |
| `graphicx-logo.ans` | the logo drawn by Graphicx itself in truecolor half blocks: `cat logos/graphicx-logo.ans` |
| `graphicx-logo.txt` | the same in plain ASCII (any terminal, e-mail, source comments) |
| `graphicx-logo-sheet.png` | every option and the palette on one page |

**Rules:** keep the mark's order, proportions and colors; keep clear space of
one mark column around the logo; use the mono versions only where color is not
possible. **Colors:** `#FFB000` `#FF7A1A` `#FF4D6D` `#E040A0` `#8B5CF6`
`#3B82F6` `#06B6D4` `#10E0B0`; text `#F4F1EA` on dark, `#121216` on light;
background `#0E0E12` / `#F7F5F0`. The name is set in
[Inter Display](https://rsms.me/inter/) SemiBold (SIL Open Font License 1.1),
converted to outlines; the font itself is not part of this repository.

```
                                              :--.        :-.                          -==-.===.
                                              =@@:       :%@*                          +**+:+++:
       ..:...... ... ...  .:::.   .... .::.   =@@:..:..   .:.    .::..  ....   ....    :--:.---.
     .*%@%%%*@@- %@*#@@.-#%%#%%#- -@@*%%%@%*: =@@+%%@@%=  %@* .=#@%%%%+..*@%: .*@#:    =++=:===:
    .#@#:  .*@@- %@%-...**-. .*@%.-@@#:  :#@%.=@@+. .+@@- %@*.#@%:. .*%#. =%%=#@+.     :--:.:-:.
    -@@=    :@@- %@+   .-+*###%@@.-@@:    -@@-=@@:   -@@- %@*:@@=          :%@@=       -===:===:
    .%@*.  .=@@- %@+   =@@=:. +@@.-@@+   .+@%:=@@:   -@@- %@*.%@*.   -++. :#@*%%=.     :--:.---.
     -%@%**##@@- %@+   -%@*==*%@@.-@@%#++#@%= =@@:   -@@- %@* :#@#++*@%=.=%%= :%@*.    -==-:+++:
     ..-===:-@@- ==-    .-=+=::==.-@@-:=+=-.  :==.   .==: ==-  .:=++=-. :==:   .==-    -==-.+++.
     =%%+=-+%@*.                  -@@-
      .=+**+=:.                   :++:
```

(`logos/graphicx-logo.txt`, made with `gfx-convert -s ascii -w 100`.)

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md): the layers, the rules (strict C++11,
no dependencies, every file and public member commented, keyboard and mouse
for everything, backward compatible), how to add a widget, and how to test it
offscreen with `TestScreen`.

## Security

Graphicx is built for programs that show text and pictures they do not
control (files, networks, radio):

- No control character, escape sequence, bidi override or invalid UTF-8 from
  any widget's text reaches the terminal: it is filtered when a character is
  stored and again when bytes are sent.
- Terminal input (keys, pastes, mouse reports) is parsed without recursion
  and with bounds.
- Pictures from outside should be loaded with `gfx::untrustedImageLimits()`
  (JPEG and PNG only, at most 4096 x 4096): declared sizes are checked before
  any decoding.
- What remains the program's job: escape outside text before putting it into
  rich-text markup (`escapeRich`, or `TextView::setMarkup(false)`), sanitize
  it before writing it to files (`gfx::ui::sanitize`), and keep all widget
  calls on one thread.

See [docs/ADVANCED.md](docs/ADVANCED.md) ("Untrusted text and pictures") and
`tests/test_security.cpp`. Report security problems privately to the
maintainer through GitHub.

## Third-party code

`third_party/stb_image.h` (v2.34) is by Sean Barrett,
https://github.com/nothings/stb. It's dual-licensed as public domain or MIT;
see the end of the file.

## License

Graphicx is released under the [MIT License](LICENSE): use it in any
project, open or closed source, as long as the copyright and license notice
stay with it. The bundled stb_image is public domain or MIT (your choice).
