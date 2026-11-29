// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   examples/ui-dashboard.cpp
//
//  What this file does
//  -------------------
//  A system-monitor style dashboard fed by timers (App::every): three
//  Gauges (CPU, memory, temperature), a LevelMeter per core, a Sparkline of
//  the load, a Plot of network traffic with two series, a Heatmap of the
//  last hours' activity, and a KeyValue with details whose colours follow
//  the values.  The numbers are simulated; replace the update functions
//  with real readings.
//
//      ./bin/example-ui-dashboard [theme]      e.g. cyan, vfd, light
//
//  Keys: space pauses, t changes the theme, q / Esc / Ctrl+C quit.
//
//  How it fits in
//  --------------
//  Widgets keep their own values; timers change them and the App draws the
//  newest state every frame.  Different timers can run at different rates
//  (fast meters, slow heatmap) without any threads.
// ============================================================================
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <random>
#include <string>
#include <vector>

#include <graphicx/tui.h>

using namespace gfx::ui;

static std::string fmt(const char* format, double v) {
    char b[32];
    std::snprintf(b, sizeof(b), format, v);
    return b;
}

int main(int argc, char** argv) {
    std::vector<std::string> themes = gfx::themeNames();
    size_t themeIndex = 0;
    for (size_t i = 0; argc > 1 && i < themes.size(); ++i)
        if (themes[i] == argv[1]) themeIndex = i;
    App app(gfx::theme(themes[themeIndex]));

    std::mt19937 rng(1);
    std::uniform_real_distribution<double> noise(-1, 1);
    bool paused = false;
    double t = 0;  // simulated time, seconds

    // ---- gauges: range, zones (warn, bad), label, units.
    Gauge cpu, mem, temp;
    cpu.setRange(0, 100).setZones(70, 90).setLabel("CPU").setUnits("%");
    mem.setRange(0, 16).setZones(12, 14.5).setLabel("Memory").setUnits(" GB").setStyle(Gauge::Style::Arc);
    mem.setFormat([](double v) { return fmt("%.1f", v); });
    temp.setRange(20, 100).setZones(70, 85).setLabel("Temp").setUnits(" C").setTicks(8);
    cpu.setFormat([](double v) { return fmt("%.0f", v); });
    temp.setFormat([](double v) { return fmt("%.0f", v); });

    // ---- one level meter row per core, 0..100 %.
    LevelMeter cores;
    cores.setChannels({"core 0", "core 1", "core 2", "core 3"}).setRange(0, 100).setZones(70, 90).setScaleEvery(25);

    Sparkline load;  // recent total load, newest at the right

    // ---- network: two series on one plot.
    Plot net;
    net.setYRange(0, 120).setXRange(-60, 0);
    net.formatX = [](double v) { return fmt("%.0fs", v); };
    net.formatY = [](double v) { return fmt("%.0f", v); };
    // A Series is {values, colour, fill, useColor}; start with a minute of history.
    Plot::Series rx = {std::vector<double>(), gfx::hex(0x40c0ff), true, true};
    Plot::Series tx = {std::vector<double>(), gfx::hex(0xffa040), false, true};
    for (int i = 0; i < 120; ++i) {
        rx.y.push_back(std::max(0.0, 60 + 40 * std::sin((i - 120) / 10.0) + 10 * noise(rng)));
        tx.y.push_back(std::max(0.0, 20 + 10 * std::sin((i - 120) / 6.0) + 10 * noise(rng)));
    }
    net.series.push_back(rx);
    net.series.push_back(tx);

    // ---- heatmap: 24 hours x 7 days of made-up activity.
    Heatmap activity;
    std::vector<double> cells;
    for (int d = 0; d < 7; ++d)
        for (int h = 0; h < 24; ++h) cells.push_back(std::max(0.0, std::sin((h - 6) / 24.0 * 6.283) * 60 + 40 + 15 * noise(rng)));
    activity.setData(24, 7, cells).setRowLabels({"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"}).setRange(0, 100);
    // One label per column: labels that would overlap the previous one are
    // skipped by the widget, so a narrow heatmap shows every 2nd or 3rd hour.
    std::vector<std::string> hours;
    for (int h = 0; h < 24; ++h) hours.push_back(std::to_string(h));
    activity.setColumnLabels(hours);
    activity.setShowScale();
    activity.onClick = [&](int c, int r) {
        app.notify("day " + std::to_string(r) + ", hour " + std::to_string(c) + ": " + fmt("%.0f", activity.value(c, r)));
    };

    KeyValue info;
    info.heading("Host").add("Name", "demo-server").add("Uptime", "-").heading("Health");

    // Frames around the parts.
    Panel gaugesBox("Now"), coresBox("Cores"), netBox("Network  rx (blue) / tx (orange) Mb/s"), heatBox("Activity"),
        infoBox("Details");
    StatusBar status;

    // ---- the timers.  Fast: gauges and meters, 10 times a second.
    app.every(0.1, [&]() {
        if (paused) return;
        t += 0.1;
        double c = 45 + 35 * std::sin(t / 7) + 8 * noise(rng);
        cpu.setValue(std::max(0.0, std::min(100.0, c)));
        mem.setValue(9 + 4 * std::sin(t / 20) + 0.2 * noise(rng));
        temp.setValue(50 + c / 3);
        for (size_t i = 0; i < 4; ++i) {
            double v = std::max(0.0, std::min(100.0, c + 20 * std::sin(t / 3 + i) + 5 * noise(rng)));
            cores.set(i, v, fmt("%3.0f%%", v));
        }
        load.push(c, 200);
    });
    // Every half second: the network plot scrolls left.
    app.every(0.5, [&]() {
        if (paused) return;
        for (size_t s = 0; s < 2; ++s) {
            std::vector<double>& y = net.series[s].y;
            y.erase(y.begin());
            double base = s == 0 ? 60 + 40 * std::sin(t / 5) : 20 + 10 * std::sin(t / 3);
            y.push_back(std::max(0.0, base + 10 * noise(rng)));
        }
    });
    // Every second: details, with tones that follow the values.
    app.every(1.0, [&]() {
        info.set("Uptime", fmt("%.0f s", t));
        info.set("CPU", fmt("%.0f %%", cpu.value), cpu.value > 90 ? Tone::Bad : cpu.value > 70 ? Tone::Warn : Tone::Good);
        info.set("Memory", fmt("%.1f GB", mem.value), mem.value > 12 ? Tone::Warn : Tone::Good);
        info.set("Temp", fmt("%.0f C", temp.value), temp.value > 85 ? Tone::Bad : temp.value > 70 ? Tone::Warn : Tone::Good);
    });
    // Every 3 s: one heatmap cell changes (a slow source).
    app.every(3.0, [&]() {
        if (!paused) activity.setValue(static_cast<int>(rng() % 24), static_cast<int>(rng() % 7), 50 + 50 * noise(rng));
    });

    app.actions().add("pause", "Pause", [&]() { paused = !paused; }).key(' ', "Space");
    app.actions().add("theme", "Theme", [&]() {
        themeIndex = (themeIndex + 1) % themes.size();
        app.setTheme(gfx::theme(themes[themeIndex]));
    }).key('t');
    app.actions().add("quit", "Quit", [&]() { app.quit(); }).key('q').key(gfx::terminal::KeyEscape);

    // ---- layout: gauges across the top, then two columns.
    app.setLayout(column()
                      .add(framed(gaugesBox, row().padding(0, 1, 0, 1).gap(2).add(cpu).add(mem).add(temp)), fixed(10))
                      .add(row()
                               .gap(1)
                               .add(column()
                                        .add(framed(coresBox, column().padding(0, 1, 0, 1).add(cores, fit()).add(load, fixed(2))),
                                             fixed(9))
                                        .add(framed(netBox, Layout(net).padding(0, 1, 0, 1)), flex()),
                                    flex(3))
                               .add(column()
                                        .add(framed(heatBox, Layout(activity).padding(0, 1, 0, 1)), fixed(9))
                                        .add(framed(infoBox, Layout(info).padding(0, 1, 0, 1)), flex()),
                                    flex(2)),
                           flex())
                      .add(status, fixed(1)));

    app.run(30, [&]() {
        status.clear();
        status.addLeft(paused ? "PAUSED" : "live", app.theme().accentText, paused ? app.theme().warn : app.theme().good);
        status.addRight("theme " + app.theme().name + "   space pause  t theme  q quit  click the heatmap");
    });
    return 0;
}
