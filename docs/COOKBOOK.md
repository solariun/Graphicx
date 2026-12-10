# Graphicx Cookbook: user interfaces

Short answers to "How do I ...?" for terminal interfaces built with
Graphicx. Each recipe has a few sentences, a snippet that compiles against
the real API, and a link to an example program that shows it working.

Every snippet assumes this at the top of the file:

```cpp
#include <graphicx/tui.h>      // the whole interface toolkit in one include
using namespace gfx::ui;        // App, Button, column(), fit() ...
```

Build and run the examples with `make examples`, then
`./bin/example-ui-<name>`. To build your own program:

```bash
make lib
c++ -std=c++11 -Igraphicx/include myapp.cpp graphicx/build/libgraphicx.a -o myapp
```

The tutorial is [GUIDE.md](GUIDE.md), every class is in
[REFERENCE.md](REFERENCE.md), pictures and drawing are in
[GRAPHICS.md](GRAPHICS.md), and custom widgets and internals in
[ADVANCED.md](ADVANCED.md).

## Contents

**Getting started**
1. [Make a complete app in ten lines](#1-make-a-complete-app-in-ten-lines)
2. [Quit with q, Esc, Ctrl+C or a button](#2-quit-with-q-esc-ctrlc-or-a-button)
3. [Lay out a header, a body and a status line](#3-lay-out-a-header-a-body-and-a-status-line)
4. [Make a two-pane layout that collapses on narrow screens](#4-make-a-two-pane-layout-that-collapses-on-narrow-screens)
5. [Switch pages with tabs](#5-switch-pages-with-tabs)
6. [Hide part of the screen](#6-hide-part-of-the-screen)

**Input**
7. [Make a settings form bound to variables](#7-make-a-settings-form-bound-to-variables)
8. [Validate input](#8-validate-input)
9. [Use dropdowns, spin boxes, check lists and other controls](#9-use-dropdowns-spin-boxes-check-lists-and-other-controls)
10. [Control focus and Tab order](#10-control-focus-and-tab-order)
11. [Disable a control](#11-disable-a-control)

**Commands, menus and dialogs**
12. [Give every keyboard shortcut a button too](#12-give-every-keyboard-shortcut-a-button-too)
13. [Make a menu bar / toolbar with drop-down menus](#13-make-a-menu-bar--toolbar-with-drop-down-menus)
14. [Open a popup menu on right-click](#14-open-a-popup-menu-on-right-click)
15. [Show a generated help screen](#15-show-a-generated-help-screen)
16. [Show a message, ask a question, confirm](#16-show-a-message-ask-a-question-confirm)
17. [Confirm before quitting](#17-confirm-before-quitting)
18. [Show a notification](#18-show-a-notification)

**Time and live data**
19. [Refresh something every second (timers)](#19-refresh-something-every-second-timers)
20. [Show a progress bar while working](#20-show-a-progress-bar-while-working)
21. [Show a log that follows the tail](#21-show-a-log-that-follows-the-tail)
22. [Colour text with markup](#22-colour-text-with-markup)
23. [Draw live charts](#23-draw-live-charts)
24. [Show a heatmap of a grid of values](#24-show-a-heatmap-of-a-grid-of-values)
25. [Show a spectrum and waterfall, tuned with the mouse](#25-show-a-spectrum-and-waterfall-tuned-with-the-mouse)

**Data views**
26. [Show a sortable table](#26-show-a-sortable-table)
27. [Show a tree (loaded lazily)](#27-show-a-tree-loaded-lazily)
28. [Show key / value details](#28-show-key--value-details)
29. [Scroll content taller than the screen](#29-scroll-content-taller-than-the-screen)

**Going further**
30. [Write your own widget](#30-write-your-own-widget)
31. [Handle the mouse](#31-handle-the-mouse)
32. [Change or make a theme](#32-change-or-make-a-theme)
33. [Support 256-colour terminals](#33-support-256-colour-terminals)
34. [Save a screenshot or a PNG report](#34-save-a-screenshot-or-a-png-report)
35. [Test an interface offscreen](#35-test-an-interface-offscreen)
36. [Run your own main loop](#36-run-your-own-main-loop)
37. [See or swallow every event](#37-see-or-swallow-every-event)

---

## Getting started

### 1. Make a complete app in ten lines

Make an `App`, some widgets (plain variables you own), a layout, then
`app.run()`. `run()` switches the terminal to full screen with the mouse on,
draws at 30 frames a second, and restores everything when it returns.

```cpp
int main() {
    App app;                                     // default theme "amber"
    Label hello("Hello from Graphicx!", gfx::Align::Center);
    Button quit("Quit");
    quit.onPress = [&]() { app.quit(); };
    app.setLayout(column().add(hello, flex()).add(quit, fit()));
    app.run();
}
```

Example: [ui-hello.cpp](../examples/ui-hello.cpp)

### 2. Quit with q, Esc, Ctrl+C or a button

Ctrl+C always ends `app.run()` cleanly (the terminal is restored). Other
keys are yours to choose: bind them, and give the same command a button.
A key reaches `bindKey` only when the focused widget did not use it, so
`q` typed into a text field is text, not "quit".

```cpp
Button quit("Quit");
quit.onPress = [&]() { app.quit(); };
app.bindKey('q', [&]() { app.quit(); });
app.bindKey(gfx::terminal::KeyEscape, [&]() { app.quit(); });
```

Examples: every interactive `ui-*` program.

### 3. Lay out a header, a body and a status line

`column()` stacks children top to bottom, `row()` left to right. Each child
gets a size along that axis: `fixed(n)` cells, `percent(p)`, `flex(share)`
(a share of what is left) or `fit()` (the widget's own preferred size).
Limit any size with `.atLeast(n)` / `.atMost(n)`. `gap(n)` puts space
between children, `padding(...)` around them. The layout is applied before
every frame, so it follows window resizes.

```cpp
Label title("My tool");
TextView log("Log");
KeyValue info;
StatusBar status;
app.setLayout(column()
                  .add(title, fixed(1))
                  .add(row().gap(1)
                           .add(log, flex(2))                 // two thirds
                           .add(info, flex(1).atLeast(24)),   // one third, never < 24
                       flex())
                  .add(status, fixed(1)));
```

To frame something, `framed(panel, content)` gives the `Panel` the whole
rectangle and the content its inside:

```cpp
Panel box("Settings");
app.setLayout(column().add(framed(box, Layout(form).padding(1, 2, 1, 2)), flex()));
```

Example: [ui-layout.cpp](../examples/ui-layout.cpp)

### 4. Make a two-pane layout that collapses on narrow screens

`responsive()` picks the first `when(minWidth, node)` that fits the width,
else `otherwise(node)`. Widgets on the branch not chosen get empty bounds:
they are neither drawn nor clicked. A widget may appear in several
branches.

```cpp
ListBox side;
TextView main("Main");
app.setLayout(responsive()
                  .when(90, row().gap(1).add(side, fixed(24)).add(main, flex()))
                  .otherwise(main));        // narrower than 90 columns: no sidebar
```

Examples: [ui-layout.cpp](../examples/ui-layout.cpp),
[ui-file-browser.cpp](../examples/ui-file-browser.cpp)

### 4b. Let the user resize two panes with the mouse

`split(splitter, first, second)` puts a `Splitter` bar between two panes;
dragging it moves the space from one to the other. `Splitter(true)` puts
them side by side. With `onBorder`, two framed panels share the line
between them and the bar is that line. Save `fraction` in `onChange`.

```cpp
Panel log("Log"), detail("Detail");
Splitter bar;                    // one above the other
bar.onBorder = true;             // drag the log's bottom border
bar.fraction = settings.number("split", 0.6);
bar.onChange = [&](double f) { settings.set("split", f); };
app.setLayout(split(bar, framed(log, Layout(logView)), framed(detail, Layout(detailView))));
```

### 5. Switch pages with tabs

`stack()` puts its children in the same place and shows one, chosen by the
function given to `page()` (read every frame). Tie it to a `Tabs` widget.

```cpp
Tabs tabs;
tabs.tabs = {"Grid", "Text", "Sizes"};
Layout pages = stack().add(gridPage).add(textPage).add(sizesPage)
                      .page([&]() { return tabs.selected; });
app.setLayout(column().add(tabs, fixed(1)).add(pages, flex()));
```

Closable tabs: `tabs.setClosable()` shows a × on every tab (Delete and
Ctrl+W close the selected one); `onClose(index)` tells you.

Examples: [ui-layout.cpp](../examples/ui-layout.cpp),
[ui-controls.cpp](../examples/ui-controls.cpp)

### 6. Hide part of the screen

A widget with `visible = false` takes no space in a layout. A whole branch
can be hidden with `showIf(condition)`; the rest of the layout grows into
the space.

```cpp
bool showHelp = true;
app.setLayout(column()
                  .add(body, flex())
                  .add(Layout(help).showIf([&]() { return showHelp; }), fixed(4)));
app.bindKey('h', [&]() { showHelp = !showHelp; });
```

Example: [ui-layout.cpp](../examples/ui-layout.cpp)

---

## Input

### 7. Make a settings form bound to variables

`Form` makes labelled fields, lays them out and BINDS each one to a
variable: an edit writes the variable at once, and a variable the program
changes shows in the field on the next frame. Consecutive buttons share a
row, and wrap onto the next row when they do not fit. `onChange` runs after any field changed its variable.

```cpp
std::string name = "radio";
int port = 8080, mode = 1;
double volume = 40;
bool logging = true;

Form form;
form.separator("Connection")
    .text("Name", &name)
    .number("Port", &port, 1, 65535)
    .choice("Mode", {"Slow", "Normal", "Fast"}, &mode)
    .separator("Sound")
    .slider("Volume", 0.0, 100.0, &volume, 1.0)
    .check("Logging", &logging)
    .note("Changes apply at once.")
    .button("Save", [&]() { app.notify("Saved", 3, Tone::Good); })
    .button("Quit", [&]() { app.quit(); });
form.onChange = [&]() { dirty = true; };
app.setLayout(column().add(form, flex()));
```

`form.widget("Port")` returns the field's widget (a `SpinBox*` here, as a
`Widget*`) for further changes; `form.focusField("Name")` focuses one.

Example: [ui-form.cpp](../examples/ui-form.cpp)

### 8. Validate input

Three levels:

- **Refuse characters as they are typed** with `TextInput::accept`, and
  limit the length with `maxLength`:

  ```cpp
  TextInput port("digits only");
  port.accept = [](std::uint32_t c) { return c >= '0' && c <= '9'; };
  port.maxLength = 5;
  port.onSubmit = [&](const std::string& s) { usePort(s); };   // Enter
  ```

- **Keep a dialog open until the answer is good**: `app.ask` takes a
  `validate` function that returns an error text, or `""` to accept.

  ```cpp
  app.ask("Your age", "Age:", "36",
          [&](const std::string& s) { age = std::atoi(s.c_str()); },
          "a whole number from 1 to 150",
          [](const std::string& s) -> std::string {
              int v = std::atoi(s.c_str());
              return v >= 1 && v <= 150 ? "" : "must be between 1 and 150";
          });
  ```

- **Let the control do it**: `SpinBox` and `Form::number` keep values
  between min and max and round them to `decimals`.

Examples: [ui-dialogs.cpp](../examples/ui-dialogs.cpp),
[ui-controls.cpp](../examples/ui-controls.cpp)

### 9. Use dropdowns, spin boxes, check lists and other controls

Each control has public fields you can read at any time and an `on...`
callback. All work with the keyboard and the mouse.

```cpp
Dropdown quality("Quality", {"Low", "Medium", "High"}, 1);
quality.onChange = [&](int i) { setQuality(i); };      // quality.value() == "Medium"

SpinBox ratio("Ratio", 0, 2, 1.25, 0.05);               // label, min, max, value, step
ratio.setDecimals(2);

Slider volume("Volume", 0, 100, 70);
volume.setStep(5).setOnChange([&](double v) { setVolume(v); });

Toggle mute("Mute");
mute.onChange = [&](bool on) { setMute(on); };

RadioGroup mode;
mode.setOptions({"Auto", "Manual", "Off"}).setSelected(0);
mode.vertical = true;                                   // (•) list instead of segments

CheckList features;
features.add("Logging", true).add("Metrics").add("Tracing");
features.selected = 0;                                  // highlight the first (default: none)
features.onChange = [&](int i, bool on) { enable(i, on); };
```

Example: [ui-controls.cpp](../examples/ui-controls.cpp)

### 10. Control focus and Tab order

The focused widget gets the keys first. Tab / Shift+Tab move through the
focusable, visible widgets **in the order they were added** (with
`setLayout`, the order of the layout tree); a click focuses what was
clicked. `add()` focuses the first focusable widget unless
`app.autoFocus = false`.

```cpp
app.focus(nameField);        // give it the keys now
app.focusNext();             // as Tab; focusNext(true) as Shift+Tab
if (app.focused() == &list) { /* ... */ }
app.clearFocus();            // no widget: keys go to bindings and actions
```

`clearFocus()` suits programs whose main view is not a widget (arrows tune
a radio). When a popup or dialog closes, the focus returns to where it was.
Toolbars do not take the focus when clicked (`focusOnClick()` is false).

Examples: [ui-spectrum.cpp](../examples/ui-spectrum.cpp),
[ui-testing.cpp](../examples/ui-testing.cpp)

### 11. Disable a control

A widget with `enabled = false` is drawn dimmed and gets no events. For
commands, give the action an `enabled` function instead: its key is
ignored and its menu entry dimmed while it returns false.

```cpp
mute.onChange = [&](bool on) { volume.enabled = !on; };

app.actions().add("delete", "Delete item", [&]() { removeSelected(); })
    .key(gfx::terminal::KeyDelete)
    .enabled([&]() { return list.selected >= 0; });
```

Examples: [ui-controls.cpp](../examples/ui-controls.cpp),
[ui-actions-menus.cpp](../examples/ui-actions-menus.cpp)

---

## Commands, menus and dialogs

### 12. Give every keyboard shortcut a button too

Write each command once as an **action** with an id, a label and keys.
Keys run it; toolbars and menus show it with its key; `app.trigger(id)`
runs it from code. A key reaches the actions after the focused widget and
`bindKey` declined it.

```cpp
app.actions().add("file.save", "Save", [&]() { save(); })
    .ctrlKey('s')
    .key(gfx::terminal::KeyF2);              // a second key
Toolbar toolbar;
toolbar.action("file.save");                 // a button labelled "Save"
Button saveButton("Save");
saveButton.onPress = [&]() { app.trigger("file.save"); };
```

Tip: some terminals use Ctrl+S / Ctrl+Q for flow control and never pass
them on; give such commands a second key (F2 above).

Examples: [ui-actions-menus.cpp](../examples/ui-actions-menus.cpp),
[ui-spectrum.cpp](../examples/ui-spectrum.cpp)

### 13. Make a menu bar / toolbar with drop-down menus

A `Toolbar` holds buttons for actions, plain buttons and drop-down menus of
action ids (`"-"` is a separator). Menus show labels, keys and ✓ marks
from the actions every time they open. On a narrow screen the toolbar
wraps onto more rows: give it `fit()` in a column.

```cpp
app.actions().add("view.grid", "Show grid", [&]() { grid = !grid; })
    .key('g').checked([&]() { return grid; });           // a ✓ while true
app.actions().add("view.reset", "Reset zoom", [&]() { zoom = 100; })
    .key('0').label([&]() { return "Reset zoom (" + std::to_string(zoom) + "%)"; });

Toolbar toolbar;
toolbar.menu("File ▾", {"file.new", "file.delete", "-", "app.quit"})
       .menu("View ▾", {"view.grid", "view.reset"})
       .action("file.new", "+ New")
       .button("About", [&]() { app.message("About", "My tool 1.0"); });
app.setLayout(column().add(toolbar, fit()).add(body, flex()));
```

Example: [ui-actions-menus.cpp](../examples/ui-actions-menus.cpp)

### 14. Open a popup menu on right-click

`fillMenu` fills any `Menu` from action ids; `place()` positions it (kept
on screen) and `openPopup()` shows it. Picking runs the action and closes
the menu; Esc or a click outside closes it too. Right-clicks that no widget
used arrive in `onUnhandled`.

```cpp
Menu context;
app.onUnhandled = [&](const Event& e) {
    namespace t = gfx::terminal;
    if (e.type == t::EventType::Mouse && e.button == t::MouseButton::Right &&
        e.action == t::MouseAction::Press) {
        fillMenu(context, app, {"file.new", "-", "view.grid", "app.quit"});
        context.place(e.x, e.y, app.screen());
        app.openPopup(context);
    }
};
```

A menu of your own items: `menu.addItem("Quit", "q")`, `menu.addSeparator()`,
then `menu.onPick = [&](int index) { ... };`.

Examples: [ui-actions-menus.cpp](../examples/ui-actions-menus.cpp),
[ui-dialogs.cpp](../examples/ui-dialogs.cpp)

### 15. Show a generated help screen

`app.actions().helpText()` lists every action with its keys, under its
group, in the order added. It is never out of date.

```cpp
app.actions().add("help", "Help", [&]() {
    app.message("Keys", app.actions().helpText());
}).key(gfx::terminal::KeyF1).group("Help");
```

Use `.group("View")` and `.help("a longer line")` on actions to organise
it, and `.keyText("Del, d")` to change how keys are written.

Example: [ui-actions-menus.cpp](../examples/ui-actions-menus.cpp)

### 16. Show a message, ask a question, confirm

The App has three ready-made modal dialogs. They return at once; the answer
arrives in a callback, so timers and animations keep running.

```cpp
app.message("Saved", "picture.png written");
app.ask("Go to", "Frequency:", "7074", [&](const std::string& s) { tune(s); },
        "in kHz");                                        // hint under the field
app.confirm("Reset", "Forget everything?", [&]() { reset(); }, "Reset", "Keep");
```

`confirm`'s default button is the "no" one, so Enter alone never destroys
anything. For your own dialog, use `Dialog` (buttons) or `InputDialog`,
`place()` it, then `app.openPopup(dialog, true)` (modal).

Example: [ui-dialogs.cpp](../examples/ui-dialogs.cpp)

### 17. Confirm before quitting

Make "quit" an action that asks first when there is something to lose, and
send every way of quitting through it.

```cpp
app.actions().add("quit", "Quit", [&]() {
    if (!dirty) app.quit();
    else app.confirm("Quit", "There are unsaved changes. Quit anyway?",
                     [&]() { app.quit(); }, "Quit", "Stay");
}).key('q').key(gfx::terminal::KeyEscape);
quitButton.onPress = [&]() { app.trigger("quit"); };
```

Ctrl+C still quits at once (it is the user's emergency exit).

Examples: [ui-form.cpp](../examples/ui-form.cpp),
[ui-dialogs.cpp](../examples/ui-dialogs.cpp)

### 18. Show a notification

`app.notify(text, seconds, tone)` shows a short message: at the left of a
`StatusBar` if the screen has one, otherwise as a toast at the bottom right.
The tone picks the colour (`Normal`, `Good`, `Warn`, `Bad`).

```cpp
app.notify("Settings saved", 3, Tone::Good);
app.notify("Disk almost full", 5, Tone::Warn);
if (app.noticeActive()) { /* still shown */ }
```

Examples: [ui-form.cpp](../examples/ui-form.cpp),
[ui-dialogs.cpp](../examples/ui-dialogs.cpp)

---

## Time and live data

### 19. Refresh something every second (timers)

`app.every(seconds, f)` runs `f` repeatedly, `app.after(seconds, f)` once;
both return an id for `cancelTimer(id)`. Timers run on the interface
thread just before a frame is drawn, so they may change any widget. Use
several timers at different rates.

```cpp
int clock = app.every(1.0, [&]() { status.clear(); status.addRight(timeNow()); });
app.every(0.1, [&]() { cpu.setValue(readCpu()); });     // fast meters
app.after(5.0, [&]() { app.notify("five seconds passed"); });
app.cancelTimer(clock);
```

For work once per frame, pass a tick to `run`: `app.run(30, [&]() { ... })`.

Examples: [ui-dashboard.cpp](../examples/ui-dashboard.cpp),
[ui-log-viewer.cpp](../examples/ui-log-viewer.cpp)

### 20. Show a progress bar while working

Never block the interface with a long loop: do the work in slices (a timer,
the tick of `run`, or your own loop) and move the `ProgressBar` (0..1). A
`Spinner` shows that something is happening.

```cpp
ProgressBar progress;
progress.label = "Copying";
size_t done = 0;
int job = app.every(0.01, [&]() {
    for (int k = 0; k < 100 && done < files.size(); ++k) copy(files[done++]);
    progress.setValue(double(done) / files.size());
    if (done == files.size()) {
        app.cancelTimer(job);
        app.notify("done", 3, Tone::Good);
    }
});
```

For work in another thread, keep the result in a variable guarded by a
mutex and copy it into the widgets from a timer; widgets are not
thread-safe.

Example: [ui-main-loop.cpp](../examples/ui-main-loop.cpp)

### 21. Show a log that follows the tail

`TextView` keeps text, wraps it, and follows the newest line until the user
scrolls up (wheel, arrows, PgUp); End or scrolling back down follows again.
`maxLines` / `maxBytes` drop the oldest text.

```cpp
TextView log("Log");
log.setMaxLines(2000).setPlaceholder("waiting...");
log.appendLine("[good]connected[/] to " + escapeRich(host));
if (!log.following()) status.addRight("scrolled (End follows)");
```

To filter, keep your own list of lines and `setText()` the matching ones
(see the example).

Example: [ui-log-viewer.cpp](../examples/ui-log-viewer.cpp)

### 22. Colour text with markup

RichText tags work in `TextView`, `RichLabel` and `drawRich`:
`[b]` `[i]` `[u]` `[s]` `[r]`, theme colours `[text]` `[dim]` `[accent]`
`[good]` `[warn]` `[bad]`, any colour `[#ff8800]`, `[/]` closes the last
tag, `[[` is a literal `[`. Unknown tags such as `[INFO]` stay as text.
Run text from outside through `escapeRich()` so its brackets show as is.

```cpp
RichLabel hint("[dim]Press[/] [accent]F1[/] [dim]for help[/]");
log.appendLine("[b][bad]ERROR[/][/b] " + escapeRich(message));
// In your own widget's draw():
drawRich(p, 1, 0, "[good]OK[/] 3 files", theme);
```

Examples: [ui-log-viewer.cpp](../examples/ui-log-viewer.cpp),
[ui-themes.cpp](../examples/ui-themes.cpp)

### 23. Draw live charts

Change the widgets' values from a timer; the next frame shows them.

```cpp
Gauge cpu;
cpu.setRange(0, 100).setZones(70, 90).setLabel("CPU").setUnits("%");
Sparkline load;
LevelMeter cores;
cores.setChannels({"core 0", "core 1"}).setRange(0, 100).setZones(70, 90);
Plot net;
net.setXRange(-60, 0).setYRange(0, 120);
Plot::Series rx = {std::vector<double>(120, 0.0), gfx::hex(0x40c0ff), true, true};  // y, colour, fill, useColor
net.series.push_back(rx);

app.every(0.5, [&]() {
    double c = readCpu();
    cpu.setValue(c);
    load.push(c);
    cores.set(0, c, std::to_string(int(c)) + "%");
    std::vector<double>& y = net.series[0].y;
    y.erase(y.begin());
    y.push_back(readNetwork());
});
```

`Plot` also has `markers` (vertical lines with a label), `bands` (shaded
x ranges), `formatX` / `formatY`, and an automatic y range
(`setAutoRange()`). `Gauge::Style::Arc` fills the arc instead of a needle;
`setReversed()` makes low values the bad ones (batteries).

Examples: [ui-dashboard.cpp](../examples/ui-dashboard.cpp),
[ui-charts.cpp](../examples/ui-charts.cpp)

### 24. Show a heatmap of a grid of values

`Heatmap` draws columns x rows of numbers as colours, two data rows per
character cell, with optional labels and a colour scale. Hover and click
tell you the data cell.

```cpp
Heatmap usage;
usage.setData(24, 7, values)                    // 24 columns, 7 rows, row by row
     .setRowLabels({"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"})
     .setRange(0, 100)
     .setShowScale()
     .setColormap(gfx::Colormap::Viridis);
usage.onClick = [&](int column, int row) { app.notify(std::to_string(usage.value(column, row))); };
```

Give a label to every column: labels that would overlap the previous one
are skipped, so the widget picks what fits.

Examples: [ui-charts.cpp](../examples/ui-charts.cpp),
[ui-dashboard.cpp](../examples/ui-dashboard.cpp)

### 25. Show a spectrum and waterfall, tuned with the mouse

`Plot::onMouse` gives the x value under the mouse for presses, drags and
the wheel; `Waterfall::onMouse` gives the position as a fraction 0..1.
Push one row per frame into the waterfall.

```cpp
spectrum.setXRange(7000, 7200);
spectrum.onMouse = [&](double x, double, const Event& e) {
    namespace t = gfx::terminal;
    if (e.button == t::MouseButton::WheelUp) tuned += 0.1;
    else if (e.action == t::MouseAction::Press || e.action == t::MouseAction::Drag) tuned = x;
};
waterfall.onMouse = [&](double f, const Event&) { tuned = 7000 + f * 200; };
app.run(30, [&]() {
    std::vector<float> row = measure();
    spectrum.series[0].y.assign(row.begin(), row.end());
    waterfall.addRow(row);
});
```

To line the waterfall up with the plot's data area, keep its `Layout`
handle and set its padding from `spectrum.plotArea()` each frame (see the
example).

Example: [ui-spectrum.cpp](../examples/ui-spectrum.cpp)

---

## Data views

### 26. Show a sortable table

Add columns (`width` > 0 fixed, 0 a share, -1 fit the contents) and fill
`rows`. A click on a header sorts by that column, a second click reverses
it (keys `<` `>` `/`). Numbers sort by value; give a column its own `less`
for anything else.

```cpp
Table files;
files.title = "Files";
files.addColumn("Name");
files.addColumn("Size", 10, gfx::Align::Right);
files.addColumn("Modified", 16);
files.columns[1].less = [](const std::string& a, const std::string& b) {
    return parseSize(a) < parseSize(b);           // "900 B" < "2.1 KB"
};
files.rows.push_back({"notes.txt", "2.1 KB", "2026-11-29 12:00"});
files.sortBy(0);                                  // keep sorted by name
files.onSelect = [&](int row) { showDetails(row); };
files.onActivate = [&](int row) { open(row); };    // Enter / click on the selected row
```

Example: [ui-file-browser.cpp](../examples/ui-file-browser.cpp)

### 27. Show a tree (loaded lazily)

Build trees with `add()` (returns the new child) and `leaf()` (returns the
same node). Each node carries an `id` and a `key` for your data. To load
children only when a node is opened, give it a placeholder child and
replace it in `onToggle`.

```cpp
TreeView tree;
tree.setBorder(true, "Folders");
TreeNode& top = tree.root.add("src", 0, "./src");
top.leaf("(loading)");
tree.onToggle = [&](TreeNode& n) {
    if (n.expanded && n.count() == 1 && n.child(0).label == "(loading)") {
        n.clear();
        for (const std::string& sub : subfolders(n.key)) n.add(sub, 0, n.key + "/" + sub).leaf("(loading)");
    }
};
tree.onSelect = [&](TreeNode& n) { showFolder(n.key); };
```

Example: [ui-file-browser.cpp](../examples/ui-file-browser.cpp)

### 28. Show key / value details

`KeyValue` lines up keys and values, wraps long values, and colours values
by tone. `set()` changes a value (or adds it), so it suits live updates.

```cpp
KeyValue info;
info.setBorder(true, "Details");
info.heading("Host").add("Name", "demo-server").add("Status", "online", Tone::Good);
info.set("CPU", "93 %", Tone::Bad);
```

Examples: [ui-dashboard.cpp](../examples/ui-dashboard.cpp),
[ui-controls.cpp](../examples/ui-controls.cpp)

### 29. Scroll content taller than the screen

`ScrollView` shows a window on a child widget given a virtual height, or on
lines drawn on demand. The wheel, the arrows and the scroll bar scroll it.
Do not also add the child to the App.

```cpp
ScrollView sv("Settings");
sv.setContent(form, 60);                       // the form is 60 rows tall

ScrollView big("Million lines");
big.setLines(1000000, [](Painter& p, int line, const gfx::Theme& t) {
    p.text(0, 0, "line " + std::to_string(line), t.text);
});
```

`Form` and `TextView` already scroll by themselves.

---

## Going further

### 30. Write your own widget

Derive from `Widget` and implement `draw()`; add `handle()`,
`focusable()` and `preferredSize()` as needed. `draw` gets a `Painter`
clipped to the widget (0, 0 is its top-left cell) and the theme: use the
theme's roles (`t.text`, `t.accent`, `t.focus` ...) so your widget follows
theme changes. For fine graphics, draw on a `DotCanvas` (2 x 4 braille
dots per cell) and `paint()` it.

```cpp
class HueBar : public Widget {
public:
    HueBar() : hue(40) {}
    double hue;
    bool focusable() const { return enabled; }
    Extent preferredSize(int availableWidth, int) const { return extent(availableWidth, 1); }
    void draw(Painter& p, const gfx::Theme& t, bool focused) {
        for (int x = 0; x < p.width(); ++x)
            p.put(x, 0, ' ', t.text, gfx::hsv(360.0 * x / std::max(1, p.width() - 1), 0.9, 1.0));
        int at = static_cast<int>(hue / 360 * (p.width() - 1));
        p.put(at, 0, 0x25BC /* ▼ */, focused ? t.focus : t.text, gfx::hsv(hue, 0.9, 1.0), Bold);
    }
    bool handle(const Event& e) {
        if (e.type == gfx::terminal::EventType::Mouse) {   // x, y are local to the widget
            hue = 360.0 * e.x / std::max(1, bounds.width - 1);
            return true;
        }
        if (e.isKey(gfx::terminal::KeyLeft)) { hue = std::max(0.0, hue - 10); return true; }
        if (e.isKey(gfx::terminal::KeyRight)) { hue = std::min(360.0, hue + 10); return true; }
        return false;                                       // not ours: Tab, q ... go on
    }
};
```

Put it in layouts like any widget. More in [ADVANCED.md](ADVANCED.md).

Example: [ui-custom-widget.cpp](../examples/ui-custom-widget.cpp)

### 31. Handle the mouse

`run()` turns the mouse on. A widget's `handle()` gets mouse events with
`x` / `y` local to its bounds; `button` is `Left`, `Middle`, `Right`,
`WheelUp` or `WheelDown`; `action` is `Press`, `Drag`, `Release` or `Move`.
After a press, the drags and the release go to the same widget, even
outside it, so dragging is easy:

```cpp
bool handle(const Event& e) {
    using namespace gfx::terminal;
    if (e.type != EventType::Mouse) return false;
    if (e.action == MouseAction::Press) startStroke(e.x, e.y);
    else if (e.action == MouseAction::Drag) continueStroke(e.x, e.y);
    else if (e.action == MouseAction::Release) endStroke();
    return true;
}
```

Without writing a widget: `Plot::onMouse`, `Waterfall::onMouse`,
`Heatmap::onClick` / `onHover`, `Panel::onTitleClick`, and
`App::onUnhandled` for clicks no widget used.

Examples: [ui-custom-widget.cpp](../examples/ui-custom-widget.cpp),
[ui-spectrum.cpp](../examples/ui-spectrum.cpp)

### 32. Change or make a theme

`gfx::themeNames()` lists the built-in themes; `app.setTheme()` switches
at any time and every widget follows on the next frame. A `Theme` is a
plain struct: copy one and change what you like.

```cpp
App app(gfx::theme("cyan"));
gfx::Theme mine = gfx::theme("blue");
mine.name = "my theme";
mine.accent = gfx::hex(0xff5fd7);
mine.focus = gfx::hex(0xff5fd7);
mine.colormap = gfx::Colormap::Hot;    // for plots, waterfalls, heatmaps
app.setTheme(mine);
```

Example: [ui-themes.cpp](../examples/ui-themes.cpp)

### 33. Support 256-colour terminals

The App sends 24-bit colour by default. For terminals without it (older
xterm, some multiplexers), send the nearest xterm-256 colours instead; the
program does not change otherwise.

```cpp
const char* ct = std::getenv("COLORTERM");
bool truecolor = ct && (std::string(ct) == "truecolor" || std::string(ct) == "24bit");
if (!truecolor) app.setColorMode(gfx::ColorMode::Palette256);
```

Examples: [ui-themes.cpp](../examples/ui-themes.cpp) and
[ui-main-loop.cpp](../examples/ui-main-loop.cpp) (run them with `256`).

### 34. Save a screenshot or a PNG report

`saveScreenshot` writes what the App drew last frame as a PNG (each cell
8 x 16 pixels by default); `screenshotWidget` returns one widget as an
`Image`. `ImageComposer` stacks a report: captions, text, images, and
plots / waterfalls redrawn at pixel resolution.

```cpp
std::string error;
if (!saveScreenshot(app, "screen.png", error)) app.notify(error, 4, Tone::Bad);

ScreenshotOptions big;
big.cellWidth = 12;
big.cellHeight = 24;
gfx::Image gauge = screenshotWidget(app, cpuGauge, big);
gfx::savePng("gauge.png", gauge, error);

ImageComposer report(900, app.theme());
report.caption("14.074 MHz USB", 20, "2026-11-29 12:00 UTC")
      .plot(spectrum, 220)
      .waterfall(waterfall, 240)     // needs waterfall.keepRows > 0 for full resolution
      .text("Decoded: CQ DX K1ABC", 2)
      .image(gauge, 160);
report.save("report.png", error);
```

No terminal is needed: `app.setScreenSize(100, 30)` and `app.frame(out)`
draw offscreen. A `Waterfall` draws each row at its width when the row is
added, so give it bounds (draw one frame) before pushing rows offscreen.

Example: [ui-screenshot.cpp](../examples/ui-screenshot.cpp)

### 35. Test an interface offscreen

`TestScreen` runs an App at a fixed size with a clock the test moves. It
sends keys, typing, clicks, drags and the wheel, draws a frame after each,
and reads the screen back as text and colours.

```cpp
App app;
TestScreen screen(app, 60, 16);     // make it before the widgets' timers
TodoScreen ui(app);                 // your interface, built by a function or struct
screen.frame();

screen.type("buy milk");
screen.key(gfx::terminal::KeyEnter);
assert(screen.contains("buy milk"));
assert(screen.clickText("Add"));    // clicks the middle of the text
screen.advance(2.5);                // timers run, notices expire
int x, y;
assert(screen.find("added", x, y) && screen.at(x, y).bg == app.theme().good);
```

Create the `TestScreen` before calling `app.every` / `app.after`: timers
made earlier are scheduled on the real clock, not the test's.

Example: [ui-testing.cpp](../examples/ui-testing.cpp)

### 36. Run your own main loop

`app.run()` is a loop of `readEvent` → `dispatch` and `frame` → `write`.
Write it yourself when the program must decide when to draw or has other
work in the loop.

```cpp
gfx::terminal::Session session;          // full screen until it goes out of scope
session.enableMouse(true);
std::string out;
while (!app.quitting() && !gfx::terminal::Session::interrupted()) {
    doSomeWork();                         // keep it short (a few ms)
    gfx::terminal::Event e;
    while (session.readEvent(e, 0)) app.dispatch(e);
    out.clear();
    app.frame(out);                       // timers, layout, drawing; only changed cells
    session.write(out);
}
```

Example: [ui-main-loop.cpp](../examples/ui-main-loop.cpp)

### 37. See or swallow every event

`app.eventFilter` sees every event before anything else; return true to
swallow it. Use it for global shortcuts that must win over the focused
widget, key recorders or debugging. `onUnhandled` sees only what nobody
used.

```cpp
app.eventFilter = [&](const Event& e) {
    if (e.isKey(gfx::terminal::KeyF12)) { app.trigger("screenshot"); return true; }
    return false;
};
```

---

## The examples

| Program | Shows |
|---|---|
| [ui-hello](../examples/ui-hello.cpp) | a complete app: label, buttons, layout, `run()` |
| [ui-form](../examples/ui-form.cpp) | `Form` bound to variables, save notice, confirm on quit |
| [ui-layout](../examples/ui-layout.cpp) | column, row, stack, grid, framed, responsive, showIf |
| [ui-dialogs](../examples/ui-dialogs.cpp) | message, ask with validation, confirm, popup menu |
| [ui-actions-menus](../examples/ui-actions-menus.cpp) | actions with keys, toolbar menus, right-click menu, help text |
| [ui-log-viewer](../examples/ui-log-viewer.cpp) | live `TextView` with markup, filtering, pause |
| [ui-dashboard](../examples/ui-dashboard.cpp) | gauges, meters, sparkline, plot, heatmap fed by timers |
| [ui-charts](../examples/ui-charts.cpp) | Plot markers / bands, BarChart, Heatmap, every Gauge style |
| [ui-file-browser](../examples/ui-file-browser.cpp) | lazy `TreeView`, sortable `Table`, `KeyValue` |
| [ui-controls](../examples/ui-controls.cpp) | every input control, closable tabs |
| [ui-custom-widget](../examples/ui-custom-widget.cpp) | two widgets from scratch: DotCanvas drawing, mouse drag |
| [ui-themes](../examples/ui-themes.cpp) | every theme live, a custom theme, 256 colours |
| [ui-screenshot](../examples/ui-screenshot.cpp) | PNG screenshots and a report, no terminal |
| [ui-testing](../examples/ui-testing.cpp) | `TestScreen` checks that print PASS / FAIL |
| [ui-spectrum](../examples/ui-spectrum.cpp) | SDR-style spectrum + waterfall + meter, mouse tuning |
| [ui-main-loop](../examples/ui-main-loop.cpp) | your own loop with `dispatch` / `frame`, work in slices |
