// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   examples/gfx-colormaps.cpp
//
//  What this file does
//  -------------------
//  Shows every built-in colormap (Classic, Turbo, Inferno, Viridis, Ice,
//  Grey, Amber, Green, Hot) as a bar with its name.  Given a map name, it
//  instead paints a "heat map" of a 2-D function with that map, the way you
//  would show a spectrum, a temperature field or a waterfall.
//
//      make examples && ./bin/example-gfx-colormaps
//      ./bin/example-gfx-colormaps inferno          (heat map with one map)
//
//  What to learn here
//  ------------------
//  A colormap turns a number t in 0..1 into a color: gfx::colormap(map, t).
//  allColormaps() / colormapName() / parseColormap() list, name and find
//  them.  In inner loops, colormapTable() gives 256 precomputed colors so a
//  pixel costs one array lookup.
// ============================================================================
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <vector>

#include "graphicx/canvas.h"

namespace {

// Colormaps have smooth steps that the 256-color palette (the default) can
// only approximate.  Terminals with 24-bit color usually announce it in the
// COLORTERM environment variable; use it when they do.
gfx::Options outputOptions() {
    gfx::Options options;
    const char* colorterm = std::getenv("COLORTERM");
    if (colorterm && (std::strcmp(colorterm, "truecolor") == 0 || std::strcmp(colorterm, "24bit") == 0))
        options.colorMode = gfx::ColorMode::TrueColor;
    return options;
}

// Every map as a labelled bar.
void showAllMaps() {
    std::vector<gfx::Colormap> maps = gfx::allColormaps();  // in declaration order
    const int labelW = 34, barW = 96, rowH = 9;
    gfx::Image img(labelW + barW + 2, static_cast<int>(maps.size()) * rowH + 1);
    gfx::Canvas c(img);
    c.clear(gfx::hex(0x000000));
    for (size_t i = 0; i < maps.size(); ++i) {
        int y = static_cast<int>(i) * rowH + 1;
        // The name, e.g. "turbo"; Font3x5 draws it in capitals.
        c.text(gfx::rect(1, y, labelW - 2, rowH - 1), gfx::colormapName(maps[i]), gfx::hex(0xc0c0c0),
               gfx::Align::Right, gfx::Font::Font3x5);
        // The bar: gradient() with a Colormap colors each column by t = 0..1.
        c.gradient(gfx::rect(labelW, y, barW, rowH - 2), maps[i]);
    }
    std::cout << gfx::render(img, outputOptions());
}

// A 2-D "heat map": every pixel is a value 0..1 looked up in the map.
void showHeatMap(gfx::Colormap map) {
    const int w = 96, h = 64;
    gfx::Image img(w, h);
    // 256 colors computed once; then each pixel is table[index].
    std::vector<gfx::Rgb> table = gfx::colormapTable(map);
    for (int y = 0; y < h; ++y) {
        gfx::Rgb* row = img.row(y);  // direct row access: the fastest way to fill pixels
        for (int x = 0; x < w; ++x) {
            // Two bumps and a ripple; v ends up roughly in 0..1.
            double dx1 = x - 30.0, dy1 = y - 24.0, dx2 = x - 70.0, dy2 = y - 44.0;
            double v = std::exp(-(dx1 * dx1 + dy1 * dy1) / 300.0) + 0.7 * std::exp(-(dx2 * dx2 + dy2 * dy2) / 150.0) +
                       0.08 * std::sin(x * 0.3) * std::cos(y * 0.3);
            int index = static_cast<int>(v * 255);
            if (index < 0) index = 0;
            if (index > 255) index = 255;
            row[x] = table[static_cast<size_t>(index)];
        }
    }
    std::cout << "colormap: " << gfx::colormapName(map) << "\n" << gfx::render(img, outputOptions());
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        showAllMaps();
        return 0;
    }
    gfx::Colormap map;
    if (!gfx::parseColormap(argv[1], map)) {  // accepts the names shown by colormapName()
        std::cerr << "unknown colormap '" << argv[1] << "'; one of:";
        std::vector<gfx::Colormap> maps = gfx::allColormaps();
        for (size_t i = 0; i < maps.size(); ++i) std::cerr << " " << gfx::colormapName(maps[i]);
        std::cerr << "\n";
        return 2;
    }
    showHeatMap(map);
    return 0;
}
