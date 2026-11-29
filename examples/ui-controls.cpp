// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   examples/ui-controls.cpp
//
//  What this file does
//  -------------------
//  Every input control, each wired to a callback, with the current values
//  shown live on the right:
//
//    Dropdown    a combo box with a popup list
//    SpinBox     a number with ◀ ▶ (type a value too)
//    Slider      a continuous value with a format function
//    Toggle      a check box
//    RadioGroup  segmented buttons (horizontal) and a vertical list
//    CheckList   a list of check boxes
//    TextInput   one line of text, here filtered to digits
//    Tabs        closable tabs (× / Delete / Ctrl+W); "+ Tab" adds one
//
//      ./bin/example-ui-controls
//
//  Keys: Tab / Shift+Tab move the focus (the order is the order of the
//  layout), arrows / Space / Enter work the focused control, the mouse
//  works everywhere (the wheel too).  q / Esc / Ctrl+C quit (q types in the
//  text field while it has the focus).
//
//  How it fits in
//  --------------
//  Button, Toggle, RadioGroup, Slider, TextInput and Tabs are in
//  widgets.h; Dropdown, SpinBox and CheckList in controls.h.  Each has
//  public fields (read them any time) and an on... callback.
// ============================================================================
#include <cstdio>
#include <string>
#include <vector>

#include <graphicx/tui.h>

using namespace gfx::ui;

int main() {
    App app(gfx::theme("lime"));

    Dropdown quality("Quality", {"Low", "Medium", "High", "Ultra"}, 2);
    SpinBox threads("Threads", 1, 64, 8);
    SpinBox ratio("Ratio", 0, 2, 1.25, 0.05);
    ratio.setDecimals(2);
    Slider volume("Volume", 0, 100, 70);
    volume.setStep(5).setFormat([](double v) {
        char b[16];
        std::snprintf(b, sizeof(b), "%3.0f %%", v);
        return std::string(b);
    });
    Toggle mute("Mute");
    RadioGroup mode;
    mode.setOptions({"Auto", "Manual", "Off"}).setSelected(0);
    RadioGroup align;
    align.setOptions({"Left", "Center", "Right"}).setSelected(1);
    align.vertical = true;  // (•) list
    CheckList features;
    features.add("Logging", true).add("Metrics").add("Tracing").add("Experimental");
    features.items[3].disabled = true;  // shown dim, cannot be toggled
    features.setBorder(true, "Features");
    features.selected = 0;  // the highlight starts on the first item (default -1: none)
    TextInput port("digits only");
    port.label = "Port";
    port.accept = [](std::uint32_t c) { return c >= '0' && c <= '9'; };  // filter typed characters
    port.maxLength = 5;
    port.setText("8080");

    Tabs tabs;
    tabs.tabs = {"main.cpp", "app.h", "README.md"};
    tabs.setClosable();
    int opened = 0;
    Button addTab("+ Tab");
    addTab.onPress = [&]() {
        tabs.tabs.push_back("new " + std::to_string(++opened));
        tabs.selected = static_cast<int>(tabs.tabs.size()) - 1;
    };
    tabs.setOnClose([&](int) { app.notify("tab closed", 2); });
    Label tabBody;
    tabBody.setAlign(gfx::Align::Center);

    Button quit("Quit");
    quit.onPress = [&]() { app.quit(); };

    // The live values.
    KeyValue values;
    values.setBorder(true, "Values");
    std::string lastEvent = "-";

    // Callbacks: each control says what changed.
    quality.onChange = [&](int i) { lastEvent = "quality -> " + quality.options[static_cast<size_t>(i)]; };
    threads.onChange = [&](double v) { lastEvent = "threads -> " + std::to_string(static_cast<int>(v)); };
    ratio.onChange = [&](double) { lastEvent = "ratio -> " + ratio.text(); };
    volume.onChange = [&](double) { lastEvent = "volume changed"; };
    mute.onChange = [&](bool on) {
        lastEvent = on ? "muted" : "unmuted";
        volume.enabled = !on;  // a disabled widget is dimmed and gets no events
    };
    mode.onChange = [&](int i) { lastEvent = "mode -> " + mode.options[static_cast<size_t>(i)]; };
    align.onChange = [&](int i) { lastEvent = "align -> " + align.options[static_cast<size_t>(i)]; };
    features.onChange = [&](int i, bool on) {
        lastEvent = features.items[static_cast<size_t>(i)].text + (on ? " on" : " off");
    };
    port.onSubmit = [&](const std::string& s) { app.notify("port set to " + s, 2, Tone::Good); };
    tabs.onChange = [&](int i) { lastEvent = "tab -> " + tabs.tabs[static_cast<size_t>(i)]; };

    app.bindKey('q', [&]() { app.quit(); });
    app.bindKey(gfx::terminal::KeyEscape, [&]() { app.quit(); });

    Panel controlsBox("Controls"), tabsBox("Tabs");
    Layout controls = column()
                          .padding(1, 2, 1, 2)
                          .gap(1)
                          // In a column every child gets the whole width; a row with
                          // fit() keeps a control as wide as it wants to be.
                          .add(row().add(quality, fit()), fixed(1))
                          .add(row().gap(3).add(threads, fit()).add(ratio, fit()), fixed(1))
                          .add(volume, fixed(1))
                          .add(mute, fixed(1))
                          .add(mode, fixed(1))
                          .add(row().gap(2).add(align, fixed(14)).add(features, flex()), fixed(6))
                          .add(row().add(port, fixed(20)), fixed(1))
                          .add(row().add(quit, fit()), fixed(1));

    app.setLayout(column().add(
        row()
            .gap(1)
            .add(column()
                     .add(framed(controlsBox, controls), flex())
                     .add(framed(tabsBox, column()
                                              .padding(0, 1, 0, 1)
                                              .add(row().gap(1).add(tabs, flex()).add(addTab, fit()), fixed(1))
                                              .add(tabBody, flex())),
                          fixed(6)),
                 flex(3))
            .add(values, flex(2)),
        flex()));
    app.focus(quality);

    app.run(30, [&]() {
        tabBody.text = tabs.tabs.empty() ? "(no tabs: press + Tab)"
                                         : "contents of " + tabs.tabs[static_cast<size_t>(tabs.selected)];
        std::string checked;
        std::vector<int> on = features.checkedIndices();
        for (size_t i = 0; i < on.size(); ++i) checked += (i ? ", " : "") + features.items[static_cast<size_t>(on[i])].text;
        values.clear();
        values.heading("Current values")
            .add("quality", quality.value())
            .add("threads", threads.text())
            .add("ratio", ratio.text())
            .add("volume", volume.format(volume.value), volume.enabled ? Tone::Normal : Tone::Warn)
            .add("mute", mute.checked ? "yes" : "no")
            .add("mode", mode.options[static_cast<size_t>(mode.selected)])
            .add("align", align.options[static_cast<size_t>(align.selected)])
            .add("features", checked.empty() ? "(none)" : checked)
            .add("port", port.text)
            .add("tabs", std::to_string(tabs.tabs.size()))
            .heading("Last event")
            .add("event", lastEvent, Tone::Good);
    });
    return 0;
}
