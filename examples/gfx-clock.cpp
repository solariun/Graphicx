// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   examples/gfx-clock.cpp
//
//  What this file does
//  -------------------
//  An analogue clock drawn with gfx::Canvas: a shaded face, 60 tick marks,
//  the numbers 1-12, hour / minute / second hands with a smooth sweep, and
//  the date.  It runs full screen and scales with the terminal.  When the
//  output is not a terminal (a pipe or a file) it prints the clock once.
//
//      make examples && ./bin/example-gfx-clock
//      ./bin/example-gfx-clock > clock.txt          (one picture, no animation)
//
//  Keys:  q, Esc or Ctrl+C = quit
//
//  What to learn here
//  ------------------
//  Polar coordinates for round things: a point at angle a and distance r
//  from the centre is (cx + r*sin(a), cy - r*cos(a)) with a = 0 at 12
//  o'clock, clockwise - the clock's own convention.  Canvas::thickLine for
//  hands, circleAA / fillCircle for the face, text() in a Rect to centre the
//  numbers.  Drawing one function both for the animation and for print.
// ============================================================================
#include <chrono>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <iostream>
#include <string>

#include "graphicx/canvas.h"
#include "graphicx/terminal.h"

namespace {

const double kPi = 3.14159265358979323846;

// Point at `fraction` of a full turn (0 = 12 o'clock, 0.25 = 3 o'clock) and
// `radius` pixels from (cx, cy).
void polar(double cx, double cy, double fraction, double radius, double& x, double& y) {
    double a = fraction * 2 * kPi;
    x = cx + radius * std::sin(a);
    y = cy - radius * std::cos(a);  // minus: y grows downwards on screen
}

// Draws the whole clock for time `now` (+ `ms` milliseconds for a smooth
// second hand) into img.
void drawClock(gfx::Image& img, const std::tm& now, int ms) {
    gfx::Canvas c(img);
    c.clear(gfx::hex(0x0a0a12));

    double cx = img.width() / 2.0, cy = img.height() / 2.0;
    double r = (img.width() < img.height() ? img.width() : img.height()) / 2.0 - 2;
    if (r < 10) return;  // too small to draw anything meaningful

    // Face: a soft radial shading made of concentric filled circles drawn
    // from the rim inwards, each a little darker than the one before.
    for (int i = static_cast<int>(r); i > 0; i -= 2)
        c.fillCircle(static_cast<int>(cx), static_cast<int>(cy), i,
                     gfx::lerp(gfx::hex(0x303848), gfx::hex(0x141820), i / r));
    c.circleAA(cx, cy, r, gfx::hex(0xa0a8b8));
    c.circleAA(cx, cy, r - 1, gfx::hex(0x606878));

    // 60 ticks; every fifth is longer, thicker and brighter.
    for (int i = 0; i < 60; ++i) {
        bool hour = i % 5 == 0;
        double x0, y0, x1, y1;
        polar(cx, cy, i / 60.0, r * (hour ? 0.84 : 0.90), x0, y0);
        polar(cx, cy, i / 60.0, r * 0.95, x1, y1);
        if (hour) c.thickLine(x0, y0, x1, y1, r > 40 ? 2 : 1, gfx::hex(0xe0e0e0));
        else c.lineAA(x0, y0, x1, y1, gfx::hex(0x707888));
    }

    // Numbers 1..12, centred on their position (only when there is room).
    if (r > 28) {
        gfx::Font font = r > 50 ? gfx::Font::Font5x7 : gfx::Font::Font3x5;
        for (int h = 1; h <= 12; ++h) {
            double x, y;
            polar(cx, cy, h / 12.0, r * 0.70, x, y);
            char label[4];
            std::snprintf(label, sizeof(label), "%d", h);
            c.text(gfx::rect(static_cast<int>(x) - 8, static_cast<int>(y) - 5, 17, 11), label, gfx::hex(0xc8d0e0),
                   gfx::Align::Center, font);
        }
    }

    // Date under the centre.
    char date[16];
    std::strftime(date, sizeof(date), "%a %d", &now);
    if (r > 40)
        c.text(gfx::rect(static_cast<int>(cx) - 30, static_cast<int>(cy + r * 0.32), 60, 9), date,
               gfx::hex(0xffb000), gfx::Align::Center, gfx::Font::Font3x5);

    // Hands: the fraction of a turn includes the smaller units, so the hour
    // hand moves continuously and the second hand sweeps.
    double seconds = now.tm_sec + ms / 1000.0;
    double minutes = now.tm_min + seconds / 60.0;
    double hours = (now.tm_hour % 12) + minutes / 60.0;
    double x, y;
    polar(cx, cy, hours / 12.0, r * 0.50, x, y);
    c.thickLine(cx, cy, x, y, r > 40 ? 4 : 2, gfx::hex(0xe8e8f0));
    polar(cx, cy, minutes / 60.0, r * 0.78, x, y);
    c.thickLine(cx, cy, x, y, r > 40 ? 3 : 2, gfx::hex(0xe8e8f0));
    double tx, ty;
    polar(cx, cy, seconds / 60.0 + 0.5, r * 0.15, tx, ty);  // short tail on the other side
    polar(cx, cy, seconds / 60.0, r * 0.88, x, y);
    c.lineAA(tx, ty, x, y, gfx::hex(0xff4040));
    c.fillCircle(static_cast<int>(cx), static_cast<int>(cy), r > 40 ? 3 : 2, gfx::hex(0xff4040));
}

// The current local time, with milliseconds.
std::tm localNow(int& ms) {
    std::chrono::system_clock::time_point now = std::chrono::system_clock::now();
    std::time_t seconds = std::chrono::system_clock::to_time_t(now);
    ms = static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count() % 1000);
    std::tm local = *std::localtime(&seconds);
    return local;
}

}  // namespace

int main() {
    namespace term = gfx::terminal;
    int ms;

    // Not a terminal (pipe / file): print one picture and stop.
    if (!term::isTerminal()) {
        gfx::Image img(96, 96);
        std::tm now = localNow(ms);
        drawClock(img, now, ms);
        std::cout << gfx::render(img);
        return 0;
    }

    term::Session session;
    gfx::Screen screen;
    gfx::Image frame;
    std::string out;
    for (;;) {
        if (term::Session::resized()) {
            session.write("\x1b[0m\x1b[2J");
            screen.invalidate();
        }
        term::Size size = term::size();
        frame.resize(size.columns, size.rows * 2);
        std::tm now = localNow(ms);
        drawClock(frame, now, ms);
        out.clear();
        screen.draw(frame, out);  // usually only the second hand's cells change
        session.write(out);

        int key = session.readKey(100);  // ~10 frames per second is plenty for a clock
        if (term::Session::interrupted() || key == 'q' || key == term::KeyEscape) break;
    }
    return 0;
}
