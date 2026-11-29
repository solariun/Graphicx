// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   examples/gfx-shapes.cpp
//
//  What this file does
//  -------------------
//  A gallery of every gfx::Canvas primitive: 12 tiles (3 across, 4 down),
//  each with a label and one family of shapes - lines, anti-aliased lines,
//  thick and dashed lines, rectangles, rounded rectangles, circles,
//  ellipses, arcs and pies, triangles and polygons, polylines, gradients and
//  images.  Prints the gallery; can also save it as a PNG.
//
//      make examples && ./bin/example-gfx-shapes
//      ./bin/example-gfx-shapes --png shapes.png      (also save, 4x larger)
//
//  What to learn here
//  ------------------
//  Coordinates are pixels, (0, 0) is the top-left corner, y grows down.
//  Every call is clipped to the image and to Canvas::setClip(), which this
//  program uses to keep each tile's drawing inside its tile.
// ============================================================================
#include <cmath>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

#include "graphicx/canvas.h"
#include "graphicx/png.h"

namespace {

const int kTileW = 40, kTileH = 40;  // one tile, in pixels
const int kLabelH = 7;               // label strip at the top of each tile
const double kPi = 3.14159265358979323846;

// Rectangle of tile number i (0..11), left to right, top to bottom.
gfx::Rect tile(int i) { return gfx::rect((i % 3) * kTileW, (i / 3) * kTileH, kTileW, kTileH); }

// Starts a tile: dark background, label, and a clip rectangle so nothing
// drawn for this tile can spill into its neighbours.  Returns the drawing
// area (the tile minus the label strip).
gfx::Rect beginTile(gfx::Canvas& c, int i, const char* label) {
    gfx::Rect t = tile(i);
    c.resetClip();
    c.fillRect(gfx::inset(t, 1), gfx::hex(0x14141c));           // 1-pixel gap between tiles
    c.text(gfx::rect(t.x, t.y + 1, t.width, 6), label, gfx::hex(0x9090a8), gfx::Align::Center,
           gfx::Font::Font3x5);                                  // small upper-case font
    gfx::Rect area = gfx::rect(t.x + 2, t.y + kLabelH + 1, t.width - 4, t.height - kLabelH - 3);
    c.setClip(area);                                             // everything below stays inside
    return area;
}

}  // namespace

int main(int argc, char** argv) {
    gfx::Image img(3 * kTileW, 4 * kTileH);  // 120 x 160 pixels -> 120 x 80 characters
    gfx::Canvas c(img);
    c.clear(gfx::hex(0x000000));

    // 1. line(): Bresenham, integer end points, one pixel wide, crisp.
    gfx::Rect a = beginTile(c, 0, "LINE");
    for (int i = 0; i <= 8; ++i)
        c.line(a.x, a.bottom() - 1, a.x + i * (a.width - 1) / 8, a.y, gfx::hsv(i * 40.0, 0.8, 1.0));

    // 2. lineAA(): anti-aliased (Xiaolin Wu).  Takes doubles: sub-pixel ends.
    a = beginTile(c, 1, "LINEAA");
    for (int i = 0; i <= 8; ++i)
        c.lineAA(a.x, a.bottom() - 1, a.x + i * (a.width - 1) / 8.0, a.y, gfx::hsv(i * 40.0, 0.8, 1.0));

    // 3. thickLine() (round ends) and dashedLine() (on / off lengths).
    a = beginTile(c, 2, "THICK DASH");
    c.thickLine(a.x + 4, a.y + 4, a.right() - 5, a.y + 12, 4, gfx::hex(0xffb000));
    c.thickLine(a.x + 4, a.y + 12, a.right() - 5, a.y + 4, 2, gfx::hex(0x40d0ff));
    c.dashedLine(a.x + 2, a.y + 20, a.right() - 3, a.y + 20, gfx::hex(0xffffff));         // 4 on, 3 off
    c.dashedLine(a.x + 2, a.y + 26, a.right() - 3, a.y + 26, gfx::hex(0x80ff80), 1, 2);   // dotted

    // 4. rect() outline, fillRect() solid, fillRect(alpha) see-through.
    a = beginTile(c, 3, "RECT");
    c.rect(gfx::rect(a.x + 2, a.y + 2, 20, 14), gfx::hex(0xffffff));
    c.fillRect(gfx::rect(a.x + 8, a.y + 8, 20, 14), gfx::hex(0x3080ff));
    c.fillRect(gfx::rect(a.x + 14, a.y + 14, 20, 14), gfx::hex(0xff4060), 0.6);  // 60% opaque

    // 5. roundRect() / fillRoundRect(): corner radius in pixels.
    a = beginTile(c, 4, "ROUNDRECT");
    c.fillRoundRect(gfx::rect(a.x + 2, a.y + 2, 32, 12), 5, gfx::hex(0x40c080));
    c.roundRect(gfx::rect(a.x + 2, a.y + 17, 32, 11), 3, gfx::hex(0xffd080));

    // 6. circle() (midpoint), fillCircle(), circleAA() (smooth edge).
    a = beginTile(c, 5, "CIRCLE");
    c.fillCircle(a.x + 10, a.y + 15, 9, gfx::hex(0xffb000));
    c.circle(a.x + 10, a.y + 15, 12, gfx::hex(0xffffff));
    c.circleAA(a.x + 27.5, a.y + 15.5, 7.3, gfx::hex(0x40d0ff));

    // 7. ellipse() / fillEllipse(): centre and two radii.
    a = beginTile(c, 6, "ELLIPSE");
    c.fillEllipse(a.x + 18, a.y + 15, 16, 7, gfx::hex(0x8050ff));
    c.ellipse(a.x + 18, a.y + 15, 7, 13, gfx::hex(0xffffff));

    // 8. arc() and pie(): angles in degrees, 0 = 3 o'clock, counter-clockwise.
    a = beginTile(c, 7, "ARC PIE");
    c.pie(a.x + 12, a.y + 15, 11, 0, 120, gfx::hex(0xff4060));
    c.pie(a.x + 12, a.y + 15, 11, 120, 250, gfx::hex(0x40c080));
    c.pie(a.x + 12, a.y + 15, 11, 250, 360, gfx::hex(0x3080ff));
    c.arc(a.x + 28, a.y + 15, 6, 45, 315, gfx::hex(0xffd080));   // a "Pac-Man" outline

    // 9. triangle(), fillTriangle(), fillPolygon() (even-odd rule).
    a = beginTile(c, 8, "POLYGON");
    c.fillTriangle(gfx::point(a.x + 2, a.bottom() - 2), gfx::point(a.x + 10, a.y + 2),
                   gfx::point(a.x + 18, a.bottom() - 2), gfx::hex(0x40d0ff));
    std::vector<gfx::Point> star;  // a five-pointed star: points alternate between two radii
    for (int i = 0; i < 10; ++i) {
        double ang = -kPi / 2 + i * kPi / 5, r = (i % 2) ? 5 : 12;
        star.push_back(gfx::point(a.x + 26 + static_cast<int>(std::lround(r * std::cos(ang))),
                                  a.y + 16 + static_cast<int>(std::lround(r * std::sin(ang)))));
    }
    c.fillPolygon(star, gfx::hex(0xffd000));
    c.polygon(star, gfx::hex(0xff8000));  // outline on top

    // 10. polyline(): a list of points joined by lines (true = anti-aliased).
    a = beginTile(c, 9, "POLYLINE");
    std::vector<gfx::Point> wave;
    for (int x = 0; x < a.width; x += 2)
        wave.push_back(gfx::point(a.x + x, a.y + a.height / 2 + static_cast<int>(10 * std::sin(x * 0.25))));
    c.polyline(wave, gfx::hex(0x80ff80), true);

    // 11. gradient(): two colors (horizontal or vertical) or a whole colormap.
    a = beginTile(c, 10, "GRADIENT");
    c.gradient(gfx::rect(a.x, a.y, a.width, 9), gfx::hex(0x000000), gfx::hex(0xffb000));
    c.gradient(gfx::rect(a.x, a.y + 11, 16, a.height - 11), gfx::hex(0x3080ff), gfx::hex(0x000000), true);
    c.gradient(gfx::rect(a.x + 18, a.y + 11, a.width - 18, a.height - 11), gfx::Colormap::Inferno, true);

    // 12. drawImage(): copy another Image - as is, scaled into a rectangle,
    //     or blended with an opacity.  Here a tiny 4x4 checkerboard...
    a = beginTile(c, 11, "IMAGE");
    gfx::Image checker(4, 4);
    for (int y = 0; y < 4; ++y)
        for (int x = 0; x < 4; ++x) checker.set(x, y, ((x + y) % 2) ? gfx::hex(0xffffff) : gfx::hex(0xff4060));
    c.drawImage(checker, gfx::rect(a.x + 1, a.y + 1, 16, 16), false);   // ...scaled 4x, crisp (nearest)
    c.drawImage(checker, gfx::rect(a.x + 19, a.y + 1, 16, 16), true);   // ...scaled 4x, smooth (bilinear)
    c.drawImage(checker, a.x + 6, a.y + 20);                             // ...1:1
    c.drawImage(checker, gfx::rect(a.x + 14, a.y + 18, 8, 8), false);    // ...2x, then a see-through copy:
    c.drawImage(checker, a.x + 26, a.y + 20, 0.4);

    c.resetClip();

    // Print it.  render() with default options = 1 column per pixel.
    std::cout << gfx::render(img);

    // Optional: save a PNG.  A 120x160 file is tiny, so first scale it 4x
    // into a bigger Image (drawImage into a rectangle, nearest = crisp).
    if (argc == 3 && std::strcmp(argv[1], "--png") == 0) {
        gfx::Image big(img.width() * 4, img.height() * 4);
        gfx::Canvas(big).drawImage(img, gfx::rect(0, 0, big.width(), big.height()), false);
        std::string error;
        if (!gfx::savePng(argv[2], big, error)) {
            std::cerr << "error: " << error << "\n";
            return 1;
        }
        std::cerr << "saved " << argv[2] << " (" << big.width() << "x" << big.height() << ")\n";
    }
    return 0;
}
