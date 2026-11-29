// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   examples/gfx-png-save.cpp
//
//  What this file does
//  -------------------
//  Paints a synthwave sunset (sky gradient, a striped sun, mountain ranges,
//  a perspective grid and stars) at 320 x 200, saves it as a PNG file,
//  reads the file back to prove it round-trips exactly, saves a greyscale
//  copy too, and prints the picture.
//
//      make examples && ./bin/example-gfx-png-save                (writes sunset.png)
//      ./bin/example-gfx-png-save out.png
//
//  What to learn here
//  ------------------
//  gfx::savePng(path, image, error) and gfx::encodePng(image) (png.h) write
//  any Image as PNG with no external library; gfx::loadImage() (image_io.h)
//  reads it back.  Pure-grey images are stored as 8-bit greyscale PNG
//  automatically (a third of the data).  Composing a scene from simple
//  layers, back to front: each layer covers parts of the previous ones.
// ============================================================================
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

#include "graphicx/canvas.h"
#include "graphicx/image_io.h"
#include "graphicx/png.h"

namespace {

// A mountain range: a polygon whose top edge is a sum of sine waves,
// closed along the bottom of the picture.
void mountains(gfx::Canvas& c, int baseY, double height, double seed, gfx::Rgb color) {
    std::vector<gfx::Point> p;
    p.push_back(gfx::point(0, c.height()));
    for (int x = 0; x <= c.width(); x += 4) {
        double h = height * (0.55 + 0.25 * std::sin(x * 0.021 + seed) + 0.15 * std::sin(x * 0.057 + seed * 2.3) +
                             0.05 * std::sin(x * 0.19 + seed * 5.1));
        p.push_back(gfx::point(x, baseY - static_cast<int>(h)));
    }
    p.push_back(gfx::point(c.width(), c.height()));
    c.fillPolygon(p, color);
}

gfx::Image paintSunset(int w, int h) {
    gfx::Image img(w, h);
    gfx::Canvas c(img);
    const int horizon = h * 62 / 100;

    // 1. Sky: deep purple at the top to hot pink at the horizon.
    c.gradient(gfx::rect(0, 0, w, horizon), gfx::hex(0x120428), gfx::hex(0xff3c8c), true);

    // 2. Stars in the upper sky (fixed seed: the same picture every run).
    std::srand(7);
    for (int i = 0; i < 80; ++i) {
        int x = std::rand() % w, y = std::rand() % (horizon / 2);
        c.pixel(x, y, gfx::hex(0xffffff), 0.3 + (std::rand() % 70) / 100.0);  // blended: some faint
    }

    // 3. The sun: a disc drawn line by line (each line as wide as the
    //    circle at that height), its color going from yellow to pink, with
    //    gaps that get thicker towards the bottom.
    int sunX = w / 2, sunY = horizon - 44, sunR = 42;
    for (int y = sunY - sunR; y <= sunY + sunR; ++y) {
        double t = (y - (sunY - sunR)) / (2.0 * sunR);
        int half = static_cast<int>(std::sqrt(static_cast<double>(sunR * sunR - (y - sunY) * (y - sunY))));
        bool gap = t > 0.45 && (y % 8) < static_cast<int>((t - 0.45) * 12);
        if (!gap) c.hline(sunX - half, sunX + half, y, gfx::lerp(gfx::hex(0xffe060), gfx::hex(0xff2878), t));
    }

    // 4. Two mountain ranges, the far one lighter (atmospheric depth).
    mountains(c, horizon, 40, 1.0, gfx::hex(0x5a1a6e));
    mountains(c, horizon + 2, 22, 4.0, gfx::hex(0x2a0c3c));

    // 5. The ground and its perspective grid: horizontal lines bunch up
    //    towards the horizon, vertical lines converge to the centre.
    c.fillRect(gfx::rect(0, horizon, w, h - horizon), gfx::hex(0x0c0418));
    for (int i = 1; i < 12; ++i) {
        double d = i / 11.0;
        int y = horizon + static_cast<int>((h - horizon) * d * d);
        c.hline(0, w - 1, y, gfx::lerp(gfx::hex(0x401060), gfx::hex(0xff3cc8), d));
    }
    for (int i = -12; i <= 12; ++i)
        c.lineAA(w / 2.0 + i * 6, horizon, w / 2.0 + i * 60, h - 1, gfx::hex(0xc030b0));
    c.hline(0, w - 1, horizon, gfx::hex(0xff70d0));  // bright horizon line
    return img;
}

}  // namespace

int main(int argc, char** argv) {
    std::string path = argc > 1 ? argv[1] : "sunset.png";
    gfx::Image sunset = paintSunset(320, 200);

    // ---- save: false + a message on failure (bad folder, disk full...)
    std::string error;
    if (!gfx::savePng(path, sunset, error)) {
        std::cerr << "error: " << error << "\n";
        return 1;
    }
    // encodePng() gives the same bytes in memory (to send over a network,
    // embed in another file...).
    std::string bytes = gfx::encodePng(sunset);
    std::cout << "saved " << path << ": " << sunset.width() << " x " << sunset.height() << ", " << bytes.size()
              << " bytes (raw RGB would be " << sunset.width() * sunset.height() * 3 << ")\n";

    // ---- read it back and compare every pixel: PNG is lossless.
    try {
        gfx::Image back = gfx::loadImage(path);
        int different = 0;
        for (int y = 0; y < back.height(); ++y)
            for (int x = 0; x < back.width(); ++x)
                if (back.get(x, y) != sunset.get(x, y)) ++different;
        std::cout << "read back: " << back.width() << " x " << back.height() << ", " << different
                  << " pixels differ\n";
    } catch (const gfx::ImageError& e) {
        std::cerr << "error: " << e.what() << "\n";
        return 1;
    }

    // ---- a greyscale copy: brightness() per pixel.  Because r = g = b
    //      everywhere, savePng() writes a smaller 8-bit grey PNG.
    gfx::Image grey(sunset.width(), sunset.height());
    for (int y = 0; y < grey.height(); ++y)
        for (int x = 0; x < grey.width(); ++x) {
            std::uint8_t v = static_cast<std::uint8_t>(gfx::brightness(sunset.get(x, y)));
            grey.set(x, y, gfx::rgb(v, v, v));
        }
    std::string greyPath = path + ".grey.png";
    if (gfx::savePng(greyPath, grey, error))
        std::cout << "saved " << greyPath << ": " << gfx::encodePng(grey).size() << " bytes\n";

    // ---- and show it, 80 characters wide.
    gfx::Options options;
    options.columns = 80;
    std::cout << gfx::render(sunset, options);
    return 0;
}
