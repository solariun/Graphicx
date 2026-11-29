// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   examples/gfx-pixel-modes.cpp
//
//  What this file does
//  -------------------
//  Draws ONE picture and shows it four times, in a 2 x 2 grid of panels of
//  exactly the same size in characters, once per gfx::ui::PixelMode:
//      half blocks  ▀   1 x 2 pixels per cell, two exact colors per cell
//      quadrants    ▚   2 x 2 pixels per cell, two colors per cell
//      braille      ⣿   2 x 4 dots per cell,   two colors per cell
//      ascii        @   1 x 2 pixels per cell, one colored character
//  so you can see the trade-off: more pixels per cell = finer shapes, but
//  each cell still has only two colors.
//
//      make examples && ./bin/example-gfx-pixel-modes
//      ./bin/example-gfx-pixel-modes 256       (force 256 colors)
//
//  What to learn here
//  ------------------
//  gfx::ui::Painter::image(rect, picture, mode) scales a picture into a
//  rectangle of cells of a gfx::ui::Surface; pixelsPerCell() tells how many
//  pixels each mode packs into a cell.  Also: how to print a Surface as
//  plain lines (so it works in a pipe) instead of with gfx::ui::Display,
//  which positions the cursor and is meant for full-screen programs.
// ============================================================================
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>

#include "graphicx/canvas.h"
#include "graphicx/ui.h"

namespace {

// Prints a Surface line by line with color escape codes: no cursor moves,
// so the output can be piped, saved and cat-ed.  (For a live screen use
// gfx::ui::Display::render, which also sends only what changed.)
void printSurface(const gfx::ui::Surface& s, bool trueColor) {
    // gfx::ui::renderLines: line by line with colour codes and no cursor moves,
    // so the output can be piped, saved and cat-ed.
    std::cout << gfx::ui::renderLines(s, trueColor ? gfx::ColorMode::TrueColor : gfx::ColorMode::Palette256);
}

// The test picture: thin rings, diagonal lines, a disc and small text -
// details that show the differences between the modes.
gfx::Image makePicture(int w, int h) {
    gfx::Image img(w, h);
    gfx::Canvas c(img);
    c.gradient(gfx::rect(0, 0, w, h), gfx::hex(0x102040), gfx::hex(0x000000), true);
    for (int r = 6; r < 60; r += 6) c.circle(w / 2, h / 2, r, gfx::colormap(gfx::Colormap::Turbo, r / 60.0));
    for (int i = 0; i < 8; ++i) c.lineAA(0, i * 4.0, w - 1, h - 1 - i * 4.0, gfx::hex(0xffffff));
    c.fillCircle(w / 4, h / 4, 14, gfx::hex(0xffb000));
    c.text(4, h - 12, "GRAPHICX", gfx::hex(0xffffff), gfx::Font::Font5x7);
    return img;
}

}  // namespace

int main(int argc, char** argv) {
    bool trueColor = !(argc > 1 && std::strcmp(argv[1], "256") == 0);

    const int panelW = 38, panelH = 16;  // every panel: 38 x 16 character cells
    gfx::Image picture = makePicture(152, 128);

    const gfx::ui::PixelMode modes[4] = {gfx::ui::PixelMode::HalfBlocks, gfx::ui::PixelMode::Quadrants,
                                         gfx::ui::PixelMode::Braille, gfx::ui::PixelMode::Ascii};
    const char* names[4] = {"half blocks", "quadrants", "braille", "ascii"};

    // A Surface is a grid of cells; 2 x 2 panels with a title line each.
    gfx::ui::Surface surface(2 * panelW + 2, 2 * (panelH + 1));
    gfx::ui::Painter painter(surface);
    painter.fill(gfx::hex(0x000000));

    for (int m = 0; m < 4; ++m) {
        int x = (m % 2) * (panelW + 2), y = (m / 2) * (panelH + 1);
        int across, down;
        gfx::ui::pixelsPerCell(modes[m], across, down);  // e.g. braille: 2 x 4
        char title[80];
        std::snprintf(title, sizeof(title), "%s: %dx%d px/cell = %dx%d px", names[m], across, down,
                      panelW * across, panelH * down);
        painter.text(x, y, title, gfx::hex(0xffb000));
        // The picture, scaled (box filter = averaged) into the panel.
        painter.image(gfx::rect(x, y + 1, panelW, panelH), picture, modes[m], gfx::Filter::Box);
    }
    printSurface(surface, trueColor);
    return 0;
}
