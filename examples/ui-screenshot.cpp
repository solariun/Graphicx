// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   examples/ui-screenshot.cpp
//
//  What this file does
//  -------------------
//  Builds an interface (a spectrum Plot, a Waterfall, a Gauge, a KeyValue)
//  WITHOUT a terminal, draws it offscreen and saves three PNG files:
//
//    ui-screenshot-screen.png   "what you see": the whole screen, every
//                               character cell turned into 8 x 16 pixels
//                               (saveScreenshot)
//    ui-screenshot-gauge.png    one widget only, bigger cells
//                               (screenshotWidget + gfx::savePng)
//    ui-screenshot-report.png   a report made with ImageComposer: a
//                               caption, the plot and the waterfall drawn
//                               again at pixel resolution (crisp, not
//                               cell-sized), a text block and the gauge
//
//      ./bin/example-ui-screenshot [folder]       (default: the current one)
//
//  It runs anywhere (a build server, a cron job, ssh without a tty).  Use
//  the same calls in an interactive program from a key binding: the App's
//  last frame is always there to be saved.
//
//  How it fits in
//  --------------
//  App::setScreenSize fixes the screen size (no terminal asked), and
//  App::frame draws into the App's Surface; export.h turns the Surface
//  (or a Plot / Waterfall's data) into gfx::Image and PNG.
// ============================================================================
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <random>
#include <string>
#include <vector>

#include <graphicx/tui.h>

using namespace gfx::ui;

int main(int argc, char** argv) {
    std::string folder = argc > 1 ? std::string(argv[1]) + "/" : "";
    App app(gfx::theme("vfd"));

    // ---- some widgets with data: a made-up spectrum and its history.
    Plot spectrum;
    spectrum.setXRange(-24, 24).setYRange(-110, -20);
    spectrum.formatX = [](double v) {
        char b[16];
        std::snprintf(b, sizeof(b), "%+.0fk", v);
        return std::string(b);
    };
    Plot::Series s = {std::vector<double>(), gfx::rgb(0, 0, 0), true, false};
    spectrum.series.push_back(s);
    Plot::Marker tuned = {3.5, gfx::hex(0xff6040), "14.074"};
    spectrum.markers.push_back(tuned);
    Plot::BandArea pass = {3.5, 6.5, gfx::hex(0x183030)};
    spectrum.bands.push_back(pass);

    Waterfall waterfall;
    waterfall.low = -105;
    waterfall.high = -40;
    waterfall.keepRows = 200;  // keep the raw rows: the export redraws them at full resolution

    Gauge level;
    level.setRange(-110, -20).setZones(-60, -35).setValue(-47).setLabel("Signal").setUnits(" dB").setStyle(Gauge::Style::Arc);
    KeyValue info;
    info.setBorder(true, "Station");
    info.add("Frequency", "14.074 MHz").add("Mode", "USB / FT8").add("SNR", "+18 dB", Tone::Good).add("Status", "decoding", Tone::Warn);
    Panel specBox("Spectrum"), wfBox("Waterfall");
    StatusBar status;
    status.addLeft("offscreen", app.theme().accentText, app.theme().accent);
    status.addRight("made by examples/ui-screenshot.cpp");

    app.setLayout(column()
                      .add(row()
                               .gap(1)
                               .add(column()
                                        .add(framed(specBox, spectrum), flex())
                                        .add(framed(wfBox, waterfall), flex()),
                                    flex())
                               .add(column().add(level, fixed(10)).add(info, flex()), fixed(30)),
                           flex())
                      .add(status, fixed(1)));

    // ---- draw offscreen: no terminal involved.
    app.setScreenSize(100, 30);
    std::string bytes;  // the escape sequences a terminal would get (unused here)
    // A first frame gives every widget its bounds.  The Waterfall needs them
    // before rows arrive: it draws each row at its own width when added.
    app.frame(bytes);

    std::mt19937 rng(3);
    std::normal_distribution<double> noise(0, 2.5);
    std::vector<float> bins(480);
    for (int line = 0; line < 120; ++line) {
        for (size_t i = 0; i < bins.size(); ++i) {
            double f = -24 + 48.0 * i / bins.size();
            double p = -100 + noise(rng);
            p = std::max(p, -45 - 30 * std::fabs(f - 4.2 - 0.02 * line));               // a drifting carrier
            p = std::max(p, -62 - 14 * std::fabs(f + 11) + 8 * std::sin(line / 5.0));   // a fading one
            if (std::fmod(line / 9.0 + f + 100, 7.0) < 0.3) p = std::max(p, -72.0);     // bursts
            bins[i] = static_cast<float>(p);
        }
        waterfall.addRow(bins);
    }
    spectrum.series[0].y.assign(bins.begin(), bins.end());  // the newest row on the plot

    app.frame(bytes);  // the frame with the data: this is what gets saved

    std::string error;
    int failures = 0;

    // 1. The whole screen as a PNG.
    std::string screenPath = folder + "ui-screenshot-screen.png";
    if (saveScreenshot(app, screenPath, error)) std::printf("wrote %s\n", screenPath.c_str());
    else std::printf("FAILED %s: %s\n", screenPath.c_str(), error.c_str()), ++failures;

    // 2. One widget, with bigger cells (12 x 24 pixels each).
    ScreenshotOptions big;
    big.cellWidth = 12;
    big.cellHeight = 24;
    gfx::Image gaugePicture = screenshotWidget(app, level, big);
    std::string gaugePath = folder + "ui-screenshot-gauge.png";
    if (gfx::savePng(gaugePath, gaugePicture, error)) std::printf("wrote %s (%d x %d)\n", gaugePath.c_str(), gaugePicture.width(), gaugePicture.height());
    else std::printf("FAILED %s: %s\n", gaugePath.c_str(), error.c_str()), ++failures;

    // 3. A report: sections stacked top to bottom, 900 pixels wide.
    ImageComposer report(900, app.theme());
    report.caption("14.074 MHz USB   signal -47 dB", 20, "2026-11-29 12:00 UTC")
        .gap(6)
        .plot(spectrum, 220)        // redrawn at pixel resolution
        .gap(4)
        .waterfall(waterfall, 240)  // from the kept raw rows
        .gap(6)
        .text("Decoded: CQ DX K1ABC FN42\nNoise floor -100 dB, 2 carriers, bursts every 9 lines", 2)
        .gap(6)
        .image(gaugePicture, 160);  // any gfx::Image, fitted and centred
    std::string reportPath = folder + "ui-screenshot-report.png";
    if (report.save(reportPath, error)) std::printf("wrote %s (%d x %d, %d sections)\n", reportPath.c_str(), report.width(), report.height(), report.sections());
    else std::printf("FAILED %s: %s\n", reportPath.c_str(), error.c_str()), ++failures;

    return failures == 0 ? 0 : 1;
}
