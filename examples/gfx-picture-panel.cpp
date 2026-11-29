// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   examples/gfx-picture-panel.cpp
//
//  What this file does
//  -------------------
//  Pictures INSIDE a text interface: a framed panel with a title, a picture
//  drawn with Canvas and placed with Painter::image (quadrant pixels), a
//  caption, a braille line plot drawn with DotCanvas over a framed area,
//  progress bars and labels - all on one gfx::ui::Surface, printed once.
//  Optionally loads your own picture for the photo slot.
//
//      make examples && ./bin/example-gfx-picture-panel
//      ./bin/example-gfx-picture-panel photo.jpg
//
//  What to learn here
//  ------------------
//  How the picture API meets the interface API: a gfx::Image (from Canvas
//  or a file) goes into any rectangle of cells with Painter::image(rect,
//  image, PixelMode); a DotCanvas draws crisp lines with 2x4 dots per cell
//  and paints them over the panel's background; Painter::box / panel /
//  text / bar build the frame around them.  Sub-painters (Painter::sub)
//  give each area its own local coordinates.
// ============================================================================
#include <cmath>
#include <cstdio>
#include <iostream>
#include <string>

#include "graphicx/canvas.h"
#include "graphicx/image_io.h"
#include "graphicx/ui.h"

namespace {

// Prints a Surface as plain colored lines (works in a pipe).  Full-screen
// programs use gfx::ui::Display instead (see gfx-life.cpp).
void printSurface(const gfx::ui::Surface& s) {
    // gfx::ui::renderLines: line by line with colour codes and no cursor moves,
    // so the output can be piped, saved and cat-ed.
    std::cout << gfx::ui::renderLines(s, gfx::ColorMode::Palette256);
}

// A small landscape to stand in for a photo.
gfx::Image makeLandscape() {
    gfx::Image img(96, 44);
    gfx::Canvas c(img);
    c.gradient(gfx::rect(0, 0, 96, 28), gfx::hex(0x2060c0), gfx::hex(0xa0d0ff), true);
    c.fillCircle(72, 10, 6, gfx::hex(0xfff0a0));
    c.fillTriangle(gfx::point(0, 31), gfx::point(30, 7), gfx::point(62, 31), gfx::hex(0x506070));
    c.fillTriangle(gfx::point(22, 13), gfx::point(30, 7), gfx::point(38, 13), gfx::hex(0xffffff));  // snow cap
    c.fillTriangle(gfx::point(40, 31), gfx::point(66, 14), gfx::point(96, 31), gfx::hex(0x405060));
    c.fillRect(gfx::rect(0, 28, 96, 16), gfx::hex(0x2a7030));
    c.fillEllipse(30, 37, 22, 4, gfx::hex(0x3080d0));  // a lake
    return img;
}

}  // namespace

int main(int argc, char** argv) {
    namespace ui = gfx::ui;
    const gfx::Theme theme = gfx::theme("cyan");  // a ready-made color set

    // ---- the picture: a file if given, otherwise drawn here
    gfx::Image photo;
    if (argc > 1) {
        try {
            photo = gfx::loadImage(argv[1]);
        } catch (const gfx::ImageError& e) {
            std::cerr << "error: " << e.what() << "\n";
            return 1;
        }
    } else {
        photo = makeLandscape();
    }

    ui::Surface surface(78, 22);
    ui::Painter root(surface);
    root.fill(theme.background);
    root.panel(root.bounds(), theme.border, theme.panel, ui::Border::Rounded, " Station report ");

    // ---- left: the picture in a 30 x 14 cell slot.  Painter::image
    //      stretches to the rectangle it gets, so first compute the largest
    //      rectangle with the picture's proportions: gfx::fit() works in
    //      cells of 1 x 2 pixels, and quadrants (2 x 2 pixels per cell)
    //      have the same shape, so its answer fits them too.
    ui::Painter left = root.sub(gfx::rect(2, 1, 32, 18));
    left.box(left.bounds(), theme.dim, ui::Border::Single, " camera ");
    int cols, rows;
    gfx::fit(photo.width(), photo.height(), 30, 14, cols, rows);
    gfx::Rect slot = ui::centered(gfx::rect(1, 1, 30, 14), cols, rows);
    left.image(slot, photo, ui::PixelMode::Quadrants);  // here 2 x 2 pixels per cell
    left.text(gfx::rect(1, 16, 30, 1), "north ridge, 06:40", theme.dim, gfx::Align::Center);

    // ---- right top: a braille plot.  DotCanvas(columns, rows) has
    //      2 x 4 dots per cell; paint() draws only where there are dots,
    //      over the background that is already there.
    ui::Painter right = root.sub(gfx::rect(36, 1, 40, 12));
    right.box(right.bounds(), theme.dim, ui::Border::Single, " temperature 24 h ");
    ui::DotCanvas plot(38, 10);  // 76 x 40 dots
    for (int x = 0; x < plot.dotWidth(); x += 4) plot.set(x, plot.dotHeight() / 2, theme.dim);  // dotted mid line
    int lastY = -1;
    for (int x = 0; x < plot.dotWidth(); ++x) {
        double v = 0.5 + 0.35 * std::sin(x * 0.085 - 1.2) + 0.06 * std::sin(x * 0.6);
        int y = static_cast<int>((1 - v) * (plot.dotHeight() - 1));
        if (lastY >= 0) plot.line(x - 1, lastY, x, y, theme.accent);  // joined, no gaps
        lastY = y;
    }
    plot.paint(right, 1, 1);

    // ---- right bottom: labelled bars with 1/8-cell resolution
    ui::Painter stats = root.sub(gfx::rect(36, 13, 40, 6));
    stats.box(stats.bounds(), theme.dim, ui::Border::Single, " status ");
    const char* labels[3] = {"battery", "signal", "storage"};
    const double values[3] = {0.82, 0.57, 0.31};
    for (int i = 0; i < 3; ++i) {
        stats.text(2, 1 + i, labels[i], theme.text);
        gfx::Rgb color = values[i] > 0.5 ? theme.good : theme.warn;
        stats.bar(gfx::rect(11, 1 + i, 20, 1), values[i], color, gfx::scale(color, 0.25));
        char pct[8];
        std::snprintf(pct, sizeof(pct), "%3.0f%%", values[i] * 100);
        stats.text(33, 1 + i, pct, theme.accent, ui::Bold);
    }

    root.text(gfx::rect(2, 20, 74, 1), "Painter::image + DotCanvas + Painter::bar on one Surface", theme.dim,
              gfx::Align::Right);
    printSurface(surface);
    return 0;
}
