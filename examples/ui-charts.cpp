// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   examples/ui-charts.cpp
//
//  What this file does
//  -------------------
//  The chart widgets side by side, with static data so you can read the
//  code next to the picture:
//
//    Plot      two series (one filled), a shaded band, labelled markers,
//              custom axis labels; click on it to move the cursor marker
//    BarChart  labelled bars
//    Heatmap   a matrix with row / column labels and a colour scale; hover
//              or click a cell to read its value
//    Gauge     four styles: needle with zones, filled arc, a "low is bad"
//              battery (reversed zones) and a full-circle dial with ticks
//
//      ./bin/example-ui-charts
//
//  Keys: c changes the heatmap's colormap, q / Esc / Ctrl+C quit.
//
//  How it fits in
//  --------------
//  Plot, BarChart and Sparkline are in widgets.h; Heatmap and Gauge in
//  charts.h.  All draw with the theme's colours unless told otherwise
//  (Series::useColor, Heatmap::setColormap, Gauge::setColor).  To get them
//  as pictures see ui-screenshot.cpp (export.h).
// ============================================================================
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include <graphicx/tui.h>

using namespace gfx::ui;

static std::string fmt(const char* format, double v) {
    char b[32];
    std::snprintf(b, sizeof(b), format, v);
    return b;
}

int main() {
    App app(gfx::theme("cyan"));
    StatusBar status;

    // ---- Plot: x from 0 to 10, y fixed from -1.5 to 1.5.
    Plot plot;
    plot.setXRange(0, 10).setYRange(-1.5, 1.5);
    plot.formatX = [](double v) { return fmt("%.0f s", v); };
    plot.formatY = [](double v) { return fmt("%+.1f", v); };
    // A Series is {values, colour, fill, useColor}.  Series are drawn in
    // order, so the filled one goes first and the line on top of it.
    Plot::Series envelope = {std::vector<double>(), gfx::hex(0x305878), true, true};  // filled, own colour
    Plot::Series wave = {std::vector<double>(), gfx::rgb(0, 0, 0), false, false};      // the theme's accent
    for (int i = 0; i <= 400; ++i) {
        double x = i / 40.0;
        wave.y.push_back(std::sin(x * 3) * std::exp(-x / 6));
        envelope.y.push_back(std::exp(-x / 6));
    }
    plot.series.push_back(envelope);
    plot.series.push_back(wave);
    Plot::BandArea window = {2.0, 4.0, gfx::hex(0x203040)};  // shaded from x=2 to x=4
    plot.bands.push_back(window);
    Plot::Marker start = {2.0, gfx::hex(0x80ff80), "start"};
    Plot::Marker cursor = {7.0, gfx::hex(0xff8040), "cursor"};
    plot.markers.push_back(start);
    plot.markers.push_back(cursor);
    // Clicks and drags give the x (and y) value under the mouse.
    plot.onMouse = [&](double x, double y, const Event& e) {
        if (e.button == gfx::terminal::MouseButton::Left || e.action == gfx::terminal::MouseAction::Drag) {
            plot.markers[1].x = x;
            app.notify("cursor at x = " + fmt("%.2f", x) + ", y = " + fmt("%+.2f", y), 2);
        }
    };

    // ---- BarChart: label + value per bar.
    BarChart bars;
    const char* months[] = {"J", "F", "M", "A", "M", "J", "J", "A", "S", "O", "N", "D"};
    for (int i = 0; i < 12; ++i) {
        BarChart::Bar b = {months[i], 20 + 15 * std::sin(i / 2.0) + i * 3};
        bars.bars.push_back(b);
    }
    bars.barWidth = 3;
    bars.gap = 1;

    // ---- Heatmap: 12 x 8 values with labels and a scale.
    Heatmap heat;
    std::vector<double> values;
    for (int r = 0; r < 8; ++r)
        for (int c = 0; c < 12; ++c) values.push_back(std::sin(c / 3.0) * std::cos(r / 2.5) * 50 + 50);
    heat.setData(12, 8, values)
        .setRowLabels({"r0", "r1", "r2", "r3", "r4", "r5", "r6", "r7"})
        .setColumnLabels({"0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11"})
        .setRange(0, 100)
        .setShowScale()
        .setColormap(gfx::Colormap::Viridis);
    std::string hover = "-";
    heat.onHover = [&](int c, int r) { hover = c < 0 ? "-" : fmt("%.1f", heat.value(c, r)); };
    heat.onClick = [&](int c, int r) { app.notify("cell " + std::to_string(c) + "," + std::to_string(r) + " = " + fmt("%.1f", heat.value(c, r))); };
    std::vector<gfx::Colormap> maps = gfx::allColormaps();
    size_t mapIndex = 3;  // Viridis

    // ---- Gauges.
    Gauge needle, arc, battery, dial;
    needle.setRange(0, 100).setZones(60, 85).setValue(72).setLabel("Needle").setUnits("%");
    arc.setRange(0, 100).setZones(60, 85).setValue(45).setLabel("Arc").setUnits("%").setStyle(Gauge::Style::Arc);
    battery.setRange(0, 100).setZones(30, 15).setReversed().setValue(22).setLabel("Battery").setUnits("%")
        .setStyle(Gauge::Style::Arc);
    dial.setRange(0, 8000).setValue(3200).setLabel("RPM").setSweep(300).setTicks(8).setColor(gfx::hex(0xff60a0))
        .setFormat([](double v) { return fmt("%.0f", v); });
    // A gauge you can type into: click its value (or Tab to it and press
    // Enter), type, Enter.  Only whole RPM from 0 to 8000 are taken; a
    // refused value turns red with the reason.
    dial.setEditable().setValidator([](double v) { return v == static_cast<long>(v) ? std::string() : std::string("whole RPM only"); });
    dial.setOnChange([&](double v) { app.notify("RPM set to " + fmt("%.0f", v), 2); });

    Panel plotBox("Plot: series, band, markers (click it)"), barBox("BarChart"), heatBox("Heatmap (hover / click)"),
        gaugeBox("Gauges");

    app.actions().add("map", "Colormap", [&]() {
        mapIndex = (mapIndex + 1) % maps.size();
        heat.setColormap(maps[mapIndex]);
        app.notify(std::string("colormap ") + gfx::colormapName(maps[mapIndex]), 2);
    }).key('c');
    app.actions().add("quit", "Quit", [&]() { app.quit(); }).key('q').key(gfx::terminal::KeyEscape);

    app.setLayout(column()
                      .add(row()
                               .gap(1)
                               .add(framed(plotBox, Layout(plot).padding(0, 1, 0, 1)), flex(3))
                               .add(framed(barBox, Layout(bars).padding(0, 1, 0, 1)), flex(2)),
                           flex())
                      .add(row()
                               .gap(1)
                               .add(framed(heatBox, Layout(heat).padding(0, 1, 0, 1)), flex(2))
                               .add(framed(gaugeBox, grid(2).padding(0, 1, 0, 1).add(needle).add(arc).add(battery).add(dial)), flex(3)),
                           flex())
                      .add(status, fixed(1)));

    app.run(30, [&]() {
        status.clear();
        status.addRight("hover " + hover + "   c colormap   q quit");
    });
    return 0;
}
