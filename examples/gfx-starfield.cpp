// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   examples/gfx-starfield.cpp
//
//  What this file does
//  -------------------
//  Flying through a field of stars: 400 points in 3-D, projected onto the
//  screen every frame, drawn as anti-aliased streaks that get brighter and
//  longer as the stars come closer.  Full screen, 30 frames per second.
//
//      make examples && ./bin/example-gfx-starfield
//
//  Keys:  Up / Down = faster / slower   q, Esc or Ctrl+C = quit
//
//  What to learn here
//  ------------------
//  Drawing each frame from scratch with gfx::Canvas (clear, then draw) and
//  letting gfx::Screen work out which cells changed: a mostly black picture
//  costs very few bytes per frame.  Perspective projection in three lines.
//  Truecolor is used when the terminal announces it (COLORTERM).
// ============================================================================
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "graphicx/canvas.h"
#include "graphicx/terminal.h"

namespace {

struct Star {
    double x, y, z;  // x, y in -1..1 (left..right, top..bottom), z = distance 0..1
};

double random01() { return std::rand() / (RAND_MAX + 1.0); }

// A new star far away at a random position.
Star newStar() {
    Star s;
    s.x = random01() * 2 - 1;
    s.y = random01() * 2 - 1;
    s.z = 0.2 + random01() * 0.8;
    return s;
}

}  // namespace

int main() {
    namespace term = gfx::terminal;
    using Clock = std::chrono::steady_clock;

    gfx::Options options;
    const char* colorterm = std::getenv("COLORTERM");
    if (colorterm && (std::strcmp(colorterm, "truecolor") == 0 || std::strcmp(colorterm, "24bit") == 0))
        options.colorMode = gfx::ColorMode::TrueColor;

    term::Session session;
    gfx::Screen screen(options);
    gfx::Image frame;
    std::string out;

    std::vector<Star> stars(300);
    for (size_t i = 0; i < stars.size(); ++i) stars[i] = newStar();
    double speed = 0.008;  // how much closer every star gets per frame

    Clock::time_point deadline = Clock::now();
    for (;;) {
        if (term::Session::resized()) {
            session.write("\x1b[0m\x1b[2J");
            screen.invalidate();
        }
        term::Size size = term::size();
        frame.resize(size.columns, size.rows * 2);  // fill the terminal: 1 x 2 pixels per cell
        gfx::Canvas c(frame);
        c.clear(gfx::hex(0x000008));

        // Screen centre and a scale so x, y = +-1 reach the edges.
        double cx = frame.width() / 2.0, cy = frame.height() / 2.0;
        double sx = frame.width() / 2.0, sy = frame.height() / 2.0;
        for (size_t i = 0; i < stars.size(); ++i) {
            Star& s = stars[i];
            // Perspective: screen position = position / distance.  Compute it
            // before and after moving: the line between them is the streak.
            double x0 = cx + s.x / s.z * sx * 0.3, y0 = cy + s.y / s.z * sy * 0.3;
            s.z -= speed;
            if (s.z <= 0.02) {  // passed the viewer: recycle it far away
                s = newStar();
                continue;
            }
            double x1 = cx + s.x / s.z * sx * 0.3, y1 = cy + s.y / s.z * sy * 0.3;
            if (x1 < 0 || y1 < 0 || x1 >= frame.width() || y1 >= frame.height()) {
                s = newStar();  // left the screen
                continue;
            }
            // Closer = brighter, and a little bluish-white.
            double light = 1.0 - s.z;  // 0 (far) .. 1 (near)
            gfx::Rgb color = gfx::lerp(gfx::hex(0x303050), gfx::hex(0xe0f0ff), light);
            c.lineAA(x0, y0, x1, y1, color);
            if (light > 0.7) c.pixel(static_cast<int>(x1), static_cast<int>(y1), gfx::hex(0xffffff));
        }

        out.clear();
        screen.draw(frame, out);  // only the cells whose colors changed
        session.write(out);

        // Frame pacing: wait until the next deadline, handling keys.
        deadline += std::chrono::milliseconds(33);
        if (deadline < Clock::now()) deadline = Clock::now();
        for (;;) {
            int ms = static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(deadline - Clock::now()).count());
            int key = session.readKey(ms > 0 ? ms : 0);
            if (term::Session::interrupted() || key == 'q' || key == term::KeyEscape) return 0;  // ~Session restores
            if (key == term::KeyUp && speed < 0.05) speed *= 1.25;
            if (key == term::KeyDown && speed > 0.001) speed /= 1.25;
            if (key == term::KeyNone) break;
        }
    }
}
