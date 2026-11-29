// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   examples/ui-hello.cpp
//
//  What this file does
//  -------------------
//  The smallest complete interface: a greeting, a button that counts clicks
//  and a Quit button, centred on the screen.  Start here.
//
//      make examples && ./bin/example-ui-hello
//
//  Click the buttons (or Tab to one and press Enter / Space).  Quit with
//  the Quit button, q, Esc or Ctrl+C; the terminal is restored on exit.
//
//  How it fits in
//  --------------
//  Three steps make every Graphicx program:
//    1. make an App and some widgets (plain variables you own);
//    2. say where they go with a layout (column / row / sizes);
//    3. app.run(): draws, handles keys and the mouse, until app.quit().
// ============================================================================
#include <string>

#include <graphicx/tui.h>  // the whole interface toolkit in one include

using namespace gfx::ui;  // App, Label, Button, column(), fit() ...

int main() {
    App app;  // the default "amber" theme; try App app(gfx::theme("cyan"));

    // ---- 1. widgets
    Label hello("Hello from Graphicx!", gfx::Align::Center);
    Button count("Click me");
    Button quit("Quit");

    int clicks = 0;
    count.onPress = [&]() {  // runs on a click, Enter or Space
        ++clicks;
        count.label = "Clicked " + std::to_string(clicks) + " times";
    };
    quit.onPress = [&]() { app.quit(); };

    // Keys that work anywhere (when the focused widget does not use them).
    app.bindKey('q', [&]() { app.quit(); });
    app.bindKey(gfx::terminal::KeyEscape, [&]() { app.quit(); });

    // ---- 2. layout: empty space above and below (spacer() takes a flexible
    // share), the greeting, a gap, then the buttons centred in a row.
    app.setLayout(column()
                      .add(spacer())
                      .add(hello, fixed(1))
                      .add(spacer(), fixed(1))
                      .add(row().gap(2).add(spacer()).add(count, fit()).add(quit, fit()).add(spacer()), fixed(1))
                      .add(spacer()));

    // ---- 3. run
    app.run();
    return 0;
}
