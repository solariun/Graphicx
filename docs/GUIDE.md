# Graphicx Guide

This guide teaches you to build terminal programs with Graphicx, one small
step at a time. Every step is a complete program. Type it (or copy it),
build it, run it, then change it and see what happens.

You need a C++11 compiler and a terminal on macOS or Linux. You do not need
to know anything about terminals.

When you want more:

- [REFERENCE.md](REFERENCE.md) lists every class, function and field.
- [ADVANCED.md](ADVANCED.md) explains how things work inside, and how to
  write your own widgets.
- [GRAPHICS.md](GRAPHICS.md) is about pictures, drawing and animation.
- [COOKBOOK.md](COOKBOOK.md) has short recipes for common jobs.
- The `examples/` folder has bigger programs (built with `make examples`).

## Contents

0. [Building the programs](#0-building-the-programs)
1. [Your first app](#1-your-first-app)
2. [A tour of the widgets](#2-a-tour-of-the-widgets)
3. [A settings form bound to your variables](#3-a-settings-form-bound-to-your-variables)
4. [Layouts instead of coordinates](#4-layouts-instead-of-coordinates)
5. [Themes and colours](#5-themes-and-colours)
6. [Dialogs and notices](#6-dialogs-and-notices)
7. [Actions, keys, menus and the toolbar](#7-actions-keys-menus-and-the-toolbar)
8. [Timers and live data](#8-timers-and-live-data)
9. [Charts](#9-charts)
10. [Pictures](#10-pictures)
11. [Screenshots and PNG reports](#11-screenshots-and-png-reports)
12. [A complete dashboard](#12-a-complete-dashboard)
13. [Where to go next](#13-where-to-go-next)

---

## 0. Building the programs

Build the library once, in the Graphicx folder:

```bash
make lib            # creates build/libgraphicx.a
```

Then build any program of this guide like this (replace `GRAPHICX` with the
path of the Graphicx folder):

```bash
c++ -std=c++11 -IGRAPHICX/include hello.cpp GRAPHICX/build/libgraphicx.a -o hello
./hello
```

Every program starts with one line:

```cpp
#include <graphicx/tui.h>
```

`tui.h` brings in the whole interface toolkit at once. (Big programs can
include only the headers they use; [REFERENCE.md](REFERENCE.md) says which
header holds what.)

Two names you will see everywhere:

- `gfx` is the namespace of the whole library: colours (`gfx::Rgb`,
  `gfx::hex`), rectangles (`gfx::rect`), themes (`gfx::theme`), pictures
  (`gfx::Image`).
- `gfx::ui` is the namespace of the interface: the `App` and the widgets.
  Most programs write `using namespace gfx::ui;` so they can say `Button`
  instead of `gfx::ui::Button`.

---

## 1. Your first app

```cpp
#include <graphicx/tui.h>

int main() {
    gfx::ui::App app;                              // the program: screen, keys, mouse
    gfx::ui::Label hello("Hello from Graphicx!");  // a line of text
    gfx::ui::Button quit("Quit");                  // a button you can click
    quit.onPress = [&]() { app.quit(); };          // what the button does
    hello.bounds = gfx::rect(2, 1, 30, 1);         // x, y, width, height, in cells
    quit.bounds = gfx::rect(2, 3, 10, 1);
    app.add(hello);
    app.add(quit);
    app.run();                                     // until app.quit() or Ctrl+C
}
```

Run it. You see a line of text and a button. Click the button with the
mouse, or press Enter (the button has the keyboard *focus*), and the program
ends. Ctrl+C also ends it.

What each part does:

- **`App`** is your program's window. It owns the screen, reads the keyboard
  and the mouse, and draws everything about 30 times a second.
- **A widget** is one thing on the screen: a `Label` shows text, a `Button`
  can be pressed. You create widgets as normal variables. The App does not
  copy or own them; it only remembers where they are. So they must live as
  long as the App runs (here: until the end of `main`).
- **`onPress`** is a function the button calls when it is pressed. The
  `[&]() { ... }` is a C++ *lambda*: a small function written in place. The
  `&` lets it use the variables around it, like `app`.
- **`bounds`** is where a widget is, in *cells*. A cell is one character
  position of the terminal. `gfx::rect(2, 3, 10, 1)` means: 2 cells from
  the left, 3 rows from the top, 10 cells wide, 1 row tall. (0, 0) is the
  top-left corner.
- **`app.add(widget)`** puts a widget on the screen. Widgets added later are
  drawn on top.
- **`app.run()`** switches the terminal to full-screen mode, turns the mouse
  on, and runs until something calls `app.quit()`. When it returns, your
  terminal is exactly as it was before.

Try this: change the label's text, move the button with its `bounds`, add a
second button.

The program in `examples/ui-hello.cpp` is a slightly bigger version of this
one.

---

## 2. A tour of the widgets

Graphicx has about 40 widgets. This program shows the ones you will use
most. It also uses `column()`, which stacks widgets from top to bottom; step
4 explains it fully. For now, read `.add(widget, fixed(1))` as "the next
widget, one row tall".

```cpp
#include <graphicx/tui.h>
#include <cmath>
#include <string>
#include <vector>

using namespace gfx::ui;

int main() {
    App app;

    Label title("Widgets tour   (Tab: next widget, q: quit)");
    title.setAttrs(Bold);

    Button hello("Say hello");
    Label answer("");
    hello.onPress = [&]() { answer.setText("Hello to you too!"); };

    Toggle sound("Sound", true);

    Slider volume("Volume", 0, 100, 40);
    volume.setStep(5).setFormat([](double v) { return std::to_string(static_cast<int>(v)) + " %"; });

    TextInput name("type your name");
    name.label = "Name:";

    ListBox fruit;
    fruit.setItems({"Apple", "Banana", "Cherry", "Grape"});
    fruit.border = true;
    fruit.title = "Fruit";
    fruit.selected = 0;

    Meter level;
    level.setLabel("CPU").setRange(0, 100).setZones(70, 90);

    ProgressBar progress;
    progress.label = "Copying ";

    Plot wave;
    wave.setXRange(0, 10).setYRange(-1, 1);
    std::vector<double> sine;
    for (int i = 0; i < 200; ++i) sine.push_back(std::sin(i * 0.05));
    wave.series.push_back(Plot::Series(sine, gfx::hex(0x40d0ff)));  // values, colour

    app.setLayout(column().padding(1).gap(1)
                      .add(title, fixed(1))
                      .add(row().gap(2).add(hello, fit()).add(answer, flex()), fixed(1))
                      .add(sound, fixed(1))
                      .add(volume, fixed(1))
                      .add(name, fixed(1))
                      .add(row().gap(2).add(fruit, fixed(20)).add(wave, flex()), flex())
                      .add(level, fixed(1))
                      .add(progress, fixed(1)));
    app.bindKey('q', [&]() { app.quit(); });

    double t = 0;
    app.run(30, [&]() {                       // runs before every frame
        t += 1.0 / 30;
        level.update(50 + 45 * std::sin(t));  // moves the bar, keeps a peak mark
        progress.value = std::fmod(t / 10, 1.0);
    });
}
```

Press **Tab** to move the keyboard focus from widget to widget
(**Shift+Tab** goes back). The focused widget is highlighted. Everything also
works with the mouse: click, drag the slider, turn the wheel over it.

The widgets in this program:

| Widget | What it is | The fields you use most |
|--------|------------|-------------------------|
| `Label` | one line of text (or several with `setWrap()`) | `text`, `setText()`, `setAttrs(Bold)`, `setColor()` |
| `Button` | a button: Enter, Space or a click | `label`, `onPress` |
| `Toggle` | a check box `[✔] Sound` | `checked`, `onChange(bool)` |
| `Slider` | a value you drag or move with ←/→ | `min`, `max`, `value`, `setStep()`, `setFormat()`, `onChange(double)` |
| `TextInput` | a one-line text field | `text`, `placeholder`, `label`, `onSubmit`, `onChange` |
| `ListBox` | a scrolling list | `setItems()`, `selected`, `onSelect`, `onActivate` |
| `Meter` | a level bar with colour zones and a peak mark | `setRange()`, `setZones()`, `update(value)` |
| `ProgressBar` | a progress bar, value 0 to 1 | `value`, `label` |
| `Plot` | a line chart with axes and a grid | `series`, `setXRange()`, `setYRange()` |

New ideas in this step:

- **Setters chain.** `volume.setStep(5).setFormat(...)` calls two setters in
  one statement: every `setXxx()` returns the widget itself. You can also
  set the public fields directly: `name.label = "Name:";`. Both do the same.
- **`app.bindKey('q', ...)`** runs a function when a key is pressed. Keys go
  to the focused widget first, so while you type in the name field, `q` is
  just a letter. Press Tab to leave the field, then `q` quits.
- **The `run` tick.** `app.run(30, [&]() { ... })` draws 30 frames per
  second and calls your function before each one. It is the simplest place
  to update values. (Step 8 shows timers, which are often better.)
- **A plot series** is a list of y values spread evenly from `xMin` to
  `xMax`. `Plot::Series(values, colour)` draws them in that colour;
  `Plot::Series(values)` uses the theme's accent colour, and
  `Plot::Series(values, true)` fills the area under the line.
- **Tooltips.** Every widget has a `tooltip` field. While the widget has
  the focus, a `StatusBar` shows it at its right (step 12 does this).

More widgets you can try: `RadioGroup` (one of several choices), `Tabs`,
`Table` (sortable columns), `Dropdown`, `SpinBox`, `CheckList`, `TreeView`,
`KeyValue`, `TextView` (a scrolling log), `Led`, `Spinner`, `BigText`,
`BarChart`, `Sparkline`. [REFERENCE.md](REFERENCE.md) has a short example
for each, and `examples/ui-controls.cpp` shows most of them.

---

## 3. A settings form bound to your variables

Most programs have settings. A `Form` makes a settings screen from your
variables in a few lines: each field is *bound* to one variable. When the
user edits a field, the variable changes at once. When your program changes
a variable, the field shows the new value on the next frame.

```cpp
#include <graphicx/tui.h>
#include <string>

using namespace gfx::ui;

int main() {
    // The program's settings: plain variables.
    std::string server = "radio.local";
    int port = 8080;
    int mode = 0;
    double volume = 40;
    bool autoConnect = true;

    App app;
    Form form;
    form.separator("Connection")
        .text("Server", &server, "host name")
        .number("Port", &port, 1, 65535)
        .choice("Mode", {"Fast", "Safe", "Quiet"}, &mode)
        .check("Connect at start", &autoConnect)
        .separator("Sound")
        .slider("Volume", 0, 100, &volume, 1)
        .note("Every change is written to the variable at once.")
        .button("Save", [&]() {
            app.notify("Saved: " + server + ":" + std::to_string(port), 3, Tone::Good);
        })
        .button("Quit", [&]() { app.quit(); });

    StatusBar status;
    status.addRight("Tab / arrows move, Enter edits");

    app.setLayout(column()
                      .add(form, flex())
                      .add(status, fixed(1)));
    app.run();
}
```

Each line adds one field:

| Call | Field | Bound to |
|------|-------|----------|
| `text(label, &string, placeholder)` | a text field | `std::string` |
| `number(label, &int, min, max)` | a number with ◀ ▶ arrows | `int` (or `double`, with decimals) |
| `choice(label, {options}, &int)` | a drop-down list | the index of the chosen option |
| `check(label, &bool)` | a check box | `bool` |
| `slider(label, min, max, &double, step)` | a slider | `double` (or `int`) |
| `separator(title)` | a section title | |
| `section(title, open)` | a collapsible section (▼ / ▶, a click folds it) | `form.section("Advanced", false)` |
| `note(text)` | a dim help text | |
| `button(label, function)` | a button (buttons in a row share one line) | |

Keys: Tab and ↑/↓ move between fields; ←/→ change numbers, sliders and
choices; Enter or Space opens a choice; typing a digit in a number field
edits it directly. Everything works with the mouse too, and a click on a
label focuses its field.

Two more useful things:

- `form.onChange = [&]() { ... };` runs after any field changed a variable
  (for example, to save the settings).
- The variables must live at least as long as the Form (here, both live
  until the end of `main`).

**Notices.** `app.notify(text, seconds, tone)` shows a short message for a
few seconds. Because this program has a `StatusBar`, the notice appears at
its left. Without a status bar it appears as a small box at the bottom
right. Step 6 says more.

See also `examples/ui-form.cpp`.

---

## 4. Layouts instead of coordinates

Setting `bounds` by hand (step 1) works, but the window can have any size,
and it can change while the program runs. A **layout** describes *how*
widgets share the space, once. The App recomputes every position each frame,
so everything follows the window.

```cpp
#include <graphicx/tui.h>

using namespace gfx::ui;

int main() {
    App app;

    Label title("Layouts   (d: details on/off, q: quit)", gfx::Align::Center);
    title.setAttrs(Bold);

    Panel navPanel("Pages"), mainPanel("Content"), infoPanel("Details");

    ListBox pages;
    pages.setItems({"Overview", "Settings", "About"});
    pages.selected = 0;

    Label overview("This is the overview page.");
    Label settings("Settings would go here.");
    Label about("Graphicx guide, step 4.");

    Label details("Make the window narrower than 70 columns: "
                  "the panels stack top to bottom.");
    details.setWrap();

    StatusBar status;
    status.addLeft("Layouts are recomputed every frame");

    bool showDetails = true;

    // A stack shows one child: the one the list has selected.
    Layout content = stack().add(overview).add(settings).add(about)
                         .page([&]() { return pages.selected; });
    Layout nav = framed(navPanel, column().add(pages));
    Layout body = framed(mainPanel, content);
    Layout info = framed(infoPanel, column().add(details)).showIf([&]() { return showDetails; });

    app.setLayout(
        column()
            .add(title, fixed(1))
            .add(responsive()
                     .when(70, row().gap(1)                  // wide screens
                                   .add(nav, fixed(20))
                                   .add(body, flex(2))
                                   .add(info, flex(1)))
                     .otherwise(column()                     // narrow screens
                                    .add(nav, fixed(5))
                                    .add(body, flex())
                                    .add(info, fixed(5))),
                 flex())
            .add(status, fixed(1)));

    app.bindKey('d', [&]() { showDetails = !showDetails; });
    app.bindKey('q', [&]() { app.quit(); });
    app.run();
}
```

Make the window wider and narrower while it runs, and press `d`.

### Containers

| Function | Children are placed |
|----------|---------------------|
| `column()` | top to bottom |
| `row()` | left to right |
| `framed(panel, inner)` | the `Panel` draws a frame; `inner` goes inside it |
| `stack()` | on top of each other, only one shown: `.page(function)` picks which |
| `responsive()` | `.when(minWidth, layout)` ... `.otherwise(layout)`: the first one that fits the width |
| `grid(n)` | in `n` equal columns, row by row |
| `overlay()` | all in the same rectangle (layers) |
| `spacer()` | nothing: empty space |

You add children with `.add(child, size)`. A child is a widget or another
layout, so layouts nest.

### Sizes

The size says how much room a child gets along the container's direction
(height in a `column`, width in a `row`):

| Size | Meaning |
|------|---------|
| `fixed(n)` | exactly `n` cells |
| `percent(p)` | `p` % of the space |
| `fit()` | what the widget asks for (its *preferred size*: a label its text, a button its label, a form its fields ...) |
| `flex(share)` | a share of what is left after the others. `flex()` is `flex(1)`; `flex(2)` gets twice as much as `flex(1)` |

Leave the size out and you get `flex()`. Any size can have limits:
`flex().atMost(40)`, `fit().atLeast(3)`.

### Spacing and conditions

- `.gap(n)`: `n` empty cells between the children.
- `.padding(n)`: `n` empty cells inside the edges (or
  `.padding(top, right, bottom, left)`).
- `.showIf(function)`: the part disappears while the function returns
  false, and the others take its room. Here, `d` hides the details panel.
- A widget whose `visible` field is false also disappears.

Widgets that are not shown (other pages of a stack, the other choice of a
`responsive`, hidden parts) get empty bounds: they are not drawn and the
mouse cannot reach them.

`app.setLayout(root)` also adds every widget of the tree to the App, so you
do not call `app.add()` for them.

See also `examples/ui-layout.cpp`, and [ADVANCED.md](ADVANCED.md#the-layout-engine)
for the exact rules.

---

## 5. Themes and colours

Every widget takes its colours from the App's **theme**. Change the theme
and the whole program changes with it.

```cpp
#include <graphicx/tui.h>
#include <string>
#include <vector>

using namespace gfx::ui;

int main() {
    std::vector<std::string> names = gfx::themeNames();  // "amber", "orange", ...
    size_t current = 0;

    App app(gfx::theme(names[current]));

    RichLabel intro("[b]Themes[/b]   [accent]t[/] next theme   [accent]c[/] custom theme   [accent]q[/] quit");
    RichLabel roles("Theme colours by role: [text]text[/] [dim]dim[/] [accent]accent[/] "
                    "[good]good[/] [warn]warn[/] [bad]bad[/]");
    RichLabel styles("Styles: [b]bold[/b] [i]italic[/i] [u]underline[/u] [s]strike[/s] "
                     "[r] reverse [/r] [#ff8800]any colour #ff8800[/] [[brackets]");
    Label name;
    Slider slider("Slider", 0, 10, 7);
    Toggle toggle("Toggle", true);
    Meter meter;
    meter.setLabel("Meter").setRange(0, 100).setZones(60, 85);
    meter.value = 75;
    Button custom("Make my own theme");

    custom.onPress = [&]() {
        gfx::Theme mine = gfx::theme("blue");  // start from a built-in one
        mine.name = "mine";
        mine.accent = gfx::hex(0xff3080);      // then change any colour
        mine.focus = gfx::hex(0xffd000);
        mine.colormap = gfx::Colormap::Inferno;
        app.setTheme(mine);
    };

    app.setLayout(column().padding(1).gap(1)
                      .add(intro, fit())
                      .add(name, fixed(1))
                      .add(roles, fit())
                      .add(styles, fit())
                      .add(slider, fixed(1))
                      .add(toggle, fixed(1))
                      .add(meter, fixed(1))
                      .add(row().add(custom, fit()), fixed(1)));

    app.bindKey('t', [&]() {
        current = (current + 1) % names.size();
        app.setTheme(gfx::theme(names[current]));
    });
    app.bindKey('c', [&]() { custom.onPress(); });
    app.bindKey('q', [&]() { app.quit(); });

    app.run(30, [&]() { name.setText("Current theme: " + app.theme().name); });
}
```

Press `t` to go through the built-in themes, and `c` for a custom one.

### Built-in themes

`amber` (the default), `orange`, `lime`, `green`, `cyan`, `vfd`, `blue`,
`violet`, `rose`, `mono` and `light`. `gfx::themeNames()` lists them;
`gfx::theme("cyan")` gives one. Give a theme to the App when you create it,
`App app(gfx::theme("cyan"));`, or later with `app.setTheme(...)`.

### What a theme holds

A `gfx::Theme` is a plain struct of colours, each for a *role*:

| Field | Used for |
|-------|----------|
| `background` | the screen behind everything |
| `panel` | inside frames and panels |
| `text` | normal text |
| `dim` | secondary text, labels, grid lines, disabled widgets |
| `accent` | highlights, values, active elements |
| `accentText` | text drawn on the accent colour |
| `border` | frame lines |
| `focus` | the focused widget |
| `good`, `warn`, `bad` | OK / warning / error colours |
| `colormap` | the colour scale for waterfalls and heat maps |

To make your own theme, start from a built-in one and change fields, as the
"Make my own theme" button does.

### Colours

A colour is a `gfx::Rgb` (red, green, blue, 0 to 255 each). Make one with
`gfx::rgb(255, 128, 0)` or `gfx::hex(0xff8000)`. `gfx::lerp(a, b, 0.5)` is
the colour halfway between two others.

### Rich text

`RichLabel` (and `TextView`, the log of step 12) understand a tiny markup:

| Markup | Result |
|--------|--------|
| `[b]...[/b]`, `[i]`, `[u]`, `[s]`, `[r]` | bold, italic, underline, strike, reverse |
| `[text]`, `[dim]`, `[accent]`, `[good]`, `[warn]`, `[bad]` | a theme colour |
| `[#ff8800]...[/]` | any colour |
| `[/]` | closes the last tag |
| `[[` | a literal `[` |

Anything else in brackets, like `[INFO]`, stays as it is. Theme colours are
looked up when the text is drawn, so rich text follows theme changes.

See also `examples/ui-themes.cpp`.

---

## 6. Dialogs and notices

```cpp
#include <graphicx/tui.h>
#include <string>

using namespace gfx::ui;

int main() {
    App app;
    std::string userName = "nobody";

    Label who;
    Button hello("Message"), askName("Ask"), quit("Quit"), good("Notice: good"), bad("Notice: bad");

    hello.onPress = [&]() {
        app.message("Hello", "This is a message box. Press Enter or click OK.");
    };
    askName.onPress = [&]() {
        app.ask("Your name", "Name:", userName,
                [&](const std::string& text) { userName = text; },      // OK
                "at least 2 letters",                                   // hint
                [](const std::string& text) {                           // check
                    return text.size() < 2 ? std::string("too short") : std::string();
                });
    };
    quit.onPress = [&]() {
        app.confirm("Quit", "Do you really want to leave?", [&]() { app.quit(); });
    };
    good.onPress = [&]() { app.notify("Everything is fine", 3, Tone::Good); };
    bad.onPress = [&]() { app.notify("Something went wrong", 3, Tone::Bad); };

    StatusBar status;
    app.setLayout(column().padding(1).gap(1)
                      .add(who, fixed(1))
                      .add(row().gap(2).add(hello, fit()).add(askName, fit()).add(good, fit())
                               .add(bad, fit()).add(quit, fit()),
                           fixed(1))
                      .add(spacer(), flex())
                      .add(status, fixed(1)));

    app.run(30, [&]() { who.setText("Hello, " + userName + "!"); });
}
```

The App has three ready-made dialogs. They are *modal*: while one is open,
it gets every key and click, and the screen behind it is darkened.

- **`app.message(title, text)`**: a text and an OK button. An optional third
  argument is a function run when it closes.
- **`app.ask(title, label, initial, onOk, hint, validate)`**: asks for one
  line of text. `onOk` gets the answer. `hint` (optional) is shown under the
  field. `validate` (optional) checks the answer: return an error text to
  keep the dialog open, or an empty string to accept it.
- **`app.confirm(title, text, onYes)`**: Yes and No. `onYes` runs only on
  Yes. No is selected at first, so pressing Enter by accident is safe. You
  can rename the buttons: `app.confirm(title, text, onYes, "Delete", "Keep")`.

Keys: ←/→ or Tab choose a button, Enter presses it, Esc closes the dialog.

The dialogs do not stop your program: the call returns at once and the
functions run later, when the user answers. That is why the answers arrive
in functions.

**Notices** (`app.notify(text, seconds, tone)`) are not dialogs: they
disappear by themselves. The tone is `Tone::Normal`, `Tone::Good`,
`Tone::Warn` or `Tone::Bad` and sets the colour.

See also `examples/ui-dialogs.cpp`.

---

## 7. Actions, keys, menus and the toolbar

A program's commands are usually reachable in several ways: a key, a menu
item, a toolbar button. An **action** describes a command once; keys, menus,
toolbars and the help screen all use it. This also makes sure that every
key has something to click.

```cpp
#include <graphicx/tui.h>
#include <string>

using namespace gfx::ui;
using namespace gfx::terminal;  // KeyF1, KeyF10 ...

int main() {
    App app;
    int count = 0;
    bool big = false;

    BigText number("0");
    number.align = gfx::Align::Center;
    StatusBar status;
    Toolbar toolbar;
    Menu popup;

    // Every command once: id, label, what it does, then its keys.
    Actions& actions = app.actions();
    actions.add("count.up", "Add one", [&]() { ++count; })
        .key('+').key(KeyUp).group("Counter");
    actions.add("count.down", "Take one", [&]() { --count; })
        .key('-').key(KeyDown).group("Counter")
        .enabled([&]() { return count > 0; });          // greyed out at 0
    actions.add("count.reset", "Reset", [&]() { count = 0; })
        .ctrlKey('r').group("Counter");
    actions.add("view.big", "Big digits", [&]() { big = !big; })
        .key('b').group("View")
        .checked([&]() { return big; });                // a tick in menus
    actions.add("app.help", "Keys", [&]() { app.message("Keys", app.actions().helpText()); })
        .key(KeyF1).group("Help");
    actions.add("app.menu", "Menu", [&]() {
        fillMenu(popup, app, {"count.up", "count.down", "-", "view.big", "-", "app.quit"});
        popup.place(2, 2, app.screen());
        app.openPopup(popup);
    }).key(KeyF10).group("Help");
    actions.add("app.quit", "Quit", [&]() { app.quit(); })
        .key('q').ctrlKey('q').group("Help");

    // The toolbar: buttons and drop-down menus made from the same actions.
    toolbar.action("count.up", "+1")
        .action("count.down", "-1")
        .menu("Counter", {"count.up", "count.down", "-", "count.reset"})
        .menu("View", {"view.big"})
        .action("app.help", "F1 Keys")
        .action("app.quit");

    status.addRight("F1 keys  F10 menu");

    app.setLayout(column()
                      .add(toolbar, fit())
                      .add(number, flex())
                      .add(status, fixed(1)));

    app.run(30, [&]() {
        number.setText(std::to_string(count));
        number.font = big ? gfx::Font::Font5x7 : gfx::Font::Font3x5;
    });
}
```

Press `+` and `-`, click the toolbar, open the menus, press F1 for the
generated help and F10 for a popup menu.

### Actions

`app.actions().add(id, label, function)` adds an action. The *id* is a name
you choose (`"count.up"`). Then you chain what else it has:

| Call | Meaning |
|------|---------|
| `.key('+')` | a key; call it again for more keys |
| `.key(' ', "Space")` | a key, with the text shown for it in menus |
| `.ctrlKey('r')`, `.altKey('x')`, `.shiftKey(KeyUp)` | a key with Ctrl, Alt or Shift |
| `.enabled(function)` | while it returns false, the action is greyed out and its keys do nothing |
| `.checked(function)` | a ✓ next to it in menus while it returns true |
| `.group("View")` | its heading in the help text |
| `.help("...")` | a longer line for the help text |

`app.trigger("count.up")` runs an action from your own code.

### Where actions show up

- **Toolbar**: `toolbar.action(id)` is a button; `toolbar.menu(label, {ids})`
  is a drop-down menu (`"-"` is a separator line). A toolbar wraps onto more
  rows when the window is narrow; give it `fit()` in the layout so it gets
  the rows it needs. Clicking the toolbar does not take the keyboard focus
  away from other widgets.
- **Any menu**: `fillMenu(menu, app, {ids})` fills a `Menu` from actions.
  Then `menu.place(x, y, app.screen())` and `app.openPopup(menu)` show it.
- **Help**: `app.actions().helpText()` is a ready-made list of every key,
  grouped.

Keys are checked in this order: the focused widget, then `bindKey` keys,
then actions. Special keys are named in `gfx::terminal`: `KeyF1` ...
`KeyF12`, `KeyUp`, `KeyDown`, `KeyLeft`, `KeyRight`, `KeyEnter`,
`KeyEscape`, `KeyTab`, `KeyHome`, `KeyEnd`, `KeyPageUp`, `KeyPageDown`,
`KeyDelete`, `KeyBackspace`.

See also `examples/ui-actions-menus.cpp`.

---

## 8. Timers and live data

Programs that show live data need to do things regularly: read a sensor,
update a clock. The App has timers for that.

```cpp
#include <graphicx/tui.h>
#include <cstdlib>
#include <ctime>
#include <string>

using namespace gfx::ui;

std::string clockText() {
    char buffer[16];
    std::time_t now = std::time(0);
    std::strftime(buffer, sizeof(buffer), "%H:%M:%S", std::localtime(&now));
    return buffer;
}

int main() {
    App app;

    BigText clock(clockText());
    Sparkline load;
    Label loadText;
    Toggle running("Sampling", true);
    StatusBar status;

    // Once a second: the clock.
    app.every(1.0, [&]() { clock.setText(clockText()); });

    // Ten times a second: a new (random) sample, while the toggle is on.
    int sampler = 0;
    auto startSampling = [&]() {
        sampler = app.every(0.1, [&]() {
            double value = std::rand() % 100;
            load.push(value, 200);                      // keep the last 200
            loadText.setText("Load: " + std::to_string(static_cast<int>(value)));
        });
    };
    startSampling();
    running.onChange = [&](bool on) {
        if (on) startSampling();
        else app.cancelTimer(sampler);
    };

    // Once, after three seconds.
    app.after(3.0, [&]() { app.notify("Three seconds have passed", 3, Tone::Good); });

    app.setLayout(column().padding(1).gap(1)
                      .add(clock, fit())
                      .add(load, fixed(3))
                      .add(loadText, fixed(1))
                      .add(running, fixed(1))
                      .add(spacer(), flex())
                      .add(status, fixed(1)));
    app.bindKey('q', [&]() { app.quit(); });
    app.run();
}
```

| Call | Meaning |
|------|---------|
| `app.every(seconds, function)` | runs the function again and again, every `seconds` |
| `app.after(seconds, function)` | runs it once, after `seconds` |
| `app.cancelTimer(id)` | stops a timer; `every` and `after` return the id |
| `app.now()` | the time in seconds (only differences matter) |

Timers run just before each frame is drawn, on the same thread as
everything else, so a timer can change any widget safely. A timer cannot
run more often than the frame rate (30 per second by default; `app.run(60)`
gives 60).

If your data comes from another thread (a network reader, an audio
callback), do not touch widgets from that thread. Put the data in a variable
protected by a `std::mutex`, and copy it into the widgets in a timer.
[ADVANCED.md](ADVANCED.md#threads) shows how.

`Sparkline::push(value, keep)` adds a value and keeps the last `keep`
values: a small history graph in one line of code.

---

## 9. Charts

```cpp
#include <graphicx/tui.h>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

using namespace gfx::ui;

// A pretend spectrum: a few peaks over noise, moving with time t.
std::vector<double> spectrum(double t, int bins) {
    std::vector<double> y(bins);
    for (int i = 0; i < bins; ++i) {
        double x = static_cast<double>(i) / bins;
        y[i] = -90 + 6.0 * std::rand() / RAND_MAX
             + 50 * std::exp(-std::pow((x - 0.3 - 0.05 * std::sin(t)) * 40, 2))
             + 35 * std::exp(-std::pow((x - 0.7) * 60, 2));
    }
    return y;
}

int main() {
    App app;

    Plot plot;                                   // line chart with axes
    plot.setXRange(0, 100).setYRange(-100, -20);
    plot.series.push_back(Plot::Series(std::vector<double>(), true));  // filled, theme colour
    plot.markers.push_back(Plot::Marker(30, gfx::hex(0xff4060), "tuned"));
    plot.bands.push_back(Plot::BandArea(60, 80, gfx::hex(0x203040)));

    Waterfall waterfall;                          // the same data, scrolling
    waterfall.low = -95;
    waterfall.high = -30;

    Gauge gauge;
    gauge.setRange(0, 100).setZones(70, 90).setLabel("CPU").setUnits("%");

    Heatmap heat;                                 // 24 hours x 7 days
    heat.onHover = [&](int column, int row) {     // needs app.mouseMotion (below)
        if (column >= 0) app.notify("hour " + std::to_string(column) + ", day " + std::to_string(row), 1);
    };
    std::vector<double> week;
    for (int i = 0; i < 24 * 7; ++i) week.push_back(std::rand() % 100);
    heat.setData(24, 7, week)
        .setRowLabels({"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"})
        .setShowScale();

    LevelMeter levels;                            // stacked audio meters
    levels.setChannels({"L", "R"}).setScaleEvery(10);

    Sparkline history;

    Panel p1("Spectrum"), p2("Waterfall"), p3("Gauge"), p4("Activity"), p5("Levels");

    app.setLayout(column()
                      .add(row()
                               .add(framed(p1, column().add(plot)), flex(2))
                               .add(framed(p3, column().add(gauge).add(history, fixed(2))), fixed(26)),
                           flex())
                      .add(row()
                               .add(framed(p2, column().add(waterfall)), flex(2))
                               .add(framed(p4, column().add(heat)), fixed(40)),
                           flex())
                      .add(framed(p5, column().add(levels)), fit()));

    double t = 0;
    app.every(1.0 / 20, [&]() {
        t += 0.05;
        std::vector<double> s = spectrum(t, 400);
        plot.series[0].y = s;
        waterfall.addRow(std::vector<float>(s.begin(), s.end()));
        double cpu = 50 + 40 * std::sin(t / 3);
        gauge.setValue(cpu);
        history.push(cpu);
        double left = -30 + 25 * std::sin(t * 2), right = -30 + 25 * std::cos(t * 1.7);
        levels.set(0, left, std::to_string(static_cast<int>(left)) + " dB");
        levels.set(1, right, std::to_string(static_cast<int>(right)) + " dB");
    });
    app.bindKey('q', [&]() { app.quit(); });
    app.mouseMotion = true;                       // report the pointer without a button held
    app.run();
}
```

| Widget | Shows | Feed it with |
|--------|-------|--------------|
| `Plot` | lines or filled areas, with axes, grid, markers and bands | `series[i].y` (a `std::vector<double>`) |
| `Waterfall` | a scrolling colour picture of rows of values (a spectrogram) | `addRow(std::vector<float>)`; `low` / `high` set the colour range |
| `Gauge` | a round dial with colour zones; optionally a value the user types (checked against the range) | `setValue()`; `setRange()`, `setZones()`, `setLabel()`, `setUnits()`; `setEditable()`, `setOnChange()`, `setValidator()` |
| `Heatmap` | a grid of values as colours | `setData(columns, rows, values)`, `setValue(column, row, v)` |
| `Scatter` | points on a square plane (a constellation), coloured by density | `points` (`{x, y}`); `setRange()`, `setReferences()`, `setCircles()` |
| `PolarPlot` | a sky plot: markers at azimuth / elevation, rings, a mask, trails | `markers` (`Marker(az, el, label, color)`); `setMask()`, `onSelect` |
| `Timeline` | lanes of spans along a time axis; click a span | `lanes`, `spans` (`Span(start, end, lane, label)`); `setRange()`, `setCursor()`, `onSelect` |
| `MapView` (`maps.h`) | a map with lines, moving markers (arrow, label, trail), range rings; pan and zoom | `setLines()`, `markers`, `setCenter()`, `setSpanKm()`, `setHome()`, `setRings()`, `onSelect` |
| `LevelMeter` | several level bars stacked (audio L / R) | `set(channel, value, text)` |
| `Meter` | one level bar | `update(value)` |
| `Sparkline` | a tiny history graph | `push(value)` |
| `BarChart` | vertical bars with labels | `bars` |

Things worth knowing:

- **Plot range.** `setYRange(lo, hi)` fixes the y axis. `setAutoRange()`
  follows the data instead (smoothly, so the chart does not jump).
- **Markers** are vertical lines with a label (`Plot::Marker`); **bands** are
  shaded areas (`Plot::BandArea`). Both use x values.
- **A waterfall** may get rows before it is first drawn: it keeps them and
  shows them as soon as it has a size.
- **`maxDecimation`** (on by default) keeps the peaks when there are more
  values than dots (spectra).
- **Mouse.** `plot.onMouse = [](double x, double y, const Event& e) { ... };`
  tells you the value under the pointer. `Waterfall::onMouse` and
  `Heatmap::onClick` / `onHover` do the same for their widgets. Hovering
  (moving the pointer with no button held) is only reported when you ask
  for it with `app.mouseMotion = true;` before `app.run()`, as this
  program does.
- **Markers and bands** are made in one line:
  `Plot::Marker(x, colour, "label")`, `Plot::BandArea(from, to, colour)`.
- **A labelled strip** (a band plan along a spectrum):
  `plot.spans.push_back(Plot::Span(from, to, colour, "40 m"));` draws one
  row at the top (`spansAtBottom` for the bottom) with each name centred
  where it fits.
- **How the line looks** is `plot.style`: `Line` (thin dots), `Shaded` (thin
  dots over a soft glow of the theme's colour, brighter for higher values,
  as a radio's display), `Ascii` (the same glow under a plain `' - _ |`
  line, for terminals without braille), `AsciiLine` (that line alone, no
  glow), `Filled`, or `AsSeries` (each series' own `fill`, the default).
- **Colours** come from the theme: the series without `useColor` use the
  accent colour, the waterfall and the heat map use `Theme::colormap`, the
  zones use good / warn / bad. `setColormap()` picks a fixed colour scale.

See also `examples/ui-charts.cpp` and `examples/ui-spectrum.cpp`.

---

## 10. Pictures

A `gfx::Image` is a picture made of pixels. You can draw one yourself with a
`gfx::Canvas`, or load one from a file, and show it with an `ImageView`.

```cpp
#include <graphicx/tui.h>
#include <graphicx/image_io.h>   // loadImage (JPG, PNG, GIF ...)
#include <cmath>

using namespace gfx::ui;

int main(int argc, char** argv) {
    App app;

    // 1. Draw a picture with a Canvas: pixels, shapes, text.
    gfx::Image drawing(160, 96);
    gfx::Canvas c(drawing);
    c.gradient(gfx::rect(0, 0, 160, 96), gfx::hex(0x101830), gfx::hex(0x301018), true);
    c.fillCircle(50, 48, 30, gfx::hex(0xffb000));
    c.thickLine(10, 90, 150, 10, 3, gfx::hex(0x40d0ff));
    c.fillRoundRect(gfx::rect(95, 50, 55, 30), 6, gfx::hex(0x3080ff));
    c.text(100, 60, "HI!", gfx::hex(0xffffff), gfx::Font::Font5x7, 2);

    ImageView view;
    view.image = drawing;

    // 2. Or a file given on the command line.
    ImageView photo;
    if (argc > 1) {
        try {
            photo.image = gfx::loadImage(argv[1]);
        } catch (const gfx::ImageError& e) {
            app.notify(e.what(), 5, Tone::Bad);
        }
    }

    // 3. The same drawing in finer pixel modes.
    ImageView braille;
    braille.image = drawing;
    braille.mode = PixelMode::Braille;

    Panel a("Canvas, half blocks"), b("Picture file"), d("Braille");
    app.setLayout(row()
                      .add(framed(a, column().add(view)))
                      .add(framed(b, column().add(photo)))
                      .add(framed(d, column().add(braille))));
    app.bindKey('q', [&]() { app.quit(); });
    app.run();
}
```

Run it with a picture file: `./pictures photo.jpg`.

- **`gfx::Image(width, height)`** is a picture in memory, black at first.
- **`gfx::Canvas c(image)`** draws on it: `line`, `lineAA` (smooth),
  `thickLine`, `rect`, `fillRect`, `fillRoundRect`, `circle`, `fillCircle`,
  `pie`, `fillPolygon`, `gradient`, `text`, `drawImage` and more.
- **`gfx::loadImage(path)`** reads JPEG, PNG, BMP, GIF and other formats. It
  is in `<graphicx/image_io.h>` (not part of `tui.h`). It throws
  `gfx::ImageError` when the file cannot be read.
- **`ImageView`** shows an image, scaled to its bounds, keeping its shape.
  Its `mode` picks how pixels become characters:

| `PixelMode` | Pixels per cell | Best for |
|-------------|-----------------|----------|
| `HalfBlocks` (default) | 1 x 2 | photos, colour |
| `Quadrants` | 2 x 2 | sharper shapes |
| `Braille` | 2 x 4 | line art, fine detail |
| `Ascii` | 1 x 2 | a retro look |

**Pictures from outside.** A file someone sent you, or bytes from the
network, may be broken or made to hurt your program (a "picture" of a
billion pixels). Load those with limits:

```cpp
gfx::Image picture = gfx::loadImage(path, gfx::rgb(0, 0, 0), gfx::untrustedImageLimits());
```

`untrustedImageLimits()` accepts only JPEG and PNG, at most 4096 x 4096
pixels. A picture that breaks the limits throws `gfx::ImageError` before it
is decoded. Without limits, `loadImage` still refuses pictures over
16384 x 16384 pixels.

Pictures are a whole topic of their own: animation, video, drawing
primitives, fonts, colormaps. [GRAPHICS.md](GRAPHICS.md) covers it, with the
`examples/gfx-*.cpp` programs (for example `gfx-hello-picture.cpp`,
`gfx-shapes.cpp`, `gfx-image-file.cpp`, `gfx-picture-panel.cpp`).

---

## 11. Screenshots and PNG reports

Graphicx can turn what your program shows into PNG files, with no other
library.

```cpp
#include <graphicx/tui.h>
#include <cmath>
#include <string>
#include <vector>

using namespace gfx::ui;

int main() {
    App app;

    Plot plot;
    plot.setXRange(0, 10).setYRange(-1.2, 1.2);
    std::vector<double> wave;
    for (int i = 0; i < 500; ++i) wave.push_back(std::sin(i * 0.05) * std::exp(-i * 0.003));
    plot.series.push_back(Plot::Series(wave, gfx::hex(0x40d0ff)));

    Gauge gauge;
    gauge.setLabel("Battery").setUnits("%").setZones(30, 15).setReversed().setValue(64);

    StatusBar status;
    status.addRight("s: screenshot  r: report  q: quit");

    app.setLayout(column()
                      .add(row().add(plot, flex()).add(gauge, fixed(24)), flex())
                      .add(status, fixed(1)));

    // s: exactly what is on the screen, as a PNG.
    app.bindKey('s', [&]() {
        std::string error;
        if (saveScreenshot(app, "screen.png", error)) app.notify("screen.png saved", 3, Tone::Good);
        else app.notify(error, 5, Tone::Bad);
    });

    // r: a report: a caption, the chart at full pixel resolution, the gauge, text.
    app.bindKey('r', [&]() {
        ImageComposer report(1000, app.theme());
        report.caption("Damped wave", 24, "Graphicx guide")
              .gap(6)
              .plot(plot, 300)
              .gap(6)
              .image(screenshotWidget(app, gauge), 200)
              .text("Made with gfx::ui::ImageComposer.", 2);
        std::string error;
        if (report.save("report.png", error)) app.notify("report.png saved", 3, Tone::Good);
        else app.notify(error, 5, Tone::Bad);
    });
    app.bindKey('q', [&]() { app.quit(); });
    app.run();
}
```

Press `s` and `r`, then open `screen.png` and `report.png`.

- **`saveScreenshot(app, path, error)`** saves the whole screen as the
  terminal shows it: every cell becomes 8 x 16 pixels, with the same
  characters and colours. It returns false (and sets `error`) on failure.
- **`screenshotWidget(app, widget)`** gives one widget's picture as a
  `gfx::Image`.
- **`ImageComposer`** builds a report picture from sections stacked top to
  bottom, all the same width: `caption(text, height, rightText)`,
  `plot(plot, height)` (drawn again at full pixel resolution, so the chart
  is crisp), `waterfall(waterfall, height)`, `image(picture, height)`,
  `text(text, scale)`, `gap(height)`. Heights are in pixels. Then
  `save(path, error)`.

All of these work from the picture of the last frame, so call them from a
key, a button or a timer, after the program has drawn at least once.

See also `examples/ui-screenshot.cpp` and `examples/gfx-chart-image.cpp`.

---

## 12. A complete dashboard

This program puts the steps together: a toolbar from actions, a live chart,
a gauge, level meters, a log, a settings form, a property list, a status
bar, timers, a confirm dialog and screenshots.

```cpp
#include <graphicx/tui.h>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

using namespace gfx::ui;
using namespace gfx::terminal;

int main() {
    App app(gfx::theme("cyan"));

    // ---- state
    bool paused = false;
    double t = 0;
    int themeIndex = 0;
    std::vector<std::string> themes = gfx::themeNames();
    std::string host = "sensor-01";
    double rate = 20;          // samples per second
    bool alarms = true;

    // ---- widgets
    Toolbar toolbar;
    Plot plot;
    plot.setXRange(0, 60).setAutoRange(false, 0.05, 10);
    plot.series.push_back(Plot::Series(std::vector<double>(), true));  // filled, theme colour

    Gauge gauge;
    gauge.setRange(0, 100).setZones(70, 90).setLabel("Load").setUnits("%");
    LevelMeter levels;
    levels.setChannels({"In", "Out"}).setRange(0, 100).setZones(70, 90);

    TextView log("Events");
    Form settings;
    settings.text("Host", &host)
            .slider("Rate", 1, 50, &rate, 1)
            .check("Alarms", &alarms);
    settings.tooltip = "Tab / arrows move between fields";  // shown in the status bar while focused

    KeyValue info;
    info.add("Host", host).add("Status", "running", Tone::Good).add("Samples", "0");

    StatusBar status;
    Panel chartPanel("Temperature"), sidePanel("Now"), setPanel("Settings"), infoPanel("Info");

    // ---- actions: keys, toolbar and help from one list
    app.actions().add("run.pause", "Pause", [&]() { paused = !paused; })
        .key(' ', "Space").checked([&]() { return paused; });
    app.actions().add("log.clear", "Clear log", [&]() { log.clear(); }).key('c');
    app.actions().add("view.theme", "Next theme", [&]() {
        themeIndex = (themeIndex + 1) % static_cast<int>(themes.size());
        app.setTheme(gfx::theme(themes[static_cast<size_t>(themeIndex)]));
    }).key('t');
    app.actions().add("file.shot", "Screenshot", [&]() {
        std::string error;
        if (saveScreenshot(app, "dashboard.png", error)) app.notify("dashboard.png saved", 3, Tone::Good);
        else app.notify(error, 4, Tone::Bad);
    }).key(KeyF2);
    app.actions().add("app.help", "Help", [&]() { app.message("Keys", app.actions().helpText()); }).key(KeyF1);
    app.actions().add("app.quit", "Quit", [&]() {
        app.confirm("Quit", "Stop the dashboard?", [&]() { app.quit(); });
    }).key('q');

    toolbar.action("run.pause").action("file.shot")
           .menu("View", {"view.theme", "-", "log.clear"})
           .action("app.help").action("app.quit");

    // ---- layout
    app.setLayout(column()
        .add(toolbar, fit())
        .add(row()
                 .add(framed(chartPanel, column().add(plot)), flex(3))
                 .add(framed(sidePanel, column().add(gauge, flex()).add(levels, fit())), fixed(28)),
             flex(2))
        .add(row()
                 .add(log, flex(2))
                 .add(framed(setPanel, column().add(settings)), flex(1))
                 .add(framed(infoPanel, column().add(info)), flex(1)),
             flex(1))
        .add(status, fixed(1)));

    // ---- live data
    int samples = 0;
    app.every(0.05, [&]() {
        if (paused) return;
        t += 0.05 * rate / 20;
        double value = 50 + 30 * std::sin(t / 4) + 5.0 * std::rand() / RAND_MAX;
        std::vector<double>& y = plot.series[0].y;
        y.push_back(value);
        if (y.size() > 600) y.erase(y.begin());
        gauge.setValue(value);
        levels.set(0, value, std::to_string(static_cast<int>(value)));
        levels.set(1, 100 - value, std::to_string(static_cast<int>(100 - value)));
        info.set("Samples", std::to_string(++samples));
        if (alarms && value > 85 && samples % 20 == 0)
            log.appendLine("[bad]high load[/] " + std::to_string(static_cast<int>(value)) + " %");
    });
    app.every(2.0, [&]() { log.appendLine("[dim]tick[/] host [accent]" + host + "[/]"); });

    app.run(30, [&]() {
        info.set("Host", host);
        info.set("Status", paused ? "paused" : "running", paused ? Tone::Warn : Tone::Good);
        status.clear();
        status.addRight("theme " + app.theme().name + "  F1 help");
    });
}
```

New pieces in this step:

- **`TextView`** is a scrolling log. `appendLine(text)` adds a line (rich
  text markup works). It follows the newest line until the user scrolls up
  with the wheel or the arrow keys.
- **`KeyValue`** is an aligned list of names and values. `set(key, value,
  tone)` changes one value, so it is easy to update from a timer.
- **`StatusBar`** has segments at the left and the right; `clear()` and
  `addRight()` rebuild it every frame. Notices appear at its left.
- **`setAutoRange(false, 0.05, 10)`** makes the plot follow the data, never
  showing less than 10 units of range.
- **`settings.tooltip`** appears at the right of the status bar while the
  form has the focus (press Tab to reach it).
- The **Space** key pauses: `.key(' ', "Space")` gives it a readable name in
  menus and in the help.

The full-size version of this program is `examples/ui-dashboard.cpp`.

---

## 13. Where to go next

- **[COOKBOOK.md](COOKBOOK.md)**: recipes ("a file browser", "a log viewer",
  "test my interface").
- **[REFERENCE.md](REFERENCE.md)**: every class and function, with its
  defaults.
- **[ADVANCED.md](ADVANCED.md)**: how the frame loop works, writing your own
  widgets and containers, your own main loop, testing without a terminal,
  performance and threads.
- **[GRAPHICS.md](GRAPHICS.md)**: pictures, drawing and animation.
- **Examples**: `examples/ui-actions-menus.cpp`, `examples/ui-charts.cpp`, `examples/ui-controls.cpp`, `examples/ui-custom-widget.cpp`, `examples/ui-dashboard.cpp`, `examples/ui-dialogs.cpp`, `examples/ui-file-browser.cpp`, `examples/ui-form.cpp`, `examples/ui-hello.cpp`, `examples/ui-layout.cpp`, `examples/ui-log-viewer.cpp`, `examples/ui-main-loop.cpp`, `examples/ui-screenshot.cpp`, `examples/ui-spectrum.cpp`, `examples/ui-testing.cpp`, `examples/ui-themes.cpp`; and the picture programs `examples/gfx-*.cpp` (see [GRAPHICS.md](GRAPHICS.md)).

### Common mistakes

- **A widget disappears or crashes the program.** Widgets must live as long
  as the App uses them. Do not create them inside a function that returns
  before `app.run()` ends.
- **A key does nothing.** The focused widget may use it (a text field takes
  letters). Check the order in step 7.
- **`Align` or `Theme` is "not declared".** These are in `gfx`, not in
  `gfx::ui`: write `gfx::Align::Center`, `gfx::Theme`.
- **The slider shows too many digits.** Give it a `setFormat()` function,
  as in step 2.
- **Text from outside looks wrong or breaks the colours.** See "Text from
  outside" below.
- **A `Meter` stays full.** Its default range is 0 to 1; call
  `setRange(0, 100)` for percentages.
- **Nothing happens in a test.** Interfaces can be tested without a
  terminal: see `TestScreen` in [ADVANCED.md](ADVANCED.md#testing-without-a-terminal).

### Text from outside

Graphicx draws any text safely: control characters (the bytes that move
the cursor or change colours) are shown as spaces, broken UTF-8 as `�`, so
no text from a file, a radio message or the network can mess up the
terminal. Two things are still up to you:

- **Rich text markup.** Text from outside may contain `[bad]` or `[#ff0000]`
  and change colours. Pass it through `escapeRich()` before mixing it with
  your own tags, or turn markup off for a log of outside text:
  `log.setMarkup(false);`.

  ```cpp
  log.appendLine("[accent]" + host + "[/] says: " + gfx::ui::escapeRich(message));
  ```

- **Files and logs you write yourself.** Use `gfx::ui::sanitize(text)`
  before writing outside text anywhere other than a widget.

Pictures from outside need limits too (step 10). [ADVANCED.md](ADVANCED.md#untrusted-text-and-pictures)
has the details.
