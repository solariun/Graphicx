// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   examples/gfx-image-file.cpp
//
//  What this file does
//  -------------------
//  Loads a picture file (JPEG, PNG, BMP, GIF, TGA, ...) and prints it, by
//  default as large as the terminal allows, with command-line options for
//  every gfx::Options field.  Can also save a resized copy as PNG.
//
//      make examples
//      ./bin/example-gfx-image-file photo.jpg
//      ./bin/example-gfx-image-file photo.jpg --width 60 --truecolor
//      ./bin/example-gfx-image-file logo.png --nearest --style ascii-color
//      ./bin/example-gfx-image-file photo.jpg --contrast 20% --brightness -10%
//      ./bin/example-gfx-image-file photo.jpg --save small.png --width 200
//
//  Options:
//      --width N         N characters wide (height follows the picture)
//      --height N        N lines high (width follows the picture)
//      --style S         blocks (default) | ascii-color | ascii
//      --truecolor       24-bit colors instead of the 256-color palette
//      --nearest         crisp pixels (pixel art) instead of averaging
//      --contrast P      e.g. 15% or -10%
//      --brightness P    e.g. 10% or -5%
//      --invert          ASCII styles on a light terminal background
//      --background RGB  hex color under transparent pixels (default 000000)
//      --save FILE.png   also write the picture, resized to --width pixels
//
//  What to learn here
//  ------------------
//  gfx::loadImage() (image_io.h) throws gfx::ImageError with a readable
//  message; gfx::fit() picks the largest size that keeps the proportions;
//  gfx::Options controls style, colors, filter, contrast and brightness;
//  gfx::savePng() (png.h) writes any Image.  There is no dithering option:
//  the 256-color mode maps each cell to the nearest palette color.
// ============================================================================
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>

#include "graphicx/canvas.h"    // only for --save (scaling with drawImage)
#include "graphicx/graphicx.h"
#include "graphicx/image_io.h"  // gfx::loadImage
#include "graphicx/png.h"       // gfx::savePng
#include "graphicx/terminal.h"  // gfx::terminal::size

namespace {

int usage(const char* program) {
    std::cerr << "usage: " << program
              << " IMAGE [--width N] [--height N] [--style blocks|ascii-color|ascii] [--truecolor]\n"
                 "       [--nearest] [--contrast P] [--brightness P] [--invert] [--background RRGGBB]\n"
                 "       [--save FILE.png]\n";
    return 2;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) return usage(argv[0]);

    // ---- 1. Read the command line into a gfx::Options.
    gfx::Options options;  // defaults: Blocks, Palette256, Box filter, natural size
    std::string savePath;
    unsigned background = 0x000000;
    for (int i = 2; i < argc; ++i) {
        std::string arg = argv[i];
        bool hasValue = i + 1 < argc;
        if (arg == "--width" && hasValue) options.columns = std::atoi(argv[++i]);
        else if (arg == "--height" && hasValue) options.rows = std::atoi(argv[++i]);
        else if (arg == "--style" && hasValue) {
            if (!gfx::parseStyle(argv[++i], options.style)) return usage(argv[0]);  // "blocks", "ascii"...
        } else if (arg == "--truecolor") options.colorMode = gfx::ColorMode::TrueColor;
        else if (arg == "--nearest") options.filter = gfx::Filter::Nearest;
        else if (arg == "--invert") options.invert = true;
        else if (arg == "--contrast" && hasValue) {
            if (!gfx::parsePercent(argv[++i], options.contrast)) return usage(argv[0]);  // "20%" -> 0.20
        } else if (arg == "--brightness" && hasValue) {
            if (!gfx::parsePercent(argv[++i], options.brightness)) return usage(argv[0]);
        } else if (arg == "--background" && hasValue) background = static_cast<unsigned>(std::strtoul(argv[++i], 0, 16));
        else if (arg == "--save" && hasValue) savePath = argv[++i];
        else return usage(argv[0]);
    }

    // ---- 2. Load.  Transparent pixels (PNG, GIF) are blended onto the
    //         background color.  Errors come as gfx::ImageError.
    gfx::Image picture;
    try {
        picture = gfx::loadImage(argv[1], gfx::hex(background));
    } catch (const gfx::ImageError& e) {
        std::cerr << "error: " << e.what() << "\n";
        return 1;
    }
    std::cerr << argv[1] << ": " << picture.width() << " x " << picture.height() << " pixels\n";

    // ---- 3. Size.  With no --width / --height, fill the terminal (one line
    //         left for the prompt).  gfx::fit() keeps the proportions,
    //         knowing a cell is 1 pixel wide and 2 pixels tall.
    if (options.columns == 0 && options.rows == 0) {
        gfx::terminal::Size term = gfx::terminal::size();  // 80 x 24 when not a terminal
        gfx::fit(picture.width(), picture.height(), term.columns, term.rows - 1, options.columns, options.rows);
    }

    // ---- 4. Print.  render() returns plain lines: safe to pipe or save.
    std::cout << gfx::render(picture, options);

    // ---- 5. Optional: save a resized copy.  gridSize() tells the size in
    //         cells render() used; the PNG gets 1 x 2 pixels per cell, the
    //         same resolution you saw in the terminal.
    if (!savePath.empty()) {
        int columns, rows;
        gfx::gridSize(picture.width(), picture.height(), options, columns, rows);
        gfx::Image small(columns, rows * 2);
        gfx::Canvas(small).drawImage(picture, gfx::rect(0, 0, small.width(), small.height()),
                                     options.filter == gfx::Filter::Box);  // smooth unless --nearest
        std::string error;
        if (!gfx::savePng(savePath, small, error)) {
            std::cerr << "error: " << error << "\n";
            return 1;
        }
        std::cerr << "saved " << savePath << " (" << small.width() << " x " << small.height() << ")\n";
    }
    return 0;
}
