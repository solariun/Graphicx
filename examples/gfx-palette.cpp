// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   examples/gfx-palette.cpp
//
//  What this file does
//  -------------------
//  Everything about the xterm 256-color palette, printed:
//    1. the 240 entries Graphicx uses (16-231: a 6x6x6 color cube,
//       232-255: a grey ramp) with their numbers
//    2. a smooth gradient in truecolor next to the same gradient in 256
//       colors, to see what the palette loses
//    3. nearestPaletteIndex(): a few colors, their nearest entry and the
//       color that entry really shows
//    4. brightness(), adjustBrightness() and adjustContrast() on swatches
//
//      make examples && ./bin/example-gfx-palette
//
//  What to learn here
//  ------------------
//  Options::colorMode chooses between ColorMode::Palette256 (the default,
//  works practically everywhere, including old terminals, screen / tmux
//  without truecolor) and ColorMode::TrueColor (exact colors).  In 256
//  colors every Rgb becomes the nearest palette entry; entries 0-15 are
//  never used because terminal themes redefine them.
// ============================================================================
#include <cstdio>
#include <iostream>
#include <string>

#include "graphicx/canvas.h"

namespace {

// One swatch of `width` spaces in palette color `index` (the escape code
// "ESC[48;5;Nm" sets the background to entry N; "ESC[0m" resets).
std::string swatch(int index, int width) {
    char sgr[32];
    std::snprintf(sgr, sizeof(sgr), "\x1b[48;5;%dm", index);
    return std::string(sgr) + std::string(static_cast<size_t>(width), ' ') + "\x1b[0m";
}

// Same, given an exact 24-bit color.
std::string swatchRgb(gfx::Rgb c, int width) {
    char sgr[40];
    std::snprintf(sgr, sizeof(sgr), "\x1b[48;2;%d;%d;%dm", c.r, c.g, c.b);
    return std::string(sgr) + std::string(static_cast<size_t>(width), ' ') + "\x1b[0m";
}

}  // namespace

int main() {
    // ---- 1. The palette.  The cube is 6 slabs (red = 0..5) of 6 x 6
    //         (green down, blue across); entry = 16 + 36 r + 6 g + b.
    //         Printed as two bands of three slabs to fit 80 columns.
    std::cout << "1. xterm-256 palette: color cube 16-231 (6 slabs of 6x6) and grey ramp 232-255\n";
    for (int band = 0; band < 2; ++band) {
        for (int g = 0; g < 6; ++g) {
            std::string line;
            for (int r = band * 3; r < band * 3 + 3; ++r) {
                for (int b = 0; b < 6; ++b) {
                    int index = 16 + 36 * r + 6 * g + b;
                    gfx::Rgb c = gfx::paletteColor(index);  // the RGB the terminal shows for it
                    char cell[48];
                    // Number in black or white, whichever reads better on it.
                    std::snprintf(cell, sizeof(cell), "\x1b[48;5;%d;38;5;%dm%4d", index,
                                  gfx::brightness(c) > 110 ? 16 : 231, index);
                    line += cell;
                }
                line += "\x1b[0m ";
            }
            std::cout << line << "\n";
        }
    }
    std::string greys;
    for (int i = 232; i <= 255; ++i) greys += swatch(i, 3);
    std::cout << greys << "\n\n";

    // ---- 2. The same smooth picture in both color modes.
    gfx::Image gradient(76, 4);
    gfx::Canvas(gradient).gradient(gfx::rect(0, 0, 76, 4), gfx::hex(0x101040), gfx::hex(0x40a0ff));
    gfx::Options options;
    options.colorMode = gfx::ColorMode::TrueColor;
    std::cout << "2. a gradient in truecolor (top) and in 256 colors (bottom): steps appear\n"
              << gfx::render(gradient, options);
    options.colorMode = gfx::ColorMode::Palette256;
    std::cout << gfx::render(gradient, options) << "\n";

    // ---- 3. Nearest palette entries.
    std::cout << "3. nearestPaletteIndex(): wanted color -> entry -> what it really shows\n";
    const unsigned wanted[6] = {0xffb000, 0x3080ff, 0xff4060, 0x40e080, 0x7f7f7f, 0x2a2e3c};
    for (int i = 0; i < 6; ++i) {
        gfx::Rgb c = gfx::hex(wanted[i]);
        int index = gfx::nearestPaletteIndex(c);
        gfx::Rgb shown = gfx::paletteColor(index);
        char text[96];
        std::snprintf(text, sizeof(text), " #%06x -> %3d -> #%02x%02x%02x ", wanted[i], index, shown.r, shown.g,
                      shown.b);
        std::cout << swatchRgb(c, 6) << text << swatch(index, 6) << "\n";
    }
    std::cout << "\n";

    // ---- 4. Brightness and contrast helpers (also available for whole
    //         pictures as Options::brightness / Options::contrast).
    gfx::Rgb base = gfx::hex(0x4a7ab0);
    std::cout << "4. brightness(#4a7ab0) = " << gfx::brightness(base) << " of 255\n";
    std::string row1 = "   adjustBrightness -40%..+40%: ", row2 = "   adjustContrast   -60%..+60%: ";
    for (int i = -4; i <= 4; ++i) {
        row1 += swatchRgb(gfx::adjustBrightness(base, i * 0.10), 4);
        row2 += swatchRgb(gfx::adjustContrast(base, i * 0.15), 4);
    }
    std::cout << row1 << "\n" << row2 << "\n";
    return 0;
}
