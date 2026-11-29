// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   examples/gfx-life.cpp
//
//  What this file does
//  -------------------
//  Conway's Game of Life drawn with braille dots: every terminal cell shows
//  2 x 4 life cells, so an 80 x 24 terminal holds a 160 x 92 world.  Young
//  cells are bright, old ones fade along a colormap.  A title bar and a
//  status line are drawn as ordinary text around the dots.
//
//      make examples && ./bin/example-gfx-life
//
//  Keys:  space = pause   r = new random world   g = glider gun
//         q, Esc or Ctrl+C = quit
//
//  What to learn here
//  ------------------
//  gfx::ui::DotCanvas: a "pixel" canvas of braille dots for crisp plots and
//  simulations (set / unset / get / line), painted onto a gfx::ui::Surface
//  with paint(), together with normal text drawn by a gfx::ui::Painter.
//  gfx::ui::Display then sends only the cells that changed.  This is the
//  interface side of Graphicx (cells), as opposed to gfx::Screen (pictures).
//  Note: a braille cell has ONE foreground color for its 8 dots (the last
//  dot set decides), so colors are per cell, shapes are per dot.
// ============================================================================
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "graphicx/terminal.h"
#include "graphicx/ui.h"

namespace {

// The world: width x height cells, each with an age (0 = dead).  Edges wrap
// around (a torus), so gliders fly forever.
class World {
public:
    void resize(int w, int h) {
        w_ = w;
        h_ = h;
        age_.assign(static_cast<size_t>(w) * h, 0);
        next_ = age_;
    }
    int width() const { return w_; }
    int height() const { return h_; }
    int age(int x, int y) const { return age_[index(x, y)]; }
    void set(int x, int y) { age_[index(x, y)] = 1; }

    void randomize() {
        for (size_t i = 0; i < age_.size(); ++i) age_[i] = (std::rand() % 4 == 0) ? 1 : 0;
    }
    void clear() { age_.assign(age_.size(), 0); }

    // One generation: a live cell with 2 or 3 neighbours lives on (and ages),
    // a dead cell with exactly 3 is born.
    void step() {
        for (int y = 0; y < h_; ++y) {
            for (int x = 0; x < w_; ++x) {
                int n = 0;
                for (int dy = -1; dy <= 1; ++dy)
                    for (int dx = -1; dx <= 1; ++dx)
                        if ((dx || dy) && age(x + dx, y + dy) > 0) ++n;
                int a = age(x, y);
                next_[index(x, y)] = (a > 0 && (n == 2 || n == 3)) ? (a < 255 ? a + 1 : a) : (a == 0 && n == 3 ? 1 : 0);
            }
        }
        age_.swap(next_);
    }

private:
    size_t index(int x, int y) const {
        x = (x % w_ + w_) % w_;  // wrap around the edges
        y = (y % h_ + h_) % h_;
        return static_cast<size_t>(y) * w_ + x;
    }
    int w_ = 0, h_ = 0;
    std::vector<int> age_, next_;
};

// Gosper's glider gun, a pattern that shoots gliders forever.
void gliderGun(World& world, int ox, int oy) {
    static const char* rows[] = {"........................O...........",
                                 "......................O.O...........",
                                 "............OO......OO............OO",
                                 "...........O...O....OO............OO",
                                 "OO........O.....O...OO..............",
                                 "OO........O...O.OO....O.O...........",
                                 "..........O.....O.......O...........",
                                 "...........O...O....................",
                                 "............OO......................"};
    world.clear();
    for (int y = 0; y < 9; ++y)
        for (int x = 0; rows[y][x]; ++x)
            if (rows[y][x] == 'O') world.set(ox + x, oy + y);
}

}  // namespace

int main() {
    namespace term = gfx::terminal;
    namespace ui = gfx::ui;

    term::Session session;
    ui::Display display(gfx::ColorMode::Palette256);  // Palette256 works everywhere; TrueColor for exact colors
    ui::Surface surface;
    ui::DotCanvas dots;
    World world;
    std::string out;
    std::vector<gfx::Rgb> ageColors = gfx::colormapTable(gfx::Colormap::Viridis, 64);

    bool paused = false;
    int generation = 0;
    for (;;) {
        // ---- size: all cells but the title and status lines hold dots
        term::Size size = term::size();
        if (surface.width() != size.columns || surface.height() != size.rows || term::Session::resized()) {
            surface.resize(size.columns, size.rows);
            dots.resize(size.columns, size.rows > 2 ? size.rows - 2 : 1);
            world.resize(dots.dotWidth(), dots.dotHeight());  // one life cell per braille dot
            world.randomize();
            generation = 0;
            session.write("\x1b[0m\x1b[2J");
            display.invalidate();
        }

        // ---- dots: one per live cell, colored by age (young = yellow end)
        dots.clear();
        for (int y = 0; y < world.height(); ++y)
            for (int x = 0; x < world.width(); ++x) {
                int a = world.age(x, y);
                if (a > 0) dots.set(x, y, ageColors[static_cast<size_t>(63 - (a < 63 ? a : 63))]);
            }

        // ---- the screen: background, title, dots, status
        ui::Painter p(surface);
        p.fill(gfx::hex(0x000000));
        p.fill(gfx::rect(0, 0, surface.width(), 1), gfx::hex(0x203040));
        p.text(1, 0, "Conway's Game of Life - braille dots, 2x4 per cell", gfx::hex(0xffffff), ui::Bold);
        dots.paint(p, 0, 1);  // top-left cell of the dots: column 0, row 1
        char status[128];
        std::snprintf(status, sizeof(status), "generation %d  world %dx%d  %s | space pause  r random  g gun  q quit",
                      generation, world.width(), world.height(), paused ? "PAUSED" : "");
        p.text(1, surface.height() - 1, status, gfx::hex(0x80a0c0));

        out.clear();
        display.render(surface, out);  // only the changed cells
        session.write(out);

        // ---- advance, then wait ~70 ms (about 15 generations a second)
        if (!paused) {
            world.step();
            ++generation;
        }
        int key = session.readKey(70);
        if (term::Session::interrupted() || key == 'q' || key == term::KeyEscape) break;
        if (key == ' ') paused = !paused;
        if (key == 'r') {
            world.randomize();
            generation = 0;
        }
        if (key == 'g') {
            gliderGun(world, 2, 2);
            generation = 0;
        }
    }
    return 0;
}
