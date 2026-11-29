// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   examples/ui-testing.cpp
//
//  What this file does
//  -------------------
//  How to unit-test an interface with gfx::ui::TestScreen: a small "todo"
//  app is built by a function (the same function a real main() would call),
//  then driven OFFSCREEN - typing, keys, clicks, the wheel, time passing -
//  and checked by reading the screen back as text and colours.  Prints one
//  PASS / FAIL line per check and exits non-zero on failure, so it can run
//  in CI.  Copy the pattern for your own programs.
//
//      ./bin/example-ui-testing
//
//  No terminal is needed, and it never waits: the TestScreen's clock only
//  moves when the test calls advance().
//
//  How it fits in
//  --------------
//  TestScreen (testing.h) fixes the App's screen size and clock, sends
//  events through App::dispatch and draws a frame after each one, exactly
//  as a terminal would see it.  Keep the interface in a struct (or class)
//  that takes the App, so tests and main() build the same thing.
// ============================================================================
#include <cstdio>
#include <string>

#include <graphicx/tui.h>

using namespace gfx::ui;
namespace key = gfx::terminal;

// ------------------------------------------------- the interface under test --

// Everything the screen has.  main() of the real program would do:
//     App app;  TodoScreen ui(app);  app.run();
struct TodoScreen {
    TextInput entry;
    Button add;
    Button clear;
    ListBox list;
    Label count;
    StatusBar status;
    int added;

    explicit TodoScreen(App& app) : entry("new task, Enter adds"), add("Add"), clear("Clear done"), added(0) {
        list.border = true;
        list.title = "Todo";
        auto addTask = [this, &app]() {
            if (entry.text.empty()) {
                app.notify("type a task first", 2, Tone::Warn);
                return;
            }
            ListBox::Item it = {"[ ] " + entry.text, "", false, gfx::rgb(0, 0, 0)};
            list.items.push_back(it);
            list.selected = static_cast<int>(list.items.size()) - 1;
            entry.setText("");
            ++added;
            app.notify("added", 2, Tone::Good);
        };
        entry.onSubmit = [addTask](const std::string&) { addTask(); };
        add.onPress = addTask;
        // Enter / a click on the selected item marks it done.
        list.onActivate = [this](int i) {
            std::string& t = list.items[static_cast<size_t>(i)].text;
            t[1] = t[1] == 'x' ? ' ' : 'x';
        };
        clear.onPress = [this]() {
            for (size_t i = list.items.size(); i-- > 0;)
                if (list.items[i].text[1] == 'x') list.items.erase(list.items.begin() + static_cast<long>(i));
            list.selected = list.items.empty() ? -1 : 0;
        };
        app.bindKey('q', [&app]() { app.quit(); });
        app.setLayout(column()
                          .add(row().gap(1).add(entry, flex()).add(add, fit()).add(clear, fit()), fixed(1))
                          .add(list, flex())
                          .add(count, fixed(1))
                          .add(status, fixed(1)));
        app.focus(entry);
        app.every(1.0, [this]() { count.text = std::to_string(list.items.size()) + " tasks"; });
    }
};

// ----------------------------------------------------------- tiny harness --

static int checks = 0, failures = 0;

static void check(bool ok, const std::string& what, const std::string& detail = std::string()) {
    ++checks;
    if (!ok) ++failures;
    std::printf("%s  %s\n", ok ? "PASS" : "FAIL", what.c_str());
    if (!ok && !detail.empty()) std::printf("      got: %s\n", detail.c_str());
}

// ------------------------------------------------------------------ tests --

int main() {
    App app;
    // The TestScreen first: it sets the App's clock (t = 1000 s) and size
    // (60 x 16 cells).  Timers made after that (the every() in TodoScreen)
    // run on the test's clock; ones made before would keep the real
    // monotonic time as their start and fire at the wrong moment.
    TestScreen screen(app, 60, 16);
    TodoScreen ui(app);
    screen.frame();  // draw the interface that was just built

    // What is on the screen at the start.
    check(screen.contains("[ Add ]") && screen.contains("Todo"), "the buttons and the list frame are drawn");
    check(app.focused() == &ui.entry, "the text field has the focus");

    // Typing goes to the focused field; Enter submits.
    screen.type("buy milk");
    check(ui.entry.text == "buy milk", "typing fills the field", ui.entry.text);
    screen.key(key::KeyEnter);
    check(ui.list.items.size() == 1 && screen.contains("[ ] buy milk"), "Enter adds the task", screen.row(2));
    check(ui.entry.text.empty(), "the field is emptied");

    // Notices are shown in the status bar and go away with time.
    check(screen.row(15).find("added") != std::string::npos, "a notice in the status bar", screen.row(15));
    screen.advance(2.5);  // timers run, the notice expires
    check(screen.row(15).find("added") == std::string::npos, "the notice expires after 2 s", screen.row(15));
    check(screen.contains("1 tasks"), "the every(1 s) timer updated the count", screen.row(14));

    // The mouse: clicking a button by its text.
    screen.clickText("Add");
    check(ui.list.items.size() == 1 && screen.contains("type a task first"), "Add with an empty field warns");

    // Clicking a button gives it the keyboard focus (like any focusable
    // widget), so click the field before typing again.
    check(app.focused() == &ui.add, "a click focuses the button");
    screen.clickText("new task");  // the field's placeholder text
    check(app.focused() == &ui.entry, "a click on the field focuses it");

    // Where things are and in which colour.
    screen.type("call Bob");
    check(screen.clickText("Add") && ui.added == 2, "clickText finds and presses the button");
    int x = -1, y = -1;
    check(screen.find("call Bob", x, y) && y == 3, "the new task is on row 3", std::to_string(y));
    // The status bar draws a Tone::Good notice on the theme's "good" colour.
    int nx = -1, ny = -1;
    bool shown = screen.find("added", nx, ny);
    check(shown && screen.at(nx, ny).bg == app.theme().good, "the notice is on the theme's good colour");

    // Keys reach the list once it has the focus, and Enter marks done.  The
    // Add button has the focus (it was clicked); Tab follows the layout order.
    screen.key(key::KeyTab);  // Add -> Clear done
    screen.key(key::KeyTab);  // Clear done -> the list
    check(app.focused() == &ui.list, "Tab moves the focus to the list");
    screen.key(key::KeyUp);
    screen.key(key::KeyEnter);
    check(screen.contains("[x] buy milk"), "Enter on the selected task marks it done", screen.row(2));
    screen.clickText("Clear done");
    check(ui.list.items.size() == 1 && !screen.contains("buy milk"), "Clear done removes it");

    // A smaller window: the layout follows.
    screen.resize(30, 10);
    check(ui.list.bounds.width == 30 && screen.contains("Todo"), "resizing relays out the screen");

    // Global keys.
    screen.key(key::KeyTab);  // leave the text field so 'q' is not typed into it
    while (app.focused() == &ui.entry) screen.key(key::KeyTab);
    screen.key('q');
    check(app.quitting(), "q asks the app to quit");

    std::printf("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
