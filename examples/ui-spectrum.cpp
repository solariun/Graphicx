// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   examples/ui-spectrum.cpp
//
//  What this file does
//  -------------------
//  A pretend software-defined radio: a live spectrum (Plot) over a
//  waterfall, a signal level meter and a big frequency readout, all from a
//  simulated band of stations.  Tune with the mouse: click or drag on the
//  spectrum or the waterfall, the wheel steps 100 Hz.  The filter passband
//  is drawn as a shaded band, the tuned frequency as a marker.
//
//      ./bin/example-ui-spectrum
//
//  Keys: ←/→ tune 1 kHz (Shift: 10 kHz), [ / ] narrow / widen the filter,
//  m cycles the mode, p pauses, s saves a PNG of the screen, q / Esc /
//  Ctrl+C quit.  The toolbar has the same commands to click.
//
//  How it fits in
//  --------------
//  Plot::onMouse gives the x value (here a frequency) under the mouse;
//  Waterfall::onMouse a fraction 0..1 of its width.  The simulation runs in
//  run()'s tick, once per frame (30 fps); the waterfall keeps its own
//  picture, so only one new row per frame is pushed.  Actions give every
//  key a toolbar button too.
// ============================================================================
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <random>
#include <string>
#include <vector>

#include <graphicx/tui.h>

using namespace gfx::ui;
namespace key = gfx::terminal;

static std::string fmt(const char* format, double v) {
    char b[48];
    std::snprintf(b, sizeof(b), format, v);
    return b;
}

int main() {
    App app(gfx::theme("amber"));

    // The band: 7.000 .. 7.200 MHz, in kHz.
    const double lowKHz = 7000, highKHz = 7200;
    const int bins = 800;
    double tuned = 7074;     // kHz
    double width = 2.7;      // filter width, kHz
    int mode = 0;
    const char* modes[] = {"USB", "LSB", "CW", "AM"};
    bool paused = false;

    // ---- widgets
    BigText freq;
    Label modeLabel;
    modeLabel.setAttrs(Bold);
    LevelMeter level;
    level.setChannels({"S"}).setRange(-120, -20).setZones(-73, -40);
    level.setScale({{-121, "1"}, {-109, "3"}, {-97, "5"}, {-85, "7"}, {-73, "9"}, {-53, "+20"}, {-33, "+40"}});

    Plot spectrum;
    spectrum.setXRange(lowKHz, highKHz).setYRange(-130, -30);
    spectrum.maxDecimation = true;  // narrow peaks survive when there are more bins than dots
    spectrum.formatX = [](double v) { return fmt("%.0f", v); };
    spectrum.formatY = [](double v) { return fmt("%.0f", v); };
    Plot::Series line = {std::vector<double>(bins, -130.0), gfx::rgb(0, 0, 0), true, false};
    spectrum.series.push_back(line);

    Waterfall waterfall;
    waterfall.low = -125;
    waterfall.high = -50;

    Toolbar toolbar;
    StatusBar status;

    // ---- tuning from anywhere
    auto tune = [&](double kHz) { tuned = std::max(lowKHz, std::min(highKHz, kHz)); };
    spectrum.onMouse = [&](double x, double, const Event& e) {
        if (e.button == key::MouseButton::WheelUp) tune(tuned + 0.1);
        else if (e.button == key::MouseButton::WheelDown) tune(tuned - 0.1);
        else if (e.action == key::MouseAction::Press || e.action == key::MouseAction::Drag) tune(x);
    };
    waterfall.onMouse = [&](double f, const Event& e) {
        if (e.action == key::MouseAction::Press || e.action == key::MouseAction::Drag) tune(lowKHz + f * (highKHz - lowKHz));
    };

    // ---- commands: keys and toolbar buttons from one list
    Actions& acts = app.actions();
    acts.add("down", "◀ 1k", [&]() { tune(tuned - 1); }).key(key::KeyLeft);
    acts.add("up", "1k ▶", [&]() { tune(tuned + 1); }).key(key::KeyRight);
    acts.add("down10", "◀◀ 10k", [&]() { tune(tuned - 10); }).shiftKey(key::KeyLeft);
    acts.add("up10", "10k ▶▶", [&]() { tune(tuned + 10); }).shiftKey(key::KeyRight);
    acts.add("narrow", "Narrow", [&]() { width = std::max(0.3, width - 0.3); }).key('[');
    acts.add("widen", "Widen", [&]() { width = std::min(9.0, width + 0.3); }).key(']');
    acts.add("mode", "Mode", [&]() { mode = (mode + 1) % 4; }).key('m').label([&]() { return std::string("Mode ") + modes[mode]; });
    acts.add("pause", "Pause", [&]() { paused = !paused; }).key('p').checked([&]() { return paused; });
    acts.add("save", "Save PNG", [&]() {
        std::string error;
        if (saveScreenshot(app, "ui-spectrum.png", error)) app.notify("saved ui-spectrum.png", 3, Tone::Good);
        else app.notify(error, 4, Tone::Bad);
    }).key('s');
    acts.add("quit", "Quit", [&]() { app.quit(); }).key('q').key(key::KeyEscape);
    toolbar.action("down10").action("down").action("up").action("up10").action("narrow").action("widen")
        .action("mode").action("pause").action("save").action("quit");
    app.clearFocus();  // arrows go to the actions, not to a widget
    app.autoFocus = false;

    Panel specBox("Spectrum  (click / drag to tune, wheel 100 Hz)"), wfBox("Waterfall");
    // A Layout is a handle: keep this one to change its padding later, so
    // the waterfall lines up with the plot area (inside the plot's axes).
    Layout wfNode = Layout(waterfall);
    app.setLayout(column()
                      .add(toolbar, fit())
                      .add(row().padding(0, 1, 0, 1).gap(3).add(freq, fit()).add(column().add(modeLabel, fixed(1)).add(level, fit()), flex()),
                           fixed(3))
                      .add(framed(specBox, spectrum), flex(2))
                      .add(framed(wfBox, wfNode), flex(3))
                      .add(status, fixed(1)));

    // ---- the simulated band: a few stations, some drifting, some keyed.
    std::mt19937 rng(11);
    std::normal_distribution<double> gauss(0, 1);
    std::vector<float> row(bins);
    double t = 0;
    struct Station {
        double kHz, db, widthKHz, drift, keying;
    };
    const Station stations[] = {{7010.3, -75, 0.15, 0, 3.1}, {7030, -82, 0.1, 0, 5.3}, {7074, -70, 2.6, 0, 0},
                                {7090.5, -60, 2.7, 0.01, 0}, {7125, -88, 6, 0, 0},   {7160, -66, 2.8, -0.02, 0},
                                {7185.2, -95, 0.4, 0.05, 0}};

    app.run(30, [&]() {
        if (!paused) {
            t += 1.0 / 30;
            for (int i = 0; i < bins; ++i) {
                double f = lowKHz + (highKHz - lowKHz) * i / bins;
                double p = std::pow(10, (-118 + 3 * gauss(rng)) / 10);  // the noise floor, in power
                for (size_t s = 0; s < sizeof(stations) / sizeof(stations[0]); ++s) {
                    const Station& st = stations[s];
                    if (st.keying > 0 && std::sin(t * st.keying) < 0) continue;  // a CW station keying
                    double c = st.kHz + st.drift * t * 30;
                    double d = (f - c) / (st.widthKHz / 2);
                    if (std::fabs(d) < 1.5) p += std::pow(10, (st.db + 2 * gauss(rng) - 6 * d * d) / 10);
                }
                row[static_cast<size_t>(i)] = static_cast<float>(10 * std::log10(p));
            }
            spectrum.series[0].y.assign(row.begin(), row.end());
            waterfall.addRow(row);
        }

        // The passband: USB above the carrier, LSB below, CW / AM around it.
        double lo = tuned, hi = tuned + width;
        if (mode == 1) lo = tuned - width, hi = tuned;
        if (mode >= 2) lo = tuned - width / 2, hi = tuned + width / 2;
        const gfx::Theme& th = app.theme();
        spectrum.bands.clear();
        Plot::BandArea band = {lo, hi, gfx::lerp(th.background, th.accent, 0.25)};
        spectrum.bands.push_back(band);
        spectrum.markers.clear();
        Plot::Marker m = {tuned, th.accent, fmt("%.1f", tuned)};
        spectrum.markers.push_back(m);
        waterfall.markers.clear();
        Plot::Marker wm = {(tuned - lowKHz) / (highKHz - lowKHz), th.accent, ""};
        waterfall.markers.push_back(wm);

        // Line the waterfall up under the plot area (it moves when the axis
        // labels change width).  Takes effect when the layout is applied,
        // right after this tick.
        gfx::Rect area = spectrum.plotArea();
        wfNode.padding(0, std::max(0, spectrum.bounds.width - area.right()), 0, area.x);

        // The level: the strongest bin in the passband.
        double strongest = -130;
        for (int i = 0; i < bins; ++i) {
            double f = lowKHz + (highKHz - lowKHz) * i / bins;
            if (f >= lo && f <= hi) strongest = std::max(strongest, static_cast<double>(row[static_cast<size_t>(i)]));
        }
        level.set(0, strongest, fmt("%.0f dBm", strongest));

        freq.setText(fmt("%.3f", tuned / 1000.0));
        modeLabel.setText(std::string(modes[mode]) + fmt("  filter %.1f kHz", width));
        status.clear();
        status.addLeft(paused ? "PAUSED" : "RX", th.accentText, paused ? th.warn : th.good);
        status.addRight("←/→ tune  Shift 10k  [ ] filter  m mode  s save  q quit");
    });
    return 0;
}
