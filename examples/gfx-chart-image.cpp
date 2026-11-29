// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   examples/gfx-chart-image.cpp
//
//  What this file does
//  -------------------
//  Draws a complete chart - title, grid, axis labels, bars, a smoothed line
//  with point markers and a legend - into a 640 x 400 gfx::Image, saves it
//  as a PNG file and prints a small preview in the terminal.
//
//      make examples && ./bin/example-gfx-chart-image            (writes chart.png)
//      ./bin/example-gfx-chart-image report.png
//
//  What to learn here
//  ------------------
//  A picture does not have to be for the terminal: the same Canvas calls
//  produce a report image (gfx::savePng, png.h, no zlib needed).  How to map
//  data values to pixels (a "scale" function), and how render() downsizes a
//  big picture for a preview (Options::columns, box filter).  For live
//  charts inside a terminal interface, see the widgets in charts.h instead.
// ============================================================================
#include <cmath>
#include <cstdio>
#include <iostream>
#include <string>
#include <vector>

#include "graphicx/canvas.h"
#include "graphicx/png.h"

namespace {

// Plot area and value range: everything else is computed from these.
struct Plot {
    gfx::Rect area;   // pixels
    double minValue;  // value at the bottom edge
    double maxValue;  // value at the top edge
    int count;        // number of categories (months)

    // Value -> y pixel (bigger value = higher = smaller y).
    double y(double value) const {
        return area.bottom() - 1 - (value - minValue) / (maxValue - minValue) * (area.height - 1);
    }
    // Category i -> x pixel of its centre.
    double x(int i) const { return area.x + (i + 0.5) * area.width / count; }
};

}  // namespace

int main(int argc, char** argv) {
    const char* path = argc > 1 ? argv[1] : "chart.png";

    // ---- the data: monthly sales (bars) and customer rating (line, 0..100)
    const char* months[12] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
    const double sales[12] = {42, 48, 55, 51, 63, 72, 80, 77, 69, 74, 88, 95};
    const double rating[12] = {61, 64, 60, 66, 71, 70, 76, 81, 79, 84, 86, 90};

    // ---- canvas and colors
    gfx::Image img(640, 400);
    gfx::Canvas c(img);
    const gfx::Rgb bg = gfx::hex(0x12141c), grid = gfx::hex(0x2a2e3c), label = gfx::hex(0x9aa0b4);
    const gfx::Rgb barTop = gfx::hex(0x4aa8ff), barBottom = gfx::hex(0x1c4a80), line = gfx::hex(0xffb000);
    c.clear(bg);

    // ---- title (Font5x7 at scale 2 = 10 x 14 pixel letters)
    c.text(gfx::rect(0, 12, img.width(), 16), "SALES AND RATING 2026", gfx::hex(0xffffff), gfx::Align::Center,
           gfx::Font::Font5x7, 2);

    Plot plot;
    plot.area = gfx::rect(64, 50, 540, 290);
    plot.minValue = 0;
    plot.maxValue = 100;
    plot.count = 12;

    // ---- horizontal grid lines every 20 units, with labels on the left
    for (int v = 0; v <= 100; v += 20) {
        int y = static_cast<int>(plot.y(v));
        if (v == 0) c.hline(plot.area.x, plot.area.right() - 1, y, label);  // the axis itself
        else c.dashedLine(plot.area.x, y, plot.area.right() - 1, y, grid, 6, 4);
        char text[8];
        std::snprintf(text, sizeof(text), "%d", v);
        c.text(gfx::rect(10, y - 6, plot.area.x - 18, 12), text, label, gfx::Align::Right, gfx::Font::Font5x7, 1);
    }

    // ---- bars: a vertical gradient each, from dark (bottom) to light (top)
    const int barWidth = plot.area.width / plot.count - 14;
    for (int i = 0; i < plot.count; ++i) {
        int top = static_cast<int>(plot.y(sales[i]));
        int bottom = static_cast<int>(plot.y(0));
        gfx::Rect bar = gfx::rect(static_cast<int>(plot.x(i)) - barWidth / 2, top, barWidth, bottom - top);
        c.gradient(bar, barTop, barBottom, true);  // vertical: top = first color
        c.hline(bar.x, bar.right() - 1, top, gfx::hex(0xa0d0ff));  // highlight on the top edge
        // Month under the axis, value above the bar.
        c.text(gfx::rect(bar.x - 6, plot.area.bottom() + 6, barWidth + 12, 10), months[i], label, gfx::Align::Center);
        char value[8];
        std::snprintf(value, sizeof(value), "%.0f", sales[i]);
        c.text(gfx::rect(bar.x - 6, top - 12, barWidth + 12, 10), value, gfx::hex(0xd0e4ff), gfx::Align::Center,
               gfx::Font::Font3x5, 1);
    }

    // ---- the rating line: anti-aliased, 2 pixels thick, with round markers
    for (int i = 0; i + 1 < plot.count; ++i)
        c.thickLine(plot.x(i), plot.y(rating[i]), plot.x(i + 1), plot.y(rating[i + 1]), 2.5, line);
    for (int i = 0; i < plot.count; ++i) {
        int x = static_cast<int>(std::lround(plot.x(i))), y = static_cast<int>(std::lround(plot.y(rating[i])));
        c.fillCircle(x, y, 5, line);
        c.fillCircle(x, y, 2, bg);  // hollow centre
    }

    // ---- legend in the top-left corner of the plot, on a translucent box
    gfx::Rect legend = gfx::rect(plot.area.x + 10, plot.area.y + 4, 150, 36);
    c.fillRect(legend, gfx::hex(0x000000), 0.5);  // 50% black over whatever is there
    c.roundRect(legend, 4, grid);
    c.gradient(gfx::rect(legend.x + 8, legend.y + 8, 14, 8), barTop, barBottom, true);
    c.text(legend.x + 30, legend.y + 9, "Sales (units)", gfx::hex(0xffffff));
    c.thickLine(legend.x + 8, legend.y + 26, legend.x + 22, legend.y + 26, 2.5, line);
    c.text(legend.x + 30, legend.y + 23, "Rating (%)", gfx::hex(0xffffff));

    // ---- save the full-size picture...
    std::string error;
    if (!gfx::savePng(path, img, error)) {
        std::cerr << "error: " << error << "\n";
        return 1;
    }
    std::cout << "saved " << path << " (" << img.width() << " x " << img.height() << ")\n";

    // ---- ...and show a preview 80 characters wide.  The Box filter
    //      averages the 8 x 8 pixels behind each half cell, so thin lines
    //      fade instead of vanishing.
    gfx::Options preview;
    preview.columns = 80;  // rows follow from the aspect ratio
    std::cout << gfx::render(img, preview);
    return 0;
}
