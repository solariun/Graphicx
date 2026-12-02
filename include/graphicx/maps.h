// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   include/graphicx/maps.h
//
//  What this file does
//  -------------------
//  gfx::ui::MapView: a map of the earth in braille dots (2 x 4 per cell)
//  with things placed on it live:
//
//    - lines given in latitude / longitude (coastlines, borders, lakes,
//      routes), each with a style (a theme colour or its own);
//    - markers: a position, an arrow pointing their way (or a dot), a
//      label, a colour, and an optional trail of where they have been;
//    - range rings around a centre (a receiver, a home) with their
//      distances written on them, and a small grid of meridians and
//      parallels when zoomed out;
//    - pan (drag, arrow keys), zoom (wheel at the mouse, + / -), Home goes
//      back to the home position, a click on a marker selects it.
//
//      using namespace gfx::ui;
//      MapView map;
//      map.setLines(coastlines);                  // std::vector<MapView::Line>
//      map.setHome(52.30, 4.76).setCenter(52.30, 4.76).setSpanKm(400);
//      map.setRings(50);                          // a ring every 50 km
//      MapView::Marker m(52.5, 4.9, "KLM1023");
//      m.heading = 85;                            // degrees, NaN: no arrow
//      m.trail.push_back(MapView::Point(52.45, 4.70));
//      map.markers.push_back(m);
//      map.onSelect = [](int i) { ... };          // a click on marker i
//
//  The projection is equirectangular around the view's centre (longitude
//  scaled by the cosine of the centre's latitude), so distances and
//  angles are right near the centre: what a receiver's map needs, from a
//  few km across to the whole world.  Longitudes wrap at ±180°.
//
//  How it fits in
//  --------------
//  An ordinary Widget (widgets.h): put it in a layout, the App draws it with
//  its Theme.  Lines are kept with their bounding boxes (setLines), so a
//  large map (tens of thousands of points) only draws what is in view and
//  skips points closer than a dot to the last one drawn.
//
//  Contributing
//  ------------
//  C++11 only; every setter chainable; no allocation per point in draw()
//  beyond the DotCanvas.  tests/test_maps.cpp checks it through a
//  TestScreen.
// ============================================================================
#ifndef GRAPHICX_MAPS_H
#define GRAPHICX_MAPS_H

#include <functional>
#include <string>
#include <vector>

#include "widgets.h"

namespace gfx {
namespace ui {

class MapView : public Widget {
public:
    // A place, degrees (north and east positive).
    struct Point {
        Point() : lat(0), lon(0) {}
        Point(double latitude, double longitude) : lat(latitude), lon(longitude) {}
        double lat, lon;
    };
    // How a line is drawn: its theme colour (or `color` when useColor).
    enum class LineStyle {
        Coast,    // the theme's dim colour, brighter
        Border,   // the theme's dim colour, fainter
        Water,    // lakes, rivers: the theme's dim colour towards its accent
        Route     // the theme's accent
    };
    struct Line {
        Line() : style(LineStyle::Coast), color(rgb(0, 0, 0)), useColor(false) {}
        std::vector<Point> points;
        LineStyle style;
        Rgb color;
        bool useColor;
    };
    // Something placed on the map.
    struct Marker {
        Marker();
        Marker(double latitude, double longitude, const std::string& text);
        double lat, lon;
        double heading;            // degrees from north, clockwise; NaN: a dot instead of an arrow
        std::string label;         // written right of the marker (when there is room)
        std::string detail;        // a second line under the label (e.g. altitude), may be empty
        Rgb color;                 // the marker, its label and (fainter) its trail
        bool useColor;             // else the theme's accent
        bool highlight;            // drawn in the theme's bad colour, label in bold (an emergency)
        std::vector<Point> trail;  // where it has been, oldest first
    };

    MapView();

    // ---- what is drawn
    // The background lines (replaces them; their bounding boxes are kept).
    MapView& setLines(const std::vector<Line>& lines);
    const std::vector<Line>& lines() const { return lines_; }
    std::vector<Marker> markers;   // drawn in order (the last on top)
    int selected;                  // index into markers (-1: none): drawn highlighted, label always shown

    // ---- the view
    // The point in the middle of the view.
    MapView& setCenter(double lat, double lon);
    double centerLat() const { return centerLat_; }
    double centerLon() const { return centerLon_; }
    // How many km the view's height covers (clamped 0.5 .. 40000).
    MapView& setSpanKm(double km);
    double spanKm() const { return spanKm_; }
    // Zooms by `factor` (> 1: closer) keeping the point under cell (x, y)
    // where it is (x, y < 0: the middle).
    void zoom(double factor, int x = -1, int y = -1);
    // Moves the view by cells (positive dx shows what is east, dy south).
    void pan(int dx, int dy);
    // The home position: range rings around it and a "+" on it; Home (the
    // key) centres the view on it.  NaN: none.
    MapView& setHome(double lat, double lon);
    double homeLat, homeLon;
    // Range rings (faint dots, at most 8): one every `km` around home (0:
    // none; negative: a round spacing chosen from the zoom, about three
    // across half the view).
    MapView& setRings(double km) {
        ringKm = km;
        return *this;
    }
    double ringKm;
    bool showLabels;               // marker labels (default true)
    bool showTrails;               // marker trails (default true)
    bool showGrid;                 // meridians and parallels when the view spans more than 2000 km (default true)
    std::string title;             // written top-left (empty: none)

    // ---- projection (widget-local cells; x, y may be fractions)
    // Where a place is drawn, in cells from the widget's top-left; false
    // when it is outside the widget.
    bool cellOf(double lat, double lon, double& x, double& y) const;
    // The place under a cell (its middle when x, y are whole).
    void placeAt(double x, double y, double& lat, double& lon) const;
    // The marker drawn nearest cell (x, y), within 2 cells; -1 if none.
    int markerAt(int x, int y) const;

    // ---- events
    std::function<void(int)> onSelect;  // a click on a marker (its index)
    std::function<void()> onViewChange; // after a pan or zoom by the user

    bool focusable() const { return true; }
    Extent preferredSize(int availableWidth, int availableHeight) const;
    void draw(Painter& p, const Theme& t, bool focused);
    bool handle(const Event& e);

private:
    struct Box {
        double latMin, latMax, lonMin, lonMax;
    };
    // degrees -> dots (fractional) for the current bounds
    void project(double lat, double lon, double& x, double& y) const;
    double kmPerDot() const;
    std::vector<Line> lines_;
    std::vector<Box> boxes_;
    double centerLat_, centerLon_, spanKm_;
    bool dragging_;
    int dragX_, dragY_;
    int width_, height_;  // the size at the last draw (cells)
};

}  // namespace ui
}  // namespace gfx

#endif
