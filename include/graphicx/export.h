// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   include/graphicx/export.h
//
//  What this file does
//  -------------------
//  Turns what a program shows into pictures (gfx::Image, PNG files):
//
//    screenshot()        "what you see": the character cells the App drew
//                        last frame, each cell rasterised into a block of
//                        pixels (8 x 16 by default): text in the built-in
//                        bitmap font, exact foreground / background colours,
//                        half blocks, quadrants, braille dots, box-drawing
//                        lines (single, heavy, double, rounded, dashed),
//                        shades and common symbols (▮ ▯ ● ○ ▲ ▼ ...).
//    screenshotWidget()  the same for one widget's rectangle.
//    renderImage()       a Plot or a Waterfall drawn again at pixel
//                        resolution (not cell resolution) into any rectangle
//                        of an Image: crisp charts for reports.
//    ImageComposer       report pictures stacked top to bottom with no
//                        drawing code: caption bars, charts, waterfalls,
//                        images, text, gaps; then result() or save() as PNG.
//
//  Example: the spectrum, the recent waterfall and a caption as one PNG
//  -------
//      gfx::ui::ImageComposer c(1024, app.theme());
//      c.caption("14.074 MHz USB  -42.1 dBFS", 14, "2026-11-29 12:00 UTC");
//      c.plot(spectrum, 200);
//      c.waterfall(waterfall, 300);
//      std::string error;
//      if (!c.save("snapshot.png", error)) app.notify(error);
//
//  "What you see" in one line:
//      gfx::ui::saveScreenshot(app, "screen.png", error);
//
//  How it fits in
//  --------------
//  Uses canvas.h (Canvas, the bitmap fonts) to draw, png.h to save, and the
//  public parts of widgets.h: App::surface() (the cells of the last frame),
//  the Plot's series / markers / bands / ranges and the Waterfall's rows()
//  (raw values, kept when Waterfall::keepRows > 0) or history().  Nothing
//  here changes the widgets.
//
//  Contributing
//  ------------
//  Strict C++11, no libraries.  New glyphs for the screenshot go in
//  src/export.cpp's drawGlyph() (a code point -> pixels); keep every glyph
//  scalable with the cell size.  tests/test_export.cpp checks pixels
//  exactly, so keep the documented geometry (cell blocks, braille dot
//  boxes, line thickness) when changing the drawing.
// ============================================================================
#ifndef GRAPHICX_EXPORT_H
#define GRAPHICX_EXPORT_H

#include <functional>
#include <string>
#include <vector>

#include "canvas.h"
#include "color.h"
#include "graphicx.h"
#include "ui.h"
#include "widgets.h"

namespace gfx {
namespace ui {

// -------------------------------------------------------------- screenshot --

// How cells become pixels.
struct ScreenshotOptions {
    ScreenshotOptions();
    // Pixels per character cell (default 8 x 16, the shape of a terminal
    // cell).  Both at least 2.  Text uses the 5x7 font scaled by
    // cellWidth / 6 across and cellHeight / 8 down (8 x 16: 5 x 14 pixel
    // letters), centred in the cell.
    int cellWidth, cellHeight;
    // Attributes: Bold draws letters twice, one pixel apart (default true);
    // Dim, Reverse, Underline and Strike are always applied, Italic and
    // Blink are ignored.
    bool boldThicker;
};

// Every glyph's geometry (for a cell box of w x h pixels at (x, y)):
//   half blocks / eighths / quadrants  exact fractions of the box
//   braille   2 x 4 dot boxes of w/2 x h/4 pixels; each dot a square of
//             max(1, box - box/3) pixels centred in its box (8 x 16: 3 x 3
//             dots in 4 x 4 boxes)
//   box lines light max(1, w/8) pixels thick, heavy max(2, w/4), double
//             two light lines max(1, w/6) pixels each side of the centre;
//             the centre is (x + w/2, y + h/2)
//   shades    ░ ▒ ▓ fill the box with the foreground at 25 / 50 / 75 %
// Code points without a drawing (CJK, emoji ...) show a small hollow box.

// Draws one cell into `out` at the pixel box `box` (clipped to the image):
// background, then the glyph in the foreground colour, then underline /
// strike.  Useful to rasterise cells of your own.
void drawCell(Image& out, const Rect& box, const Cell& cell, const ScreenshotOptions& options = ScreenshotOptions());

// The cells of `surface` inside `cells` (in cells; clipped to the surface)
// as a picture of cells.width * cellWidth x cells.height * cellHeight
// pixels.  Empty image when nothing is left after clipping.
Image screenshot(const Surface& surface, const Rect& cells, const ScreenshotOptions& options = ScreenshotOptions());
// The whole surface.
Image screenshot(const Surface& surface, const ScreenshotOptions& options = ScreenshotOptions());

// What the App drew in its last frame (App::surface()): the whole screen,
// or the rectangle `cells` of it.  Call it after a frame was drawn (in a
// key binding, a timer, or after TestScreen::frame()); before the first
// frame the image is empty.
Image screenshot(App& app, const ScreenshotOptions& options = ScreenshotOptions());
Image screenshot(App& app, const Rect& cells, const ScreenshotOptions& options = ScreenshotOptions());
// One widget as drawn last frame (its bounds; empty if it was not shown).
Image screenshotWidget(App& app, const Widget& widget, const ScreenshotOptions& options = ScreenshotOptions());

// screenshot(app) written as a PNG file.  false + error on failure (or
// when nothing was drawn yet).
bool saveScreenshot(App& app, const std::string& path, std::string& error,
                    const ScreenshotOptions& options = ScreenshotOptions());

// ---------------------------------------------------- high-resolution charts --

// What renderImage() draws besides the data.
struct ChartImageOptions {
    ChartImageOptions();
    // The same choices as the widget (Plot::showGrid, Plot::showAxes).
    static ChartImageOptions from(const Plot& plot);

    bool background;   // fill the area with Theme::background first (default true)
    bool grid;         // dotted grid lines at the plot's xTicks / yTicks (default true)
    bool axes;         // number labels left (y) and below (x) (default true)
    bool markers;      // the markers' lines and labels (default true)
    bool bands;        // the shaded bands (default true)
    int lineWidth;     // series line width in pixels (default 1: crisp)
    double fillAlpha;  // a filled series' area: colour mixed this much over
                       // the background (default 0.35, as in the terminal)
    Font font;         // labels (default Font5x7)
    int fontScale;     // default 1
};

// The y range a plot shows: yMin..yMax when set, else the data's range
// with the plot's symmetric / minSpan rules (the terminal's smoothing,
// rangeFall, is not applied: an export shows the data as it is).
void plotRange(const Plot& plot, double& lo, double& hi);

// Draws `plot` at pixel resolution into `area` of `out` (clipped to the
// image): background, bands, grid, the series (each value maps to a pixel
// column, peak-preserving when there are more values than columns, linear
// between values when fewer; filled series shaded down to the bottom),
// markers (vertical lines with a label box on top) and axis labels.
// Colours come from the series / markers / bands, or the theme (accent for
// series without useColor, dim for labels and grid).
//
// Geometry, for tests and overlays: without axes the data area is `area`;
// a value v is drawn at row  top + (h - 1) - round((v - lo) / (hi - lo) * (h - 1))
// and pixel column c shows the values with index  floor(c * n / w) ..
// floor((c + 1) * n / w) - 1  (n values, w columns).
void renderImage(const Plot& plot, Image& out, const Rect& area, const Theme& theme);
void renderImage(const Plot& plot, Image& out, const Rect& area, const Theme& theme, const ChartImageOptions& options);

// Draws a waterfall into `area`, newest row at the top: the raw rows
// (Waterfall::rows(), when keepRows > 0) through the waterfall's colormap
// (theme.colormap when useThemeMap, else Waterfall::map) between low and
// high, rows and bins stretched to the area (peak-preserving when there
// are more bins than columns).  Without raw rows the widget's own picture
// (history()) is scaled instead; with neither the area is filled with the
// theme background.  Markers (x as 0..1) are drawn as vertical lines.
void renderImage(const Waterfall& waterfall, Image& out, const Rect& area, const Theme& theme);

// The natural height of a waterfall export: rows().size(), else
// history().height() (0 when empty).
int waterfallRows(const Waterfall& waterfall);

// ----------------------------------------------------------- ImageComposer --

// Builds a picture from sections stacked top to bottom, all `width` pixels
// wide, on the theme's background:
//
//     ImageComposer c(800, app.theme());
//     c.caption("Band activity").gap(4).plot(spectrum, 200).waterfall(wf);
//     c.save("report.png", error);
//
// Each section is drawn when added (the widgets may change afterwards).
// Every adder returns *this.  Heights are in pixels.
class ImageComposer {
public:
    // width: picture width in pixels (at least 1); theme: the colours.
    explicit ImageComposer(int width, const Theme& theme = gfx::theme("amber"));

    // A bar `heightPx` tall in the theme's panel colour with `text` in the
    // accent colour at the left (5x7 font, scaled up when the bar is tall:
    // scale = max(1, (heightPx - 4) / 8)), and `right` (optional) at the
    // right in the text colour.
    ImageComposer& caption(const std::string& text, int heightPx = 14, const std::string& right = std::string());
    // Lines of text ('\n' separates them) in the theme's text colour (or
    // `color`), 5x7 font at `scale`, 2 pixels of margin; heightPx 0 = just
    // tall enough for the lines.
    ImageComposer& text(const std::string& text, int scale = 1, Align align = Align::Left, int heightPx = 0);
    ImageComposer& text(const std::string& text, Rgb color, int scale = 1, Align align = Align::Left, int heightPx = 0);
    // A plot drawn by renderImage(); the options default to the plot's own
    // showGrid / showAxes.
    ImageComposer& plot(const Plot& plot, int heightPx);
    ImageComposer& plot(const Plot& plot, int heightPx, const ChartImageOptions& options);
    // A waterfall drawn by renderImage(); heightPx 0 = one pixel row per
    // kept row (waterfallRows()); nothing is added when that is 0.
    ImageComposer& waterfall(const Waterfall& waterfall, int heightPx = 0);
    // A picture scaled to the width (smooth).  heightPx 0 = the height
    // that keeps its proportions; otherwise the section is heightPx tall
    // and the picture is fitted inside, centred (keepAspect) or stretched.
    ImageComposer& image(const Image& picture, int heightPx = 0, bool keepAspect = true);
    // Empty space in the background colour.
    ImageComposer& gap(int heightPx);
    // A section `heightPx` tall drawn by your own code: `draw` gets a
    // Canvas on the result-to-be and the section's rectangle (clip set).
    ImageComposer& custom(int heightPx, std::function<void(Canvas& canvas, const Rect& area)> draw);
    // Background of everything not covered (default Theme::background).
    ImageComposer& setBackground(Rgb color);

    int width() const { return width_; }
    // Height so far (sum of the sections).
    int height() const { return image_.height(); }
    // Number of sections added (gaps included).
    int sections() const { return static_cast<int>(tops_.size()); }
    // Where section i starts (pixel row) and how tall it is.
    Rect section(int index) const;
    const Theme& theme() const { return theme_; }

    // The picture (empty while nothing was added).
    const Image& result() const { return image_; }
    // The picture as PNG bytes (png.h's encodePng).
    std::string png() const;
    // Writes the picture as a PNG file.  false + error on failure or when
    // nothing was added.
    bool save(const std::string& path, std::string& error) const;
    // Start again (same width and theme).
    void clear();

private:
    Rect grow(int heightPx);  // adds a section, returns its rectangle
    int width_;
    Theme theme_;
    Rgb background_;
    Image image_;
    std::vector<int> tops_, heights_;
};

}  // namespace ui
}  // namespace gfx

#endif
