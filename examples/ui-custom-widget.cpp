// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   examples/ui-custom-widget.cpp
//
//  What this file does
//  -------------------
//  For seniors: two widgets written from scratch by subclassing
//  gfx::ui::Widget, used next to the built-in ones.
//
//    Sketchpad  draw with the mouse (press and drag) on a braille DotCanvas
//               (2 x 4 dots per cell); the keyboard moves a pen too (arrows,
//               Space draws, c clears).  Shows draw(), handle() with mouse
//               capture, focusable(), preferredSize() and resizing state
//               when the bounds change.
//    HueBar     a colour picker drawn with Painter cells: click or drag to
//               pick a hue, ←/→ to step it, the wheel too.  It sets the
//               Sketchpad's ink, and shows the theme-aware focus frame.
//
//      ./bin/example-ui-custom-widget
//
//  Keys: Tab switches between the pad and the colour bar; q / Esc / Ctrl+C
//  quit.
//
//  How it fits in
//  --------------
//  The App calls draw(painter, theme, focused) every frame with a Painter
//  clipped to the widget's bounds (local coordinates: 0, 0 is the widget's
//  top-left cell).  Mouse events arrive in handle() with x / y local to the
//  bounds; after a press, drags and the release go to the same widget even
//  outside it (capture).  preferredSize() lets layouts size it with fit().
//  This file includes only the headers it uses (tui.h would work too).
// ============================================================================
#include <algorithm>
#include <string>

#include <graphicx/layout.h>    // column(), row(), fit() ...
#include <graphicx/widgets.h>   // Widget, App, Label, StatusBar

using namespace gfx::ui;
using gfx::terminal::MouseAction;
using gfx::terminal::MouseButton;

// ---------------------------------------------------------------- Sketchpad --

class Sketchpad : public Widget {
public:
    Sketchpad() : ink(gfx::hex(0xffb000)), penX(10), penY(10), lastX(-1), lastY(-1) {}

    gfx::Rgb ink;  // colour of new strokes

    void clear() { dots.clear(); }

    // Takes the keyboard (Tab reaches it, a click focuses it).
    bool focusable() const { return enabled; }

    // What a layout's fit() gets: as much as there is, at least 20 x 6.
    Extent preferredSize(int availableWidth, int availableHeight) const {
        return extent(std::max(20, availableWidth), std::max(6, availableHeight));
    }

    void draw(Painter& p, const gfx::Theme& t, bool focused) {
        // The canvas follows the widget's size (cheap when unchanged; a
        // real program would keep the strokes and redraw them scaled).
        if (dots.columns() != p.width() || dots.rows() != p.height()) dots.resize(p.width(), p.height());
        p.fill(t.panel);
        dots.paint(p);  // the dots over the panel colour
        // The keyboard pen: a cross-hair cell, only while focused.
        if (focused) {
            int cx = penX / 2, cy = penY / 4;
            p.put(cx, cy, 0x253C /* ┼ */, t.focus);
        }
        p.text(1, p.height() - 1, focused ? " drag to draw · arrows + Space · c clears " : " click to draw ", t.dim);
    }

    bool handle(const Event& e) {
        if (e.type == gfx::terminal::EventType::Mouse) {
            if (e.button == MouseButton::WheelUp || e.button == MouseButton::WheelDown) return false;
            // x, y are cells; a cell holds 2 x 4 dots: aim at its middle.
            int x = e.x * 2 + 1, y = e.y * 4 + 2;
            if (e.action == MouseAction::Press) {
                plot(x, y);
            } else if (e.action == MouseAction::Drag) {
                if (lastX >= 0) dots.line(lastX, lastY, x, y, ink);  // join the samples
                lastX = x;
                lastY = y;
            } else if (e.action == MouseAction::Release) {
                lastX = lastY = -1;
            }
            return true;
        }
        if (e.type != gfx::terminal::EventType::Key) return false;
        namespace k = gfx::terminal;
        if (e.isKey(k::KeyLeft)) penX = std::max(0, penX - 1);
        else if (e.isKey(k::KeyRight)) penX = std::min(dots.dotWidth() - 1, penX + 1);
        else if (e.isKey(k::KeyUp)) penY = std::max(0, penY - 1);
        else if (e.isKey(k::KeyDown)) penY = std::min(dots.dotHeight() - 1, penY + 1);
        else if (e.isChar(' ')) dots.set(penX, penY, ink);
        else if (e.isChar('c')) clear();
        else return false;  // not ours: Tab, q ... go on to the App
        return true;
    }

private:
    void plot(int x, int y) {
        dots.set(x, y, ink);
        lastX = x;
        lastY = y;
    }
    DotCanvas dots;
    int penX, penY;    // keyboard pen, in dots
    int lastX, lastY;  // previous drag sample, in dots (-1 = none)
};

// ------------------------------------------------------------------ HueBar --

class HueBar : public Widget {
public:
    HueBar() : hue(40) {}

    double hue;                                 // 0..360
    std::function<void(gfx::Rgb)> onChange;     // the picked colour

    gfx::Rgb color() const { return gfx::hsv(hue, 0.9, 1.0); }

    bool focusable() const { return enabled; }
    Extent preferredSize(int availableWidth, int) const { return extent(availableWidth, 3); }

    void draw(Painter& p, const gfx::Theme& t, bool focused) {
        // A frame in the focus colour while focused: the theme decides.
        p.box(p.bounds(), focused ? t.focus : t.border, Border::Rounded, " Ink ");
        int w = p.width() - 2;
        for (int x = 0; x < w; ++x) p.put(1 + x, 1, ' ', t.text, gfx::hsv(360.0 * x / std::max(1, w - 1), 0.9, 1.0));
        int at = 1 + static_cast<int>(hue / 360.0 * (w - 1) + 0.5);
        p.put(at, 1, 0x25BC /* ▼ */, gfx::rgb(0, 0, 0), color(), Bold);
    }

    bool handle(const Event& e) {
        namespace k = gfx::terminal;
        if (e.type == k::EventType::Mouse) {
            if (e.button == MouseButton::WheelUp) set(hue + 10);
            else if (e.button == MouseButton::WheelDown) set(hue - 10);
            else if (e.action == MouseAction::Press || e.action == MouseAction::Drag)
                set(360.0 * (e.x - 1) / std::max(1, bounds.width - 3));
            return true;
        }
        if (e.isKey(k::KeyLeft)) set(hue - 10);
        else if (e.isKey(k::KeyRight)) set(hue + 10);
        else return false;
        return true;
    }

private:
    void set(double h) {
        hue = std::max(0.0, std::min(360.0, h));
        if (onChange) onChange(color());
    }
};

// -------------------------------------------------------------------- main --

int main() {
    App app(gfx::theme("rose"));

    Label title("Custom widgets: a Sketchpad (DotCanvas) and a HueBar (Painter)");
    title.setAttrs(Bold);
    Sketchpad pad;
    HueBar hues;
    hues.onChange = [&](gfx::Rgb c) { pad.ink = c; };
    pad.ink = hues.color();
    StatusBar status;
    status.addRight("Tab switch   q quit");

    app.bindKey('q', [&]() { app.quit(); });
    app.bindKey(gfx::terminal::KeyEscape, [&]() { app.quit(); });

    // Custom widgets go in layouts like any other.
    app.setLayout(column()
                      .padding(0, 1, 0, 1)
                      .add(title, fixed(1))
                      .add(pad, flex())
                      .add(hues, fit())
                      .add(status, fixed(1)));
    app.focus(pad);
    app.run();
    return 0;
}
