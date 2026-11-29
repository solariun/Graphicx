// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   examples/gfx-waterfall.cpp
//
//  What this file does
//  -------------------
//  A simulated radio spectrum: the top part shows the current spectrum as a
//  filled line, the bottom part a "waterfall" - every frame the history
//  scrolls down one pixel and the newest spectrum is painted on the top row
//  with a colormap.  A few signals drift, fade and hop over the noise.
//
//      make examples && ./bin/example-gfx-waterfall
//
//  Keys:  c = next colormap   q, Esc or Ctrl+C = quit
//
//  What to learn here
//  ------------------
//  Canvas::scroll(rect, dx, dy, fill) moves the pixels of a rectangle and
//  fills the uncovered strip: the whole trick behind waterfalls,
//  oscilloscopes and scrolling games, without redrawing history.  Only the
//  newest row really changes, so gfx::Screen sends... every row, because
//  everything moved one pixel down!  Scrolling content is the worst case for
//  "send only what changed"; keep such areas small or the frame rate modest.
//  Also: an Image kept between frames (the persistent waterfall) next to
//  parts redrawn every frame (the spectrum).
// ============================================================================
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

#include "graphicx/canvas.h"
#include "graphicx/terminal.h"

namespace {

double noise() { return std::rand() / (RAND_MAX + 1.0); }

// The simulated spectrum: `n` values in 0..1 at time t.
void makeSpectrum(std::vector<double>& s, int n, double t) {
    s.resize(static_cast<size_t>(n));
    for (int i = 0; i < n; ++i) {
        double x = static_cast<double>(i) / n;
        double v = 0.10 + 0.08 * noise();                                  // noise floor
        v += 0.7 * std::exp(-std::pow((x - 0.30 - 0.05 * std::sin(t * 0.3)) * 60, 2));  // a drifting carrier
        v += 0.5 * (0.5 + 0.5 * std::sin(t * 2)) * std::exp(-std::pow((x - 0.62) * 25, 2));  // a fading one
        double hop = std::floor(t * 0.5);                                   // jumps every 2 seconds
        double hx = 0.75 + 0.15 * std::sin(hop * 12.9898);
        v += 0.6 * std::exp(-std::pow((x - hx) * 120, 2));
        s[static_cast<size_t>(i)] = v > 1 ? 1 : v;
    }
}

}  // namespace

int main() {
    namespace term = gfx::terminal;
    using Clock = std::chrono::steady_clock;

    term::Session session;
    gfx::Screen screen;
    gfx::Image frame;
    std::string out;
    std::vector<double> spectrum;
    std::vector<gfx::Colormap> maps = gfx::allColormaps();
    size_t mapIndex = 0;  // Classic: the SDR look
    std::vector<gfx::Rgb> table = gfx::colormapTable(maps[mapIndex]);

    Clock::time_point start = Clock::now(), deadline = start;
    for (;;) {
        term::Size size = term::size();
        if (term::Session::resized() || frame.width() != size.columns || frame.height() != size.rows * 2) {
            session.write("\x1b[0m\x1b[2J");
            screen.invalidate();
            frame.resize(size.columns, size.rows * 2);
            gfx::Canvas(frame).clear(gfx::hex(0x000000));  // history starts empty
        }
        gfx::Canvas c(frame);
        int w = frame.width(), split = frame.height() / 3;  // top third: spectrum
        gfx::Rect top = gfx::rect(0, 0, w, split), fall = gfx::rect(0, split + 1, w, frame.height() - split - 1);

        double t = std::chrono::duration<double>(Clock::now() - start).count();
        makeSpectrum(spectrum, w, t);

        // ---- waterfall: move the history down one pixel, paint the new row.
        c.scroll(fall, 0, 1, gfx::hex(0x000000));
        for (int x = 0; x < w; ++x)
            c.pixel(x, fall.y, table[static_cast<size_t>(spectrum[static_cast<size_t>(x)] * 255)]);

        // ---- spectrum: redrawn from scratch each frame - background with a
        //      grid, a filled area under the curve, the curve on top.
        c.gradient(top, gfx::hex(0x101828), gfx::hex(0x000000), true);
        for (int gy = 1; gy < 4; ++gy) c.dashedLine(0, top.height * gy / 4, w - 1, top.height * gy / 4, gfx::hex(0x283040), 2, 3);
        std::vector<gfx::Point> curve;
        for (int x = 0; x < w; ++x) {
            int y = top.bottom() - 1 - static_cast<int>(spectrum[static_cast<size_t>(x)] * (top.height - 2));
            c.vline(x, y, top.bottom() - 1, gfx::scale(table[static_cast<size_t>(spectrum[static_cast<size_t>(x)] * 255)], 0.35));
            curve.push_back(gfx::point(x, y));
        }
        c.polyline(curve, gfx::hex(0xffffff), true);
        c.hline(0, w - 1, split, gfx::hex(0x405060));  // separator
        c.text(2, 2, gfx::colormapName(maps[mapIndex]), gfx::hex(0xffb000), gfx::Font::Font3x5);

        out.clear();
        screen.draw(frame, out);
        session.write(out);

        deadline += std::chrono::milliseconds(50);  // 20 fps: scrolling is costly
        if (deadline < Clock::now()) deadline = Clock::now();
        for (;;) {
            int ms = static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(deadline - Clock::now()).count());
            int key = session.readKey(ms > 0 ? ms : 0);
            if (term::Session::interrupted() || key == 'q' || key == term::KeyEscape) return 0;
            if (key == 'c') {
                mapIndex = (mapIndex + 1) % maps.size();
                table = gfx::colormapTable(maps[mapIndex]);
            }
            if (key == term::KeyNone) break;
        }
    }
}
