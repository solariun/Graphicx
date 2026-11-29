// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   examples/gfx-mandelbrot.cpp
//
//  What this file does
//  -------------------
//  An explorer for the Mandelbrot set, full screen.  Pan with the arrow
//  keys, zoom with + and -, change the colormap, the iteration limit and the
//  pixel resolution.  The picture is computed only when something changes.
//
//      make examples && ./bin/example-gfx-mandelbrot
//
//  Keys:  arrows = move   + / = zoom in   - zoom out   c = colormap
//         i / I = more / fewer iterations   t = truecolor / 256 colors
//         r = reset   q, Esc or Ctrl+C = quit
//
//  What to learn here
//  ------------------
//  Redrawing on demand (an interactive viewer, not an animation): wait for a
//  key with a timeout, recompute only after a change.  Mapping pixels to a
//  coordinate system (the complex plane) with the right aspect ratio:
//  a terminal cell is 1 pixel wide and 2 pixels tall, so the Image has
//  square pixels and no correction is needed.  Smooth coloring with a
//  colormap (continuous escape count -> 0..1).
// ============================================================================
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "graphicx/color.h"
#include "graphicx/graphicx.h"
#include "graphicx/terminal.h"

namespace {

struct View {
    double centerX, centerY;  // middle of the screen in the complex plane
    double scale;             // plane units per pixel
    int maxIterations;
};

// Computes the whole picture.  For every pixel: iterate z = z^2 + c and
// count the steps until |z| > 2 (escapes) or the limit is reached (inside).
void computeMandelbrot(gfx::Image& img, const View& v, const std::vector<gfx::Rgb>& table) {
    const double logTwo = std::log(2.0);
    for (int py = 0; py < img.height(); ++py) {
        gfx::Rgb* row = img.row(py);
        double ci = v.centerY + (py - img.height() / 2.0) * v.scale;
        for (int px = 0; px < img.width(); ++px) {
            double cr = v.centerX + (px - img.width() / 2.0) * v.scale;
            double zr = 0, zi = 0;
            int n = 0;
            while (n < v.maxIterations && zr * zr + zi * zi <= 256.0) {  // a big radius gives smoother colors
                double t = zr * zr - zi * zi + cr;
                zi = 2 * zr * zi + ci;
                zr = t;
                ++n;
            }
            if (n >= v.maxIterations) {
                row[px] = gfx::hex(0x000000);  // inside the set: black
                continue;
            }
            // "Smooth" iteration count: removes the visible bands between
            // whole counts.  Then fold it into 0..1 and look up a color.
            double smooth = n + 1 - std::log(std::log(std::sqrt(zr * zr + zi * zi))) / logTwo;
            double t = std::fmod(smooth * 0.02, 1.0);
            if (t < 0) t = 0;
            row[px] = table[static_cast<size_t>(t * 255)];
        }
    }
}

View initialView(int width) {
    View v;
    v.centerX = -0.6;
    v.centerY = 0;
    v.scale = 3.2 / (width > 0 ? width : 80);  // about 3.2 units across the screen
    v.maxIterations = 200;
    return v;
}

}  // namespace

int main() {
    namespace term = gfx::terminal;

    term::Session session;
    gfx::Options options;
    gfx::Screen screen(options);
    gfx::Image frame;
    std::string out;

    std::vector<gfx::Colormap> maps = gfx::allColormaps();
    size_t mapIndex = 0;  // Classic
    std::vector<gfx::Rgb> table = gfx::colormapTable(maps[mapIndex]);

    View view = initialView(term::size().columns);
    bool dirty = true;  // something changed: recompute before the next wait

    for (;;) {
        if (term::Session::resized()) {
            session.write("\x1b[0m\x1b[2J");
            screen.invalidate();
            dirty = true;
        }
        if (dirty) {
            term::Size size = term::size();
            int rows = size.rows > 2 ? size.rows - 1 : 1;  // last line: status
            frame.resize(size.columns, rows * 2);
            computeMandelbrot(frame, view, table);
            out.clear();
            screen.draw(frame, out);
            char status[200];
            std::snprintf(status, sizeof(status),
                          "\x1b[%d;1H\x1b[0m\x1b[2K zoom %.3g  iterations %d  %s | arrows move  +/- zoom  c colormap  i/I "
                          "iterations  r reset  q quit",
                          rows + 1, 3.2 / (view.scale * frame.width()), view.maxIterations,
                          gfx::colormapName(maps[mapIndex]));
            out += status;
            session.write(out);
            dirty = false;
        }

        // Nothing animates, so just wait for a key (with a timeout, so a
        // resize or Ctrl+C is noticed even without key presses).
        int key = session.readKey(200);
        if (term::Session::interrupted() || key == 'q' || key == term::KeyEscape) break;
        if (key == term::KeyNone) continue;

        double step = 10 * view.scale;  // pan by 10 pixels
        switch (key) {
            case term::KeyLeft: view.centerX -= step; break;
            case term::KeyRight: view.centerX += step; break;
            case term::KeyUp: view.centerY -= step; break;
            case term::KeyDown: view.centerY += step; break;
            case '+':
            case '=': view.scale /= 1.5; break;
            case '-':
            case '_': view.scale *= 1.5; break;
            case 'i': view.maxIterations = view.maxIterations * 3 / 2; break;
            case 'I': if (view.maxIterations > 20) view.maxIterations = view.maxIterations * 2 / 3; break;
            case 'r': view = initialView(frame.width()); break;
            case 'c':
                mapIndex = (mapIndex + 1) % maps.size();
                table = gfx::colormapTable(maps[mapIndex]);
                break;
            case 't':
                options.colorMode = options.colorMode == gfx::ColorMode::TrueColor ? gfx::ColorMode::Palette256
                                                                                    : gfx::ColorMode::TrueColor;
                screen.setOptions(options);
                break;
            default: continue;  // unknown key: nothing to redraw
        }
        dirty = true;
    }
    return 0;
}
