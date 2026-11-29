// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   examples/gfx-plasma.cpp
//
//  What this file does
//  -------------------
//  The classic demo-scene "plasma": a sum of sine waves per pixel, looked up
//  in a colormap that slowly cycles, full screen at 30 frames per second,
//  with a status line (frames per second, bytes sent per frame).
//
//      make examples && ./bin/example-gfx-plasma
//
//  Keys:  c = next colormap   t = truecolor / 256 colors   space = pause
//         q, Esc or Ctrl+C = quit (the terminal is restored)
//
//  What to learn here
//  ------------------
//  The animation loop every program in this family uses:
//    gfx::terminal::Session   full screen, keys without Enter, restore on exit
//    gfx::Screen              sends only the cells that changed each frame
//    a fixed frame time       draw, send, then wait for the next deadline
//                             while still reacting to keys at once
//    resizes                  Session::resized() -> clear + Screen::invalidate
//  Also: colormapTable() for a fast palette, Image::row() for fast pixels.
// ============================================================================
#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "graphicx/color.h"
#include "graphicx/graphicx.h"
#include "graphicx/terminal.h"

int main() {
    using Clock = std::chrono::steady_clock;
    namespace term = gfx::terminal;

    term::Session session;          // full screen from here until main() returns
    gfx::Options options;           // Blocks style: 1 x 2 pixels per cell
    gfx::Screen screen(options);
    screen.setOrigin(1, 1);         // picture starts at the top-left corner

    std::vector<gfx::Colormap> maps = gfx::allColormaps();
    size_t mapIndex = 1;            // start with Turbo
    std::vector<gfx::Rgb> table = gfx::colormapTable(maps[mapIndex], 256);

    gfx::Image frame;
    std::string out;                // reused every frame: no allocations in the loop
    const std::chrono::milliseconds frameTime(33);  // ~30 fps
    Clock::time_point deadline = Clock::now();
    Clock::time_point fpsStart = Clock::now();
    int framesThisSecond = 0;
    double fps = 0;
    double t = 0;
    bool paused = false;

    for (;;) {
        // ---- 1. Size: the picture fills the terminal minus the status line.
        //         Each cell shows 2 pixels stacked, so height = rows * 2.
        if (term::Session::resized()) {
            session.write("\x1b[0m\x1b[2J");  // clear the old, differently-sized frame
            screen.invalidate();                // and repaint every cell next time
        }
        term::Size size = term::size();
        int rows = size.rows > 2 ? size.rows - 1 : 1;
        frame.resize(size.columns, rows * 2);

        // ---- 2. Draw: v is a sum of four waves; its fractional part picks
        //         a color from the 256-entry table (+ t, so colors flow).
        for (int y = 0; y < frame.height(); ++y) {
            gfx::Rgb* row = frame.row(y);  // fastest way to write a row of pixels
            for (int x = 0; x < frame.width(); ++x) {
                double cx = x * 0.08, cy = y * 0.08;
                double v = std::sin(cx + t) + std::sin(cy * 1.3 - t * 0.7) + std::sin((cx + cy) * 0.7 + t * 0.4) +
                           std::sin(std::sqrt(cx * cx + cy * cy + 1) - t);
                double phase = v * 0.125 + 0.5 + t * 0.05;  // roughly 0..1, slowly shifting
                phase -= std::floor(phase);                   // wrap into [0, 1)
                // Map 0..1 to 0..1..0 so the colormap is mirrored and the
                // cycling has no hard edge.
                double m = phase < 0.5 ? phase * 2 : 2 - phase * 2;
                row[x] = table[static_cast<size_t>(m * 255)];
            }
        }

        // ---- 3. Send only what changed, then the status line below it.
        out.clear();
        screen.draw(frame, out);
        size_t pictureBytes = out.size();
        char status[160];
        std::snprintf(status, sizeof(status),
                      "\x1b[%d;1H\x1b[0m\x1b[2K %s | %.0f fps | %zu bytes/frame | c colormap  t %s  space pause  q quit",
                      rows + 1, gfx::colormapName(maps[mapIndex]), fps, pictureBytes,
                      options.colorMode == gfx::ColorMode::TrueColor ? "256 colors" : "truecolor");
        out += status;
        session.write(out);

        // ---- 4. Wait for the next frame, reacting to keys meanwhile.
        deadline += frameTime;
        if (deadline < Clock::now()) deadline = Clock::now();  // too slow: don't try to catch up
        bool quit = false;
        for (;;) {
            int msLeft = static_cast<int>(
                std::chrono::duration_cast<std::chrono::milliseconds>(deadline - Clock::now()).count());
            int key = session.readKey(msLeft > 0 ? msLeft : 0);
            if (term::Session::interrupted() || key == 'q' || key == term::KeyEscape) {
                quit = true;
                break;
            }
            if (key == 'c') {
                mapIndex = (mapIndex + 1) % maps.size();
                table = gfx::colormapTable(maps[mapIndex], 256);
            } else if (key == 't') {
                options.colorMode = options.colorMode == gfx::ColorMode::TrueColor ? gfx::ColorMode::Palette256
                                                                                    : gfx::ColorMode::TrueColor;
                screen.setOptions(options);  // new options: next draw repaints everything
            } else if (key == ' ') {
                paused = !paused;
            }
            if (key == term::KeyNone) break;  // timeout: time for the next frame
        }
        if (quit) break;

        if (!paused) t += 0.05;
        ++framesThisSecond;
        double elapsed = std::chrono::duration<double>(Clock::now() - fpsStart).count();
        if (elapsed >= 1.0) {
            fps = framesThisSecond / elapsed;
            framesThisSecond = 0;
            fpsStart = Clock::now();
        }
    }
    return 0;  // ~Session: normal screen, cursor and keyboard are restored
}
