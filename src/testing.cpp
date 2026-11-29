// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   src/testing.cpp
//
//  What this file does
//  -------------------
//  TestScreen (testing.h): an App driven offscreen.
//
//  How it fits in
//  --------------
//  Reads the App's Surface after App::frame(); text positions are cells
//  (every code point counts as one column, as everywhere in Graphicx).
//
//  Contributing
//  ------------
//  Each input method ends with frame(), so tests read what a user sees.
// ============================================================================
#include "graphicx/testing.h"

namespace gfx {
namespace ui {

using terminal::EventType;
using terminal::MouseAction;
using terminal::MouseButton;

TestScreen::TestScreen(App& app, int columns, int rows) : app_(app), time_(1000) {
    app_.setScreenSize(columns, rows);
    double* t = &time_;
    app_.setTimeSource([t]() { return *t; });
    frame();
}

void TestScreen::frame() {
    std::string out;
    app_.frame(out);
}

void TestScreen::advance(double seconds) {
    time_ += seconds;
    frame();
}

void TestScreen::resize(int columns, int rows) {
    app_.setScreenSize(columns, rows);
    Event e;
    e.type = EventType::Resize;
    app_.dispatch(e);
    frame();
}

void TestScreen::key(int k, bool shift, bool ctrl, bool alt) {
    Event e;
    e.type = EventType::Key;
    e.key = k;
    e.shift = shift;
    e.ctrl = ctrl;
    e.alt = alt;
    app_.dispatch(e);
    frame();
}

void TestScreen::type(const std::string& text) {
    size_t pos = 0;
    while (pos < text.size()) {
        Event e;
        e.type = EventType::Key;
        e.key = static_cast<int>(nextCodePoint(text, pos));
        app_.dispatch(e);
    }
    frame();
}

void TestScreen::mouse(int x, int y, MouseButton b, MouseAction a) {
    Event e;
    e.type = EventType::Mouse;
    e.button = b;
    e.action = a;
    e.x = x;
    e.y = y;
    app_.dispatch(e);
}

void TestScreen::click(int x, int y, MouseButton b) {
    mouse(x, y, b, MouseAction::Press);
    mouse(x, y, b, MouseAction::Release);
    frame();
}

bool TestScreen::clickText(const std::string& text) {
    int x, y;
    if (!find(text, x, y)) return false;
    click(x + gfx::ui::columns(text) / 2, y);
    return true;
}

void TestScreen::drag(int x0, int y0, int x1, int y1) {
    mouse(x0, y0, MouseButton::Left, MouseAction::Press);
    const int steps = 4;
    for (int i = 1; i <= steps; ++i)
        mouse(x0 + (x1 - x0) * i / steps, y0 + (y1 - y0) * i / steps, MouseButton::Left, MouseAction::Drag);
    mouse(x1, y1, MouseButton::Left, MouseAction::Release);
    frame();
}

void TestScreen::wheel(int x, int y, bool up) {
    mouse(x, y, up ? MouseButton::WheelUp : MouseButton::WheelDown, MouseAction::Press);
    frame();
}

int TestScreen::columns() const { return const_cast<App&>(app_).surface().width(); }
int TestScreen::rows() const { return const_cast<App&>(app_).surface().height(); }

std::string TestScreen::row(int y) const {
    const Surface& s = const_cast<App&>(app_).surface();
    if (y < 0 || y >= s.height()) return std::string();
    std::string out;
    for (int x = 0; x < s.width(); ++x) appendUtf8(out, s.at(x, y).ch ? s.at(x, y).ch : ' ');
    size_t end = out.find_last_not_of(' ');
    return end == std::string::npos ? std::string() : out.substr(0, end + 1);
}

std::string TestScreen::text() const {
    std::string out;
    for (int y = 0; y < rows(); ++y) out += row(y) + (y + 1 < rows() ? "\n" : "");
    return out;
}

bool TestScreen::contains(const std::string& text) const {
    int x, y;
    return find(text, x, y);
}

bool TestScreen::find(const std::string& text, int& x, int& y) const {
    for (int r = 0; r < rows(); ++r) {
        const std::string line = row(r);
        size_t at = line.find(text);
        if (at == std::string::npos) continue;
        x = gfx::ui::columns(line.substr(0, at));
        y = r;
        return true;
    }
    return false;
}

const Cell& TestScreen::at(int x, int y) const { return const_cast<App&>(app_).surface().at(x, y); }

}  // namespace ui
}  // namespace gfx
