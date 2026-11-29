// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   examples/ui-dialogs.cpp
//
//  What this file does
//  -------------------
//  The three ready-made dialogs of App, one button each, plus a popup Menu
//  and notices:
//
//    app.message(title, text)               a box with OK
//    app.ask(title, label, initial, onOk,   one line of text; `validate`
//            hint, validate)                keeps it open with an error
//    app.confirm(title, text, onYes)        Yes / No (default: No)
//    app.notify(text, seconds, tone)        a short notice (toast)
//
//      ./bin/example-ui-dialogs
//
//  Click the buttons or press m / a / c / p.  Quitting (q, Esc, the Quit
//  button) asks for confirmation; Ctrl+C quits at once.
//
//  How it fits in
//  --------------
//  Dialogs are modal popups: while one is open it gets every key and the
//  rest of the screen is dimmed.  When it closes, the keyboard focus goes
//  back to where it was.  Results arrive in the callbacks, never as return
//  values: the program keeps running (timers, animations) meanwhile.
// ============================================================================
#include <cstdlib>
#include <string>

#include <graphicx/tui.h>

using namespace gfx::ui;

int main() {
    App app(gfx::theme("violet"));

    std::string name = "Ada";
    int age = 36;

    RichLabel intro("[b]Dialogs[/b]  [dim]- every button has a key, shown in brackets[/]");
    Button messageBtn("Message (m)"), askNameBtn("Ask name (a)"), askAgeBtn("Ask age"), confirmBtn("Confirm (c)"),
        menuBtn("Menu (p)"), quitBtn("Quit (q)");
    KeyValue result;
    result.setBorder(true, "Answers");
    Menu menu;  // a popup menu (opened by hand below)
    menu.title = "Menu";
    menu.addItem("Say hello", "h");
    menu.addItem("A warning notice");
    menu.addItem("An error notice");
    menu.addSeparator();
    menu.addItem("Quit", "q");

    auto refresh = [&]() {
        result.set("Name", name).set("Age", std::to_string(age));
    };
    refresh();

    // ---- message: just information.  onClose (optional) runs after OK.
    auto showMessage = [&]() {
        app.message("About", "Graphicx dialogs are modal: the rest of the screen waits until you answer.",
                    [&]() { app.notify("message closed"); });
    };

    // ---- ask: one line, with a hint under the field.
    auto askName = [&]() {
        app.ask("Your name", "Name:", name, [&](const std::string& s) {
            name = s;
            refresh();
            app.notify("Hello, " + s + "!", 3, Tone::Good);
        }, "Enter to accept, Esc to cancel");
    };

    // ---- ask with validation: return an error text to keep the dialog
    // open, or "" to accept.
    auto askAge = [&]() {
        app.ask("Your age", "Age:", std::to_string(age),
                [&](const std::string& s) {
                    age = std::atoi(s.c_str());
                    refresh();
                },
                "a whole number from 1 to 150",
                [](const std::string& s) -> std::string {
                    if (s.empty()) return "please type a number";
                    for (size_t i = 0; i < s.size(); ++i)
                        if (s[i] < '0' || s[i] > '9') return "digits only";
                    int v = std::atoi(s.c_str());
                    if (v < 1 || v > 150) return "must be between 1 and 150";
                    return "";  // fine
                });
    };

    // ---- confirm: onYes runs only on Yes; the button texts can change.
    auto confirmReset = [&]() {
        app.confirm("Reset", "Forget the name and the age?", [&]() {
            name = "Ada";
            age = 36;
            refresh();
            app.notify("Reset done", 3, Tone::Warn);
        }, "Reset", "Keep");
    };

    // ---- a popup Menu: place() it, then openPopup().  It closes itself
    // after a pick (onPick gets the item index) or on Esc / a click outside.
    auto openMenu = [&]() {
        menu.place(menuBtn.bounds.x, menuBtn.bounds.y + 1, app.screen());
        app.openPopup(menu);
    };
    menu.onPick = [&](int i) {
        if (i == 0) app.notify("Hello!", 3, Tone::Good);
        if (i == 1) app.notify("This is a warning", 3, Tone::Warn);
        if (i == 2) app.notify("Something went wrong", 3, Tone::Bad);
        if (i == 4) app.trigger("quit");
    };

    // ---- confirm before quitting.
    auto quit = [&]() { app.confirm("Quit", "Do you really want to leave?", [&]() { app.quit(); }, "Quit", "Stay"); };

    messageBtn.onPress = showMessage;
    askNameBtn.onPress = askName;
    askAgeBtn.onPress = askAge;
    confirmBtn.onPress = confirmReset;
    menuBtn.onPress = openMenu;
    quitBtn.onPress = quit;

    // Actions: each command once, with its keys.
    app.actions().add("message", "Message", showMessage).key('m');
    app.actions().add("ask", "Ask name", askName).key('a');
    app.actions().add("confirm", "Confirm", confirmReset).key('c');
    app.actions().add("menu", "Menu", openMenu).key('p');
    app.actions().add("quit", "Quit", quit).key('q').key(gfx::terminal::KeyEscape);

    app.setLayout(column()
                      .padding(1, 2, 1, 2)
                      .gap(1)
                      .add(intro, fixed(1))
                      .add(row().gap(1).add(messageBtn, fit()).add(askNameBtn, fit()).add(askAgeBtn, fit()), fixed(1))
                      .add(row().gap(1).add(confirmBtn, fit()).add(menuBtn, fit()).add(quitBtn, fit()), fixed(1))
                      .add(result, fixed(4))
                      .add(spacer()));
    app.run();
    return 0;
}
