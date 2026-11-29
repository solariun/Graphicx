// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   examples/gfx-gauge-canvas.cpp
//
//  What this file does
//  -------------------
//  Draws dial gauges (like a car's speedometer) with gfx::Canvas: a colored
//  270-degree band, major and minor ticks with numbers, a needle, a hub and
//  the value as text.  Prints three gauges side by side; give your own
//  values (0-100) on the command line.  The gauges are drawn as large as
//  the terminal width allows.
//
//      make examples && ./bin/example-gfx-gauge-canvas
//      ./bin/example-gfx-gauge-canvas 12 50 97
//
//  What to learn here
//  ------------------
//  Canvas angles: degrees, 0 = 3 o'clock, counter-clockwise (like maths,
//  with y pointing up).  A gauge from 225 deg (bottom-left) to -45 deg
//  (bottom-right) maps value v (0..1) to angle 225 - 270 v.  A thick colored
//  band = many thin pie() slices, then a filled circle to hollow it out.
//  One drawGauge() function, any size: everything scales with the radius.
// ============================================================================
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iostream>

#include "graphicx/canvas.h"
#include "graphicx/terminal.h"  // only for the terminal width

namespace {

const double kPi = 3.14159265358979323846;

// Point at `angleDeg` (Canvas convention) and `radius` from (cx, cy).
void at(double cx, double cy, double angleDeg, double radius, double& x, double& y) {
    double a = angleDeg * kPi / 180;
    x = cx + radius * std::cos(a);
    y = cy - radius * std::sin(a);  // minus: screen y grows downwards
}

// A gauge in `box` showing `value` (0..100) with a title.
void drawGauge(gfx::Canvas& c, const gfx::Rect& box, double value, const char* title) {
    const gfx::Rgb face = gfx::hex(0x16181f);
    // Title on top (8 pixels), the dial below it.
    c.text(gfx::rect(box.x, box.y + 1, box.width, 7), title, gfx::hex(0xffb000), gfx::Align::Center,
           gfx::Font::Font3x5);
    int room = box.width < box.height - 10 ? box.width : box.height - 10;
    double r = room * 0.47;
    double cx = box.x + box.width / 2.0, cy = box.y + 9 + room / 2.0;
    double v = value < 0 ? 0 : value > 100 ? 1 : value / 100;

    // Face and rim.
    c.fillCircle(static_cast<int>(cx), static_cast<int>(cy), static_cast<int>(r) + 2, gfx::hex(0x3a3e4a));
    c.fillCircle(static_cast<int>(cx), static_cast<int>(cy), static_cast<int>(r), face);

    // Band: 54 slices of 5 degrees from green (low) through yellow to red
    // (high), dimmed beyond the current value.
    const double band = r * 0.14;
    for (int i = 0; i < 54; ++i) {
        double t = i / 53.0;
        double a0 = 225 - 270 * (i + 1) / 54.0, a1 = 225 - 270 * i / 54.0;  // pie() goes from a0 to a1 ccw
        gfx::Rgb color = t < 0.5 ? gfx::lerp(gfx::hex(0x30d060), gfx::hex(0xffd000), t * 2)
                                 : gfx::lerp(gfx::hex(0xffd000), gfx::hex(0xff3030), (t - 0.5) * 2);
        if (t > v) color = gfx::scale(color, 0.25);  // the part not reached yet: dark
        c.pie(cx, cy, r * 0.92, a0, a1, color);
    }
    c.fillCircle(static_cast<int>(cx), static_cast<int>(cy), static_cast<int>(r * 0.92 - band), face);  // hollow it

    // Ticks every 10 (long, with the number) and every 5 (short).
    for (int i = 0; i <= 20; ++i) {
        double a = 225 - 270 * i / 20.0;
        bool major = i % 2 == 0;
        double x0, y0, x1, y1;
        at(cx, cy, a, r * 0.92 - band - 1, x0, y0);
        at(cx, cy, a, r * 0.92 - band - (major ? r * 0.12 : r * 0.06), x1, y1);
        c.lineAA(x0, y0, x1, y1, major ? gfx::hex(0xe0e0e0) : gfx::hex(0x808890));
        if (major && r > 20 && i % 4 == 0) {  // numbers only every 20, when big enough
            double tx, ty;
            at(cx, cy, a, r * 0.52, tx, ty);
            char label[4];
            std::snprintf(label, sizeof(label), "%d", i * 5);
            c.text(gfx::rect(static_cast<int>(tx) - 8, static_cast<int>(ty) - 4, 16, 8), label, gfx::hex(0xa0a8b8),
                   gfx::Align::Center, gfx::Font::Font3x5);
        }
    }

    // Needle: a thick line from a short tail to the tip, then the hub.
    double needle = 225 - 270 * v, tipX, tipY, tailX, tailY;
    at(cx, cy, needle, r * 0.80, tipX, tipY);
    at(cx, cy, needle + 180, r * 0.12, tailX, tailY);
    c.thickLine(tailX, tailY, tipX, tipY, r > 20 ? 2.5 : 1.5, gfx::hex(0xff5040));
    c.fillCircle(static_cast<int>(cx), static_cast<int>(cy), static_cast<int>(r * 0.08) + 1, gfx::hex(0xd0d0d8));

    // The value in the open bottom of the dial.
    char text[16];
    std::snprintf(text, sizeof(text), "%.0f", value);
    int scale = r > 24 ? 2 : 1;
    c.text(gfx::rect(box.x, static_cast<int>(cy + r * 0.35), box.width, 7 * scale + 2), text, gfx::hex(0xffffff),
           gfx::Align::Center, gfx::Font::Font5x7, scale);
}

}  // namespace

int main(int argc, char** argv) {
    double values[3] = {23, 61, 92};
    for (int i = 0; i < 3 && i + 1 < argc; ++i) values[i] = std::atof(argv[i + 1]);
    const char* titles[3] = {"CPU %", "MEMORY %", "TEMP C"};

    // Draw at the size it will be shown: one pixel per character column
    // (render's default), so nothing is scaled and every line stays crisp.
    // Gauges are at least 40 pixels wide; as many per row as fit the
    // terminal (80 columns when piped: 2 per row).
    int columns = gfx::terminal::size().columns;
    int perRow = columns / 40;
    if (perRow < 1) perRow = 1;
    if (perRow > 3) perRow = 3;
    int w = columns / perRow;
    if (w > 64) w = 64;
    int h = w + 10;  // the dial plus the title strip
    int rowsOfGauges = (3 + perRow - 1) / perRow;

    gfx::Image img(w * perRow, h * rowsOfGauges);
    gfx::Canvas c(img);
    c.clear(gfx::hex(0x000000));
    for (int i = 0; i < 3; ++i)
        drawGauge(c, gfx::rect((i % perRow) * w, (i / perRow) * h, w, h), values[i], titles[i]);
    std::cout << gfx::render(img);  // img.width() columns, img.height() / 2 lines
    return 0;
}
