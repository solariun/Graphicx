// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   tests/test_maps.cpp
//
//  What this file does
//  -------------------
//  Checks MapView (maps.h) through a TestScreen: the projection both ways,
//  lines drawn only where they are, markers with arrows by heading and
//  labels, the selection by click, range rings and the scale, pan and zoom
//  by mouse and keys (the place under the mouse stays put), a line crossing
//  the view at a close zoom, hostile numbers (NaN, 1e300), and the time to
//  draw a large map.
//
//      make test        (or: make bin/test-maps && bin/test-maps)
//
//  How it fits in
//  --------------
//  One of the library's test programs; PASS / FAIL lines, exit code.
//
//  Contributing
//  ------------
//  Add a check for every behaviour you add to MapView.
// ============================================================================
#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "graphicx/export.h"
#include "graphicx/maps.h"
#include "graphicx/testing.h"

using namespace gfx;
using namespace gfx::ui;

namespace {

int checks = 0, failures = 0;

void check(bool ok, const std::string& what, const std::string& detail = std::string()) {
    ++checks;
    if (!ok) ++failures;
    std::printf("%s  %s%s%s\n", ok ? "PASS" : "FAIL", what.c_str(), detail.empty() ? "" : "  -- ", detail.c_str());
}

bool near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }

// Cells that hold braille dots (U+2801 .. U+28FF).
int dotCells(TestScreen& s, int x0, int y0, int x1, int y1) {
    int n = 0;
    for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x)
            if (s.at(x, y).ch > 0x2800 && s.at(x, y).ch <= 0x28ff) ++n;
    return n;
}

std::string str(double v) {
    char b[64];
    std::snprintf(b, sizeof b, "%.4f", v);
    return b;
}

}  // namespace

int main() {
    // ---- projection
    {
        App app;
        MapView map;
        map.bounds = rect(0, 0, 80, 24);
        map.setCenter(52.0, 5.0).setSpanKm(240);  // 96 dot rows: 2.5 km a dot
        app.add(map);
        TestScreen screen(app, 80, 24);
        double x, y, lat, lon;
        check(map.cellOf(52.0, 5.0, x, y) && near(x, 40, 1e-9) && near(y, 12, 1e-9), "projection: the centre is the middle cell");
        map.cellOf(52.0 + 60 / 110.574, 5.0, x, y);
        check(near(y, 12 - 6, 0.01), "projection: 60 km north is 24 dots (6 cells) up", str(y));
        map.cellOf(52.0, 5.0 + 50 / (111.32 * std::cos(52 * 3.14159265358979 / 180)), x, y);
        check(near(x, 40 + 10, 0.01), "projection: 50 km east is 20 dots (10 cells) right", str(x));
        map.placeAt(17.3, 3.9, lat, lon);
        double bx, by;
        map.cellOf(lat, lon, bx, by);
        check(near(bx, 17.3, 1e-6) && near(by, 3.9, 1e-6), "projection: placeAt and cellOf are inverses");
        check(!map.cellOf(10, 5, x, y), "projection: a place outside the view is not in a cell");
        map.setCenter(10, 179.5);
        check(map.cellOf(10, -179.5, x, y) && x > 40, "projection: longitudes wrap at 180 (east of 179.5 is -179.5)", str(x));
        check(map.setSpanKm(1e300).spanKm() == 40000 && map.setSpanKm(0).spanKm() == 0.5 && map.setSpanKm(std::nan("")).spanKm() == 0.5,
              "span: clamped, NaN ignored");
        map.setCenter(std::nan(""), 1e300);
        check(std::isfinite(map.centerLat()) && std::isfinite(map.centerLon()) && map.centerLon() >= -180 && map.centerLon() <= 180,
              "centre: NaN and 1e300 leave it finite");
    }
    // ---- lines, markers, rings, scale
    {
        App app;
        MapView map;
        map.bounds = rect(0, 0, 80, 24);
        std::vector<MapView::Line> lines(2);
        for (int i = 0; i <= 40; ++i) lines[0].points.push_back(MapView::Point(51.8, 4.0 + i * 0.05));   // a "coast" west to east
        for (int i = 0; i <= 40; ++i) lines[1].points.push_back(MapView::Point(-30.0, 100 + i * 0.05));  // far away
        lines[1].style = MapView::LineStyle::Border;
        map.setLines(lines).setCenter(52.0, 5.0).setSpanKm(240).setHome(52.0, 5.0).setRings(50);
        MapView::Marker a(52.3, 5.2, "KLM1023");
        a.heading = 90;
        a.detail = "FL380";
        MapView::Marker b(51.9, 4.6, "N1");
        b.heading = std::nan("");
        b.trail.push_back(MapView::Point(51.7, 4.3));
        b.trail.push_back(MapView::Point(51.8, 4.4));
        map.markers.push_back(a);
        map.markers.push_back(b);
        int picked = -1;
        map.onSelect = [&](int i) { picked = i; };
        app.add(map);
        TestScreen screen(app, 80, 24);
        double x, y;
        map.cellOf(51.8, 5.0, x, y);
        check(dotCells(screen, 0, static_cast<int>(y), 80, static_cast<int>(y) + 1) > 30, "lines: the coast is drawn across its row",
              screen.row(static_cast<int>(y)));
        check(screen.contains("KLM1023") && screen.contains("FL380") && screen.contains("N1"), "markers: labels and the detail line", screen.text());
        map.cellOf(52.3, 5.2, x, y);
        check(screen.at(static_cast<int>(x), static_cast<int>(y)).ch == 0x2192, "markers: heading 90 is an arrow to the right");
        map.cellOf(51.9, 4.6, x, y);
        check(screen.at(static_cast<int>(x), static_cast<int>(y)).ch == 0x2022, "markers: no heading is a dot");
        check(screen.contains("50 km") && screen.contains("100 km"), "rings: their distances written on them");
        map.cellOf(52.0, 5.0, x, y);
        check(screen.at(static_cast<int>(x), static_cast<int>(y)).ch == '+', "home: a + on it");
        check(screen.row(23).find("km") != std::string::npos, "scale: a bar with its length at the bottom", screen.row(23));
        // a click on a marker selects it
        map.cellOf(52.3, 5.2, x, y);
        screen.click(static_cast<int>(x), static_cast<int>(y));
        check(picked == 0 && map.selected == 0, "click: a marker is selected (onSelect)");
        map.cellOf(51.9, 4.6, x, y);
        screen.click(static_cast<int>(x) + 1, static_cast<int>(y));
        check(picked == 1 && map.selected == 1, "click: within two cells of the marker");
        // markers moved live
        map.markers[0].lat = 52.1;
        map.markers[0].heading = 180;
        screen.frame();
        map.cellOf(52.1, 5.2, x, y);
        check(screen.at(static_cast<int>(x), static_cast<int>(y)).ch == 0x2193, "markers: moved and turned (heading 180: down)");
        // labels off
        map.showLabels = false;
        map.selected = -1;
        screen.frame();
        check(!screen.contains("KLM1023"), "labels: off");
        map.showLabels = true;
        // highlight
        map.markers[0].highlight = true;
        screen.frame();
        map.cellOf(52.1, 5.2, x, y);
        check(screen.at(static_cast<int>(x), static_cast<int>(y)).fg == app.theme().bad, "markers: highlighted in the bad colour");
    }
    // ---- pan and zoom
    {
        App app;
        MapView map;
        map.bounds = rect(0, 0, 80, 24);
        map.setCenter(52.0, 5.0).setSpanKm(240).setHome(52.0, 5.0);
        int changes = 0;
        map.onViewChange = [&]() { ++changes; };
        app.add(map);
        TestScreen screen(app, 80, 24);
        double lat0, lon0, lat1, lon1;
        map.placeAt(60.5, 6.5, lat0, lon0);
        screen.wheel(60, 6, true);
        map.placeAt(60.5, 6.5, lat1, lon1);
        check(near(map.spanKm(), 240 / 1.25, 1e-6), "wheel up: zoomed in by 1.25");
        check(near(lat0, lat1, 1e-6) && near(lon0, lon1, 1e-6), "wheel: the place under the mouse stays put", str(lat0 - lat1) + " " + str(lon0 - lon1));
        screen.wheel(60, 6, false);
        check(near(map.spanKm(), 240, 1e-6), "wheel down: back out");
        const double c0 = map.centerLon();
        screen.drag(40, 12, 30, 12);  // dragged left: the view moves east
        check(map.centerLon() > c0, "drag: the map follows the mouse", str(map.centerLon()));
        app.focus(map);
        const double c1 = map.centerLat();
        screen.key(terminal::KeyUp);
        check(map.centerLat() > c1, "key Up: pans north");
        screen.key('+');
        check(near(map.spanKm(), 240 / 1.5, 1e-6), "key +: zoom in");
        screen.key('-');
        check(near(map.spanKm(), 240, 1e-6), "key -: zoom out");
        screen.key(terminal::KeyHome);
        check(near(map.centerLat(), 52.0, 1e-9) && near(map.centerLon(), 5.0, 1e-9), "key Home: back on home");
        check(changes >= 6, "onViewChange after each user move");
    }
    // ---- a close zoom on a long segment, hostile points, a big map's cost
    {
        App app;
        MapView map;
        map.bounds = rect(0, 0, 120, 40);
        std::vector<MapView::Line> lines(1);
        lines[0].points.push_back(MapView::Point(52.0, -90));
        lines[0].points.push_back(MapView::Point(52.0, 90));
        lines[0].points.push_back(MapView::Point(std::nan(""), 1e300));
        lines[0].points.push_back(MapView::Point(1e300, -1e300));
        map.setLines(lines).setCenter(52.0, 0).setSpanKm(1);  // 1 km: the segment is ~ 10 million dots long
        app.add(map);
        const std::chrono::steady_clock::time_point t0 = std::chrono::steady_clock::now();
        TestScreen screen(app, 120, 40);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        check(dotCells(screen, 0, 19, 120, 21) > 100 && ms < 200, "a segment across the world at 1 km: clipped and drawn quickly", str(ms) + " ms");
        // 60 000 points of coast (as Natural Earth 1:50m) at the world view
        std::vector<MapView::Line> big;
        for (int l = 0; l < 600; ++l) {
            MapView::Line ln;
            for (int i = 0; i < 100; ++i) ln.points.push_back(MapView::Point(-60 + l * 0.2 + std::sin(i * 0.3), -180 + i * 3.6 + l * 0.01));
            big.push_back(ln);
        }
        map.setLines(big).setCenter(0, 0).setSpanKm(20000);
        const std::chrono::steady_clock::time_point t1 = std::chrono::steady_clock::now();
        for (int i = 0; i < 10; ++i) screen.frame();
        const double per = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t1).count() / 10;
        check(per < 50, "60 000 points at the world view: under 50 ms a frame", str(per) + " ms");
        map.setSpanKm(50).setCenter(30, 10);
        const std::chrono::steady_clock::time_point t2 = std::chrono::steady_clock::now();
        for (int i = 0; i < 10; ++i) screen.frame();
        const double close = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t2).count() / 10;
        check(close < per + 5, "zoomed in: lines out of view are skipped by their boxes", str(close) + " ms");
    }
    // ---- the diagonal arrows in screenshots (export.cpp draws them; they are the markers' headings)
    {
        Surface s(8, 1);
        Painter p(s);
        p.text(0, 0, "\xe2\x86\x97\xe2\x86\x98\xe2\x86\x99\xe2\x86\x96", rgb(255, 255, 255), rgb(0, 0, 0));
        const Image img = screenshot(s, rect(0, 0, 4, 1));
        const int cw = img.width() / 4;
        std::vector<std::string> shapes;
        bool drawn = true;
        for (int g = 0; g < 4; ++g) {
            std::string sh;
            int lit = 0;
            for (int y = 0; y < img.height(); ++y)
                for (int x = g * cw; x < (g + 1) * cw; ++x) {
                    const bool on = img.get(x, y).r > 128;
                    lit += on ? 1 : 0;
                    sh += on ? '#' : '.';
                }
            drawn = drawn && lit > 3;
            shapes.push_back(sh);
        }
        check(drawn && shapes[0] != shapes[1] && shapes[1] != shapes[2] && shapes[2] != shapes[3] && shapes[0] != shapes[3],
              "screenshots draw the diagonal arrows (four different shapes)");
    }
    std::printf("%d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
