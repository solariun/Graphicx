// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   examples/ui-form.cpp
//
//  What this file does
//  -------------------
//  A settings screen made with gfx::ui::Form.  Every field is BOUND to an
//  ordinary C++ variable: editing the field writes the variable at once,
//  and when the program changes a variable the field shows it on the next
//  frame.  The panel on the right prints the variables live so you can see
//  the binding work.  Save shows a notice (app.notify) in the status bar;
//  Quit asks for confirmation when there are unsaved changes.
//
//      ./bin/example-ui-form
//
//  Keys: Tab / Shift+Tab or Up / Down move between fields, Left / Right
//  change numbers, sliders and choices, Space toggles, Enter presses
//  buttons.  r resets the values (from the program, not the form), F2 (or Ctrl+S)
//  saves, Esc or Ctrl+C quit.  The mouse works on every field.
//
//  How it fits in
//  --------------
//  Form (form.h) is one widget that lays out and owns its fields.  The
//  values panel is a KeyValue (controls.h), refreshed by a timer
//  (App::every).  Notices go to the StatusBar (widgets.h).
// ============================================================================
#include <cstdio>
#include <string>

#include <graphicx/tui.h>

using namespace gfx::ui;

// The program's settings: plain variables, nothing Graphicx-specific.
struct Settings {
    std::string name;
    std::string host;
    int port;
    int mode;  // index into the "Mode" choices
    double volume;
    double gain;
    bool logging;
    bool dark;
};

static Settings defaults() {
    Settings s;
    s.name = "my radio";
    s.host = "localhost";
    s.port = 8080;
    s.mode = 1;
    s.volume = 40;
    s.gain = 1.5;
    s.logging = true;
    s.dark = true;
    return s;
}

static std::string number(double v, const char* format) {
    char b[32];
    std::snprintf(b, sizeof(b), format, v);
    return b;
}

int main() {
    App app(gfx::theme("cyan"));
    Settings s = defaults();
    bool dirty = false;  // changed since the last save?
    const std::vector<std::string> modes = {"Slow", "Normal", "Fast"};

    // What the buttons and the keys do (written once, used twice).
    auto save = [&]() {
        dirty = false;
        app.notify("Settings saved", 3, Tone::Good);
    };
    auto reset = [&]() {
        s = defaults();  // the form shows the new values on the next frame
        dirty = true;
        app.notify("Defaults restored", 3, Tone::Warn);
    };

    // ---- the form: one call per field, each with a pointer to its variable.
    Form form;
    form.separator("Connection")
        .text("Name", &s.name, "a name for this station")
        .text("Host", &s.host)
        .number("Port", &s.port, 1, 65535)
        .choice("Mode", modes, &s.mode)
        .separator("Sound")
        .slider("Volume", 0.0, 100.0, &s.volume, 1.0)
        .number("Gain", &s.gain, 0.0, 10.0, 0.1, 1)  // 0.1 steps, 1 decimal
        .check("Logging", &s.logging)
        .check("Dark mode", &s.dark)
        .note("Changes apply at once; Save only clears the 'modified' mark.")
        .separator()
        .button("Save", save)  // consecutive buttons share one row
        .button("Reset", reset)
        .button("Quit", [&]() { app.trigger("quit"); });
    form.setFieldWidth(36);
    // Called after any field wrote its variable.
    form.onChange = [&]() { dirty = true; };

    // ---- the live view of the variables.
    KeyValue values;
    values.setBorder(true, "Variables");
    auto showValues = [&]() {
        values.set("name", "\"" + s.name + "\"");
        values.set("host", "\"" + s.host + "\"");
        values.set("port", std::to_string(s.port));
        values.set("mode", std::to_string(s.mode) + " (" + modes[static_cast<size_t>(s.mode)] + ")");
        values.set("volume", number(s.volume, "%.0f"));
        values.set("gain", number(s.gain, "%.1f"));
        values.set("logging", s.logging ? "true" : "false", s.logging ? Tone::Good : Tone::Bad);
        values.set("dark", s.dark ? "true" : "false");
        values.set("state", dirty ? "modified" : "saved", dirty ? Tone::Warn : Tone::Good);
    };
    showValues();
    app.every(0.1, showValues);  // ten times a second is plenty

    StatusBar status;  // notices (app.notify) appear at its left
    status.addRight("Tab move  ←/→ change  F2 save  Esc quit");

    Panel frame("Settings");

    // ---- actions: commands with keys (Ctrl+S, Esc).  "quit" asks first
    // when something is unsaved.
    app.actions().add("save", "Save", save).ctrlKey('s').key(gfx::terminal::KeyF2);
    app.actions().add("reset", "Reset", reset).key('r');
    app.actions().add("quit", "Quit", [&]() {
        if (!dirty) app.quit();
        else app.confirm("Quit", "There are unsaved changes. Quit anyway?", [&]() { app.quit(); }, "Quit", "Stay");
    }).key(gfx::terminal::KeyEscape);

    // ---- layout: the framed form on the left, the values on the right.
    app.setLayout(column()
                      .add(row()
                               .gap(1)
                               .add(framed(frame, Layout(form).padding(1, 2, 0, 2)), flex(2))
                               .add(values, flex(1).atLeast(26)),
                           flex())
                      .add(status, fixed(1)));
    app.run();
    return 0;
}
