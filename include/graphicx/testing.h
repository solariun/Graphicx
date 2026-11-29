// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   include/graphicx/testing.h
//
//  What this file does
//  -------------------
//  TestScreen: runs an App offscreen at a fixed size with a clock the test
//  moves, sends it keys, typing, clicks, drags and the wheel, and reads the
//  result back as text and colours.  Interfaces become unit-testable, with
//  no terminal and no waiting:
//
//      gfx::ui::App app;
//      gfx::ui::Button ok("OK");
//      bool pressed = false;
//      ok.onPress = [&]() { pressed = true; };
//      app.setLayout(gfx::ui::column().add(ok, gfx::ui::fixed(1)));
//      gfx::ui::TestScreen screen(app, 40, 10);
//      assert(screen.contains("[ OK ]"));
//      screen.clickText("OK");
//      assert(pressed);
//      screen.advance(2.0);              // timers and notices move on
//
//  Every action (key, click ...) draws a frame afterwards, as a real
//  terminal would show it.
//
//  How it fits in
//  --------------
//  Uses App::setScreenSize, App::setTimeSource, App::dispatch and
//  App::frame (the output bytes are discarded).
// ============================================================================
#ifndef GRAPHICX_TESTING_H
#define GRAPHICX_TESTING_H

#include <string>

#include "widgets.h"

namespace gfx {
namespace ui {

class TestScreen {
public:
    // Fixes the App's size and clock (starting at t = 1000 s) and draws.
    TestScreen(App& app, int columns, int rows);

    void frame();                       // draw (after changing widgets directly)
    void advance(double seconds);       // the clock moves; timers run; draw
    double time() const { return time_; }
    void resize(int columns, int rows); // as a terminal resize; draw

    // ---- input (each draws a frame after)
    void key(int key, bool shift = false, bool ctrl = false, bool alt = false);
    void type(const std::string& text);  // each character as a key
    void click(int x, int y, terminal::MouseButton button = terminal::MouseButton::Left);
    // Clicks the middle of the first place `text` is shown; false if not shown.
    bool clickText(const std::string& text);
    void drag(int x0, int y0, int x1, int y1);
    void wheel(int x, int y, bool up);

    // ---- reading the screen
    int columns() const;
    int rows() const;
    std::string row(int y) const;            // trailing spaces trimmed
    std::string text() const;                // every row, '\n' between
    bool contains(const std::string& text) const;
    // Where `text` starts (x, y), or false.
    bool find(const std::string& text, int& x, int& y) const;
    const Cell& at(int x, int y) const;
    App& app() { return app_; }

private:
    void mouse(int x, int y, terminal::MouseButton b, terminal::MouseAction a);
    App& app_;
    double time_;
};

}  // namespace ui
}  // namespace gfx

#endif
