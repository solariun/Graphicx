# Graphicx Advanced Guide

This document is for programmers who want to know exactly what happens
inside Graphicx: how a frame is made, the full contract of a widget, how to
write widgets and containers of your own, how the layout engine resolves
sizes, how keys reach actions, how to run Graphicx inside another event
loop, and how to test, export and tune it.

It assumes you have read [GUIDE.md](GUIDE.md) or written a program or two.
Every class and member is listed in [REFERENCE.md](REFERENCE.md); pictures
and drawing are in [GRAPHICS.md](GRAPHICS.md); short recipes are in
[COOKBOOK.md](COOKBOOK.md). The headers in `include/graphicx/` are the source
of truth: every public member is commented there.

## Contents

1. [Architecture](#architecture)
2. [The frame loop](#the-frame-loop)
3. [The Widget contract](#the-widget-contract)
4. [Writing a custom widget](#writing-a-custom-widget)
5. [Containers that own children](#containers-that-own-children)
6. [Painting: Surface, Painter, DotCanvas, Canvas](#painting-surface-painter-dotcanvas-canvas)
7. [The layout engine](#the-layout-engine)
8. [Actions internals](#actions-internals)
9. [Popups and focus](#popups-and-focus)
10. [Timers and the time source](#timers-and-the-time-source)
11. [Event filters](#event-filters)
12. [Your own main loop](#your-own-main-loop)
13. [Testing without a terminal](#testing-without-a-terminal)
14. [Exports](#exports)
15. [Performance](#performance)
16. [Threads](#threads)
17. [Untrusted text and pictures](#untrusted-text-and-pictures)
18. [Extending the library](#extending-the-library)

---

## Architecture

Graphicx is a stack of layers. Each layer only uses the layers above it.

```
 pictures      graphicx.h canvas.h color.h image_io.h png.h
               Image, Rgb, render(), Screen, Canvas, colormaps, themes, PNG
 terminal      terminal.h
               Session (raw mode, alternate screen, mouse), Event, parseEvent
 cells         ui.h
               Cell, Surface, Painter, DotCanvas, Display, Size, split*()
 widgets       widgets.h  (+ views.h controls.h charts.h richtext.h)
               Widget, App, ~40 widgets
 composition   layout.h actions.h dialogs.h form.h
               layout trees, actions / menus / toolbars, dialogs, forms
 tools         testing.h export.h
               TestScreen, screenshots, chart exports
 umbrella      tui.h  (includes every interface header)
```

Three facts shape everything else:

1. **The program owns the widgets.** The App, layouts and containers keep
   raw pointers. Whichever goes first detaches the other: a widget's
   destructor removes it from its App (`Widget::~Widget` calls
   `App::remove`), and `App::~App` forgets every widget it was given (their
   `app()` becomes null). Destroying a widget early is therefore safe for
   the App, but a layout node or container that still points to it is
   not.
2. **The screen is redrawn completely every frame**, into an in-memory
   `Surface`. Only the *output* is incremental: `Display` compares the new
   Surface with what the terminal shows and sends the changed cells only.
   Widgets therefore never track "dirty" state; they just draw.
3. **Everything runs on one thread**: event dispatch, timers, layout and
   drawing. See [Threads](#threads).

---

## The frame loop

`App::run(session, fps, onTick)` is a small loop around two public calls,
`dispatch()` and `frame()`:

```
next = now
while not quit() and not Ctrl+C:
    if now >= next:
        next = max(next + 1/fps, now)
        onTick()                      (optional)
        out.clear(); frame(out); session.write(out)
    wait for one event until `next`
    dispatch(event); then dispatch every event already queued (no wait)
```

`App::run(fps, onTick)` (no session argument) creates a
`terminal::Session`, enables the mouse (`enableMouse(true, app.mouseMotion)`:
with `mouseMotion` true the pointer's movement without a button is reported
too, as `MouseAction::Move`), invalidates the display and calls the loop
above. The terminal is restored when it returns.

### App::dispatch(event)

In order:

1. `eventFilter` (if set) sees the event first; returning true swallows it.
2. **Resize**: marks the layout for recomputation and invalidates the
   Display (the whole screen is sent next frame). Returns true.
3. **Mouse**:
   - Drag and Release go to the *capture* widget: the one that received the
     last Press (so a slider keeps following the pointer outside its
     bounds).
   - Otherwise, if a popup is open: the top popup gets events inside its
     bounds. A Press outside closes it when it is not modal; anything else
     outside is swallowed.
   - Otherwise the topmost visible widget whose bounds contain the point
     (last added wins). This includes `Move` events (hover, when motion
     reporting is on): they go to the widget under the pointer.
   - A Release clears the capture. Disabled targets get nothing.
   - A left/middle/right Press sets the capture and, if the widget is
     `focusable()` and `focusOnClick()`, gives it the focus. Wheel events do
     neither.
   - The event is translated to widget-local coordinates
     (`x -= bounds.x`, `y -= bounds.y`) and passed to `handle()`. If it
     returns false, `onUnhandled` (if set) gets the original event.
4. **Keys**:
   - The top popup, or else the focused widget, gets the key first (if it is
     visible and enabled).
   - Without popups: Tab (without Ctrl/Alt) and Shift+Tab (`KeyBackTab`)
     move the focus. With a non-modal popup: Esc closes it.
   - `bindKey()` bindings: exact match of key, ctrl and alt (shift is not
     compared).
   - Actions (`Actions::handleKey`), only while no popup is open.
   - `onUnhandled`.

### Callbacks and lifetimes

Every callback the library calls (`onPress`, `onPick`, `onClose`, actions,
timers, key bindings ...) runs on a **copy** of the `std::function`, and the
library touches nothing of the caller after it returns. So a callback may
replace itself, open other dialogs, add or cancel timers, replace actions,
or clear a `Form` / `Toolbar` (a `Form::clear()` called from one of its own
fields' callbacks is deferred until the form's event handling returns).

What a callback must **not** do is destroy the widget that is calling it
(a button deleting itself in its `onPress`), except in the cases above.
Defer it instead:

```cpp
closeButton.onPress = [&]() {
    app.after(0, [&]() { panels.pop_back(); });   // destroyed on the next frame
};
```

`App::attached(widget)` says whether a widget pointer is still added,
adopted or a popup of the App. It only compares the pointer, so it is safe
to ask about a widget that may already be gone.

### App::frame(out)

1. Run the due timers (see [Timers](#timers-and-the-time-source)).
2. If the screen size (`screen()`) differs from the Surface, resize the
   Surface and mark the layout.
3. If marked: call `onLayout(screen)`.
4. If a layout tree was set: `layout.apply(screen)`, **every frame**.
5. Clear the Surface to the theme's background.
6. `onDrawBackground(painter)`.
7. Each normal-layer widget that is visible and has non-empty bounds:
   `draw(screen.sub(bounds), theme, focused)`. `focused` is true only for
   the focus widget and only while no popup is open.
8. Each popup in order: darken the whole screen first if it is modal, draw a
   shadow, then draw the popup.
9. The notice toast, unless a `StatusBar` showed the notice this frame.
10. `onDrawOverlay(painter)`.
11. The terminal cursor: shown where a widget called `App::setCursor()` this
    frame (text fields), hidden otherwise.
12. `Display::render(surface, out)`: the diff, appended to `out`.

### Display diffing

`Display` keeps a copy of every cell it has sent and a "valid" flag per
cell. `render()`:

- wraps the frame in synchronized output (`CSI ?2026h` ... `CSI ?2026l`), so
  terminals that support it show the frame at once;
- walks the cells in row order and skips each cell equal to what is shown;
- moves the cursor (`CSI row;col H`) only when the next changed cell is not
  where the cursor already is (runs of changed cells are sent without moves);
- sends SGR attributes only when they change: a full reset plus all
  attributes and both colours when the attribute set changes, otherwise only
  the colour that differs. A space with no underline/reverse/strike does
  not need a foreground, so its foreground is never sent;
- never sends a control character: every code point goes through
  `safeCodePoint()` again on output (C0, DEL and C1 controls become spaces;
  bidi overrides, surrogates and invalid values become U+FFFD), even if a
  program wrote one into a `Cell` directly;
- after a character whose width terminals may disagree on (anything
  outside the scripts and symbols the library draws itself: combining
  marks, CJK, emoji ...) it moves the cursor explicitly before the next
  cell, so a character the terminal shows two columns wide cannot shift the
  rest of the row;
- ends with `CSI 0 m` and shows the cursor at its position or hides it.

A size change, `invalidate()` or `setColorMode()` makes every cell invalid,
so the next frame is complete. An idle frame (nothing changed) costs about
twenty bytes.

`App::invalidate()` forwards to the Display. Call it when something else
wrote to the terminal (a child process, a log line printed by mistake).

---

## The Widget contract

```cpp
class Widget {
public:
    Rect bounds;          // screen cells, set by a layout, onLayout or a container
    bool visible;         // false: not drawn, no events, collapses in layouts
    bool enabled;         // false: drawn (dimmed by the widget), no events, not focusable by Tab
    std::string tooltip;  // optional text for a status line

    virtual bool focusable() const;                     // default false
    virtual bool focusOnClick() const;                  // default focusable()
    virtual Extent preferredSize(int availableWidth, int availableHeight) const;  // default 0 x 0
    virtual void draw(Painter& p, const Theme& theme, bool focused) = 0;
    virtual bool handle(const Event& event);            // default: false
    App* app() const;
};
```

### draw(Painter& p, const Theme& t, bool focused)

- `p` is clipped to the widget's bounds and its coordinates are **local**:
  (0, 0) is the widget's top-left cell, `p.width()` x `p.height()` its size.
  Nothing you draw can leave the bounds, so draw freely.
- The Surface was cleared to `t.background` before the frame. Fill your own
  background if you want one (`p.fill(t.panel)`).
- Take every colour from `t` (`text`, `dim`, `accent`, `accentText`,
  `panel`, `border`, `focus`, `good`, `warn`, `bad`, `colormap`). Use a
  fixed colour only when the program asked for one (the `useColor` +
  `color` pattern of `Label`, `Led`, `Plot::Series` ...).
- `focused` is true while the widget has the keyboard focus *and* no popup
  is open. Show it (the `focus` colour, bold, underline).
- If `!enabled`, draw dimmed (`t.dim`).
- `draw` is called every frame. Keep it cheap; cache expensive work
  (wrapping, scaling) and redo it only when inputs change.
- A text-entry widget calls `app()->setCursor(x, y)` with **screen**
  coordinates (`p.area().x + localX`) to place the terminal cursor.

### handle(const Event& e)

- Keys arrive only while the widget is focused (or is the top popup).
- Mouse events arrive with `e.x`, `e.y` relative to `bounds`. After a Press
  you are the capture widget: you get the Drag and Release events even when
  the pointer leaves your bounds, so coordinates can be negative or past
  your size.
- Return **true** when you used the event, **false** otherwise. A key you
  return false for goes on to Tab handling, `bindKey` bindings and actions,
  so do not swallow keys you do not use.
- Return true for a left Press you want to follow with Drag/Release (the
  App captures on Press regardless, but other containers may check it).
- `e.isKey(k)` tests the key; `e.isChar(c)` also requires no Ctrl and no
  Alt. Ctrl+letter arrives as the lower-case letter with `ctrl = true`.
  Shift+letter arrives as the upper-case letter (`shift` may be false).

### focusable() and focusOnClick()

- `focusable()` true: Tab reaches it, a click focuses it, it gets keys. Most
  controls return `enabled` here so a disabled control is skipped.
- `focusOnClick()` false: Tab still reaches it, but a click does not take
  the focus (the `Toolbar` does this, so clicking a toolbar button leaves
  the keys in the text field you were typing in). `App::add()` with
  `autoFocus` also skips such widgets when choosing the first focus.

### preferredSize(availableWidth, availableHeight)

What the widget would like, in cells, given the space on offer. Layouts call
it for `fit()` sizes and for `Layout::preferredSize()`. Return 0 in a
dimension for "no preference". It must be `const` and cheap, and it may be
called several times per frame. A wrapping widget returns its height *at
that width* (that is how `Label::setWrap()` and the `Toolbar` work in a
`fit()` row).

### visible, enabled, app()

- `visible = false`: the App does not draw it nor route events to it;
  layouts collapse it (it takes no space and its bounds become empty).
- `enabled = false`: still drawn, gets no events, `App::focusNext` skips it.
- `app()` is the App the widget belongs to: set by `App::add`,
  `App::openPopup` or `App::adopt`, cleared by `App::remove` and by the
  App's destructor. It is null for a widget nobody added. Widgets that open popups (`Dropdown`, `Toolbar`
  menus) or show the cursor need it.

---

## Writing a custom widget

A star rating control: focusable, keyboard and mouse, themed, with a
preferred size, a chainable setter, a callback, and a test. Compile it as it
is: it is a complete program.

```cpp
#include <graphicx/tui.h>
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <functional>
#include <string>

namespace my {

using namespace gfx::ui;
using gfx::terminal::EventType;
using gfx::terminal::MouseAction;
using gfx::terminal::MouseButton;

// A row of stars: "Rating ★★★☆☆".  Keys: ←/→ (or -/+), Home/End, 0-9.
// Mouse: click a star, or turn the wheel.
class StarRating : public Widget {
public:
    explicit StarRating(const std::string& label = std::string(), int stars = 5, int value = 0)
        : label(label), stars(stars), value(value) {}

    std::string label;                  // left of the stars ("" = none)
    int stars;                          // how many stars (default 5)
    int value;                          // 0 .. stars
    std::function<void(int)> onChange;  // after the value changed

    StarRating& setValue(int v) { value = v; return *this; }  // no onChange
    StarRating& setOnChange(std::function<void(int)> f) { onChange = f; return *this; }

    // Changes the value (clamped) and calls onChange when it changed.
    void set(int v) {
        v = std::max(0, std::min(stars, v));
        if (v == value) return;
        value = v;
        if (onChange) onChange(value);
    }

    // ---- the Widget contract
    bool focusable() const { return enabled; }                 // takes keys
    Extent preferredSize(int, int) const { return extent(firstStar() + stars, 1); }

    void draw(Painter& p, const gfx::Theme& t, bool focused) {
        const gfx::Rgb text = enabled ? (focused ? t.focus : t.text) : t.dim;
        if (!label.empty()) p.text(0, 0, label, text, focused ? Bold : Plain);
        for (int i = 0; i < stars; ++i) {
            const bool lit = i < value;
            p.put(firstStar() + i, 0, lit ? 0x2605 : 0x2606,            // ★ / ☆
                  !enabled ? t.dim : lit ? t.accent : t.border, lit ? Bold : Plain);
        }
    }

    bool handle(const Event& e) {
        if (e.type == EventType::Mouse) {
            if (e.button == MouseButton::WheelUp) { set(value + 1); return true; }
            if (e.button == MouseButton::WheelDown) { set(value - 1); return true; }
            if (e.button == MouseButton::Left &&
                (e.action == MouseAction::Press || e.action == MouseAction::Drag)) {
                const int star = e.x - firstStar();                     // e.x is local
                if (star >= 0 && star < stars) set(star + 1);
                return true;                                            // keep the capture
            }
            return e.action == MouseAction::Release;
        }
        if (e.type != EventType::Key || e.ctrl || e.alt) return false;
        if (e.key == gfx::terminal::KeyLeft || e.key == '-') set(value - 1);
        else if (e.key == gfx::terminal::KeyRight || e.key == '+') set(value + 1);
        else if (e.key == gfx::terminal::KeyHome) set(0);
        else if (e.key == gfx::terminal::KeyEnd) set(stars);
        else if (e.key >= '0' && e.key <= '9') set(e.key - '0');
        else return false;                       // not ours: Tab, bindings, actions
        return true;
    }

private:
    int firstStar() const { return label.empty() ? 0 : gfx::ui::columns(label) + 1; }
};

}  // namespace my

int main() {
    using namespace gfx::ui;
    App app;
    my::StarRating rating("Rating", 5, 2);
    int changes = 0;
    rating.onChange = [&](int) { ++changes; };
    app.setLayout(column().add(rating, fit()));

    TestScreen screen(app, 30, 3);
    assert(screen.row(0) == "Rating \xE2\x98\x85\xE2\x98\x85\xE2\x98\x86\xE2\x98\x86\xE2\x98\x86");
    screen.key(gfx::terminal::KeyRight);
    assert(rating.value == 3);
    screen.click(7 + 4, 0);                                // the fifth star
    assert(rating.value == 5 && changes == 2);
    screen.wheel(8, 0, false);
    assert(rating.value == 4);
    screen.key('0');
    assert(rating.value == 0);
    assert(screen.at(7, 0).fg == app.theme().border);      // unlit star colour
    std::printf("custom widget OK: %s\n", screen.row(0).c_str());
}
```

A larger program with a custom widget is `examples/ui-custom-widget.cpp`.

Checklist (also in [CONTRIBUTING.md](../CONTRIBUTING.md)):

- public fields with defaults set in the constructor, `setXxx()` setters
  returning `*this`, callbacks as `std::function` fields named `onXxx`;
- never a member function with the same name as a field;
- every colour from the theme, dimmed when disabled, the focus visible;
- every mouse action has a key and the other way round;
- `preferredSize()` so `fit()` works;
- a `TestScreen` test.

Note the namespaces: `Theme`, `Rgb`, `Rect`, `Align`, `Font`, `rect()`,
`hex()` live in `gfx`; `Widget`, `Painter`, `App`, `Extent`, `Attr` values
in `gfx::ui`; keys and event types in `gfx::terminal` (`Event` is also
available as `gfx::ui::Event`).

---

## Containers that own children

A container is one widget for the App that draws and routes events to
widgets of its own. `Form`, `ScrollView`, `InputDialog` (its `TextInput`)
and `Dropdown` (its `PopupList`) are containers. The children are **not**
added to the App; the container does what the App would do:

1. **Bounds in screen cells.** Give each child `bounds` in absolute screen
   coordinates, inside your own bounds (`Form` moves them by its scroll
   offset; `ScrollView` gives its child the whole virtual rectangle, partly
   off the view). Popups the child opens and the cursor it places use these
   coordinates.
2. **`App::adopt(child)`** gives the child your App (`app()`), so it can
   open popups, set the cursor, read `now()` and post notices, without
   joining the App's drawn list. Do it when you have an App (in `draw` and
   `handle`, since the container may be added after the children were
   made). `app()->attached(&child)` tells whether it is already adopted.
3. **Draw through sub-Painters.** `Painter child = p.sub(localRect)` gives a
   painter clipped to both rectangles with the child's own (0, 0). A
   sub-rectangle may start at negative coordinates (scrolling): only the
   visible part is drawn.
4. **Forward mouse events in child-local coordinates.** Your `e.x`/`e.y`
   are local to you; subtract the child's offset inside you. Keep your own
   capture so Drag/Release go to the child that got the Press.
5. **Forward keys** to the focused child first; handle navigation keys
   (Tab, arrows) only if the child declined them. Return false for Tab at
   the last child if focus should leave the container (`Form` does this when
   other focusable widgets exist).
6. **Focus** of the children is yours to track. Pass `focused && child ==
   focusedChild` to the child's `draw`.

A minimal frame around one child:

```cpp
#include <graphicx/tui.h>
#include <cassert>
#include <cstdio>

using namespace gfx::ui;
using gfx::terminal::EventType;
using gfx::terminal::MouseAction;

// A frame that owns ONE child widget and shows it inside the border.
// The child is never added to the App: this container draws it and
// routes events to it, like Form and ScrollView do.
class Boxed : public Widget {
public:
    explicit Boxed(Widget& child, const std::string& title = std::string())
        : title(title), child_(child), captured_(false) {}
    std::string title;

    bool focusable() const { return enabled && child_.focusable(); }
    Extent preferredSize(int w, int h) const {
        Extent c = child_.preferredSize(w - 2, h - 2);
        return extent(c.width + 2, c.height + 2);
    }

    void draw(Painter& p, const gfx::Theme& t, bool focused) {
        place();
        p.box(p.bounds(), focused ? t.focus : t.border, Border::Rounded,
              title.empty() ? title : " " + title + " ");
        // A sub-Painter for the child: local coordinates, clipped to it.
        Painter inner = p.sub(gfx::rect(1, 1, p.width() - 2, p.height() - 2));
        if (child_.visible) child_.draw(inner, t, focused);
    }

    bool handle(const Event& e) {
        place();
        if (e.type == EventType::Mouse) {
            // e is local to *this; the child wants it local to itself.
            Event local = e;
            local.x -= 1;
            local.y -= 1;
            const bool inside = local.x >= 0 && local.y >= 0 && local.x < child_.bounds.width &&
                                local.y < child_.bounds.height;
            if (e.action == MouseAction::Press) captured_ = inside;
            if (!inside && !captured_) return false;           // the border
            if (e.action == MouseAction::Release) captured_ = false;
            return child_.enabled && child_.handle(local);
        }
        return child_.enabled && child_.handle(e);              // keys
    }

private:
    void place() {
        // Bounds are in SCREEN cells, so popups (a Dropdown's list) and the
        // text cursor land in the right place.
        child_.bounds = inset(bounds, 1);
        if (app() && child_.app() != app()) app()->adopt(child_);  // focus, popups, timers
    }
    Widget& child_;
    bool captured_;
};

int main() {
    App app;
    Dropdown mode("Mode", {"Fast", "Safe", "Quiet"}, 0);
    Boxed box(mode, "Settings");
    app.setLayout(column().add(box, fit()));
    TestScreen screen(app, 40, 12);
    assert(screen.contains("Settings") && screen.contains("Fast"));
    screen.clickText("Fast");                    // opens the list: needs app()
    assert(app.popupOpen());
    screen.clickText("Quiet");
    assert(mode.selected == 2 && !app.popupOpen());
    assert(app.focused() == &box);               // focus came back to the container
    screen.key(gfx::terminal::KeyUp);            // keys reach the child
    assert(mode.selected == 1);
    std::printf("container OK\n%s\n", screen.text().c_str());
}
```

How the built-in containers do it:

- **Form** re-lays its fields out on every `draw` and `handle` (`place()`),
  defers deleting its widgets when `clear()` is called while it is handling
  an event (a "Reset" button rebuilding the form),
  adopts every child, draws labels, separators and notes itself, the fields
  through `content.sub(child bounds - form bounds)`, and a scroll bar when
  the fields are taller than the form. Mouse: its own capture, wheel to the
  focused child first then scrolling, clicks on a label focus the field.
  Keys: the focused field first except ↑/↓ for built-in fields, then
  Tab/Shift+Tab/↑/↓ move between fields.
- **ScrollView** adopts its child, draws it through `p.sub(view).sub(rect(0,
  -top, w, total))`, so the child draws as if it had its whole height, and
  sets the child's bounds to the matching (partly off-screen) screen
  rectangle. Mouse events inside the view go to the child with `y + top`;
  keys go to the child first, then scroll. A `Form` with `choice()` fields
  works inside a ScrollView.

Programs can put their own widgets in a Form with `form.add(label, widget,
height)`; the same rules apply (do not also add them to the App).

---

## Painting: Surface, Painter, DotCanvas, Canvas

### Surface and Cell

A `Surface` is a grid of `Cell`s: `ch` (a Unicode code point, `' '` =
empty), `fg`, `bg` (24-bit `Rgb`) and `attrs` (`Bold | Dim | Italic |
Underline | Reverse | Blink | Strike`). Every glyph is assumed one column
wide; double-width CJK and emoji are not supported.

`Painter` stores every code point through `safeCodePoint()`, so a Cell never
holds a control character. Code that sets `Cell::ch` directly must call
`gfx::ui::safeCodePoint()` itself (the Display filters again on output, as a
second line of defence).

### Painter

A Painter is a view on a Surface: an *area* (absolute origin and size, which
defines local coordinates) and a *clip* (absolute, the area intersected with
every parent's clip). `sub(local)` makes a child painter whose clip is
intersected with the parent's, so a child can never draw outside its
parent, even when its area is bigger or starts at negative coordinates.

Every drawing call goes through `cell(x, y)`, which returns null outside the
clip: out-of-range drawing is ignored, never an error. Cheap tricks that
follow from this:

- `p.cell(x, y)->attrs |= Underline` changes one attribute of what is there
  (check for null).
- `put(x, y, ch, fg, attrs)` (no background argument) keeps the background,
  which is how braille dots and text are drawn over a filled area.
- `tint()` changes backgrounds only; `darken()` dims both colours (modal
  popups darken the whole screen with it).

### PixelMode: pictures in cells

`Painter::image(rect, image, mode, filter)` scales the image to
`rect.width * across` x `rect.height * down` pixels (`pixelsPerCell`), each
target pixel being the box average (or nearest pixel) of the source pixels
it covers, then encodes each cell:

| Mode | Pixels per cell | Encoding |
|------|-----------------|----------|
| `HalfBlocks` | 1 x 2 | `▀` with fg = upper pixel, bg = lower; a space when both are equal |
| `Quadrants` | 2 x 2 | the 4 pixels split into a bright and a dark group (by brightness); the quadrant glyph of the bright pattern, fg = bright average, bg = dark average |
| `Braille` | 2 x 4 | the same two-group split over 8 pixels; a braille glyph with the bright dots set |
| `Ascii` | 1 x 2 | a ramp character `" .:-=+*#%@"` by brightness of the mean, in the mean colour, background kept |

Quadrants and braille therefore show two colours per cell: shapes get
sharper, colours less exact. HalfBlocks is the only exact-colour mode.

### DotCanvas

A braille plotting canvas for charts: `dotWidth() = 2 * columns`,
`dotHeight() = 4 * rows`. It stores a bit pattern and **one colour per
cell** (the last dot drawn in that cell). `paint(painter, x, y)` writes only
cells that have dots, with `put` without a background, so the plot sits on
whatever was drawn below (grid, bands). `Plot` uses it for its series.

### Canvas

`gfx::Canvas` draws pixels into a `gfx::Image` (lines, anti-aliased lines,
shapes, gradients, images, sprites, bitmap text, scrolling). Draw a picture
once, then show it with `ImageView` or `Painter::image`. Details and every
primitive are in [GRAPHICS.md](GRAPHICS.md).

---

## The layout engine

A `Layout` is a cheap handle to a shared node (`std::shared_ptr`): copies
share the node, so you can build a part once and place it in several
branches (`responsive()` usually does).

### When it runs

`App::setLayout(root)` keeps a copy of the root, adds every widget of the
tree to the App in tree order (`Layout::widgets()`; `framed` adds the panel
before the content, so the panel is drawn underneath), and marks the
layout. Then **every frame** `App::frame()` calls `root.apply(screen())`,
after `onLayout`. Re-applying every frame is what makes hidden widgets
collapse at once and wrapping toolbars take the rows they need.

`apply(r)` first sets the bounds of **every** widget in the subtree to
empty, then places the ones on shown branches. Anything not placed (other
stack pages, other responsive choices, collapsed parts) ends with empty
bounds: not drawn, not hit by the mouse, skipped by Tab.

`setLayout()` again with a new tree removes the widgets of the old tree
from the App (those not also in the new tree), so switching whole screens
by switching trees is fine. `apply()` does not allocate once the tree is
built.

### Collapse rules

A node is collapsed when:

- its `showIf()` returns false; or
- it is a widget with `visible == false` (or a `framed` whose panel is not
  visible); or
- it is a container whose children are **all** collapsed (a container with
  no children is not collapsed; a spacer never is).

Collapsed children of a row/column get no size and no gap.

### Size resolution in a row / column

Given the length `total` along the axis and `n` shown children:

1. `avail = total - gap * (n - 1)`.
2. **Fixed, percent and fit first.** `fixed(n)` is n; `percent(p)` is
   `floor(avail * p / 100)`; `fit()` is the child's
   `preferredSize(r.width, r.height)` along the axis (the full container
   rectangle is offered). Each is clamped to its `atLeast` / `atMost`.
3. **Overflow.** If these exceed `avail`, they are shrunk **from the last
   child backwards** until they fit (the end gives way first).
4. **Flex shares.** What is left is shared by the flex weights
   (`floor(left * w / sum)`; the last flex child gets the rounding
   remainder). A flex child that would exceed its `atMost` is clamped and
   the surplus is shared again among the others (up to four rounds).
5. **Flex minimums.** Each flex child is raised to its `atLeast`. This may
   overflow.
6. **Placement.** Children are placed one after the other with the gap;
   any part past the container's end is cut (its rectangle clipped).

The cross axis is always the container's full width (in a column) or
height (in a row).

### The other nodes

| Node | apply(r) |
|------|----------|
| widget | `bounds = r` (after padding) |
| `framed(panel, inner)` | `panel.bounds = r`, `inner.apply(inset(r, 1))` |
| `overlay()` | every child gets `r` |
| `stack()` | `page()` (clamped to the children) gets `r`; default page 0 |
| `responsive()` | the first `when(minWidth, ...)` with `r.width >= minWidth`, else `otherwise(...)`; in the order added |
| `grid(n)` | the shown children in `n` equal columns and as many equal rows as needed, both with the gap |
| `spacer()` | nothing |

`padding()` is applied to `r` before anything else, on every kind of node.

### preferredSize of a tree

`Layout::preferredSize(w, h)`: a widget's own; `framed` adds 2 x 2; a
column adds heights (a `fixed` size counts as its value, limits apply) plus
gaps and takes the widest child; a row the same across; stack, overlay,
responsive and grid take the largest child; padding is added unless the
result is 0 x 0. A collapsed node is 0 x 0. This is what lets a `framed`
part be `fit()` in its parent.

### Using layouts without the App

`Layout::apply(rect)` can be called by anything: a custom container that
lays out its own children, a test. And the lower-level helpers in `ui.h`
split one rectangle without any tree:

```cpp
std::vector<gfx::Rect> parts = gfx::ui::splitRows(area, {gfx::ui::fixed(1), gfx::ui::flex(), gfx::ui::percent(25)}, 1);
std::vector<gfx::Rect> cols  = gfx::ui::splitColumns(parts[1], {gfx::ui::flex(2), gfx::ui::flex(1)});
gfx::Rect box = gfx::ui::centered(area, 40, 10);
```

`splitRows` / `splitColumns` always return one rectangle per size, together
covering the area (minus gaps); parts that do not fit get a zero length.
They treat `fit()` as `flex()` (there is no widget to ask). Use them in
`App::onLayout` (called on resize) to place widgets by hand, or in a
custom widget's `draw`.

---

## Actions internals

### The registry

`App::actions()` creates the `Actions` registry on first use. `add(id,
label, run)` appends a new action, or **replaces** an existing one with the
same id (all its keys and functions are reset). The returned `ActionRef`
sets the rest.

### Key matching

`Actions::handleKey` walks the actions in the order added, and each
action's keys in order; the first chord that matches wins. A chord matches
when `key`, `ctrl` and `alt` are equal, and:

- the chord has `shift = true` (`shiftKey()`): the event must have Shift;
- otherwise, for **special keys** (arrows and every key value `>= KeyUp`:
  Home, End, PgUp/PgDn, Insert, Delete, F1-F12 ...; plus Tab and Enter):
  the event must not have Shift (so Shift+→ is not →);
- otherwise (printable characters, Esc, Backspace): Shift is ignored, since
  `'A'` already differs from `'a'`.

A matching action that is disabled (`enabled()` returns false) or has no
`run` is skipped, and later actions with the same key are tried. So two
actions may share a key when at most one is enabled at a time (for example
Space as "Play" while stopped and "Pause" while playing).

Actions are only consulted after the focused widget and the `bindKey`
bindings declined the key, and never while a popup is open.

### Labels, ticks, enabling

- `currentLabel()` is `labelFn()` when set, else `label`. Use
  `.label(fn)` for "Pause" / "Resume".
- `isChecked()` is `checked && checked()`; `isEnabled()` is `!enabled ||
  enabled()`. Both are evaluated when a menu is filled and when the toolbar
  draws, so they are always current.
- `trigger(id)` runs an enabled action with a `run`; false otherwise.

### Shortcut text and help

`Action::shortcut()` is `keyText` when set (the first `.key(k, text)` with a
text sets it, or `.keyText(text)`), else the first key's name:
`Ctrl+`/`Alt+`/`Shift+` prefixes, arrows as `←` `→` `↑` `↓`, Ctrl/Alt
letters in upper case (`Ctrl+S`), others from `terminal::keyName()` (`F5`,
`PgUp`, `a`).

`helpText(keyColumn)` lists every action **that has keys**, in the order
added. A group heading line is written whenever the group changes (so add
actions group by group). Each line is two spaces, all key names joined by
`", "` (or `keyText`), padded to `keyColumn` columns, then `help` if set,
else the current label. Show it with `app.message("Keys",
app.actions().helpText())`, a `TextView`, or a `ScrollView`.

### fillMenu

`fillMenu(menu, app, ids)` clears `menu.items` and adds one item per id:
`"-"` is a separator; an unknown id becomes a disabled `"(id?)"` item;
otherwise label, shortcut, ✓ and disabled state come from the action.
`onPick` is replaced with a function that triggers the picked id. Call it
each time before opening the menu so the state is current.

### Toolbar

- Items are buttons (`action(id)`, `button(label, fn)`) or menus
  (`menu(label, ids)` or `menu(label, fillFunction)`); a menu label gets
  `" ▾"` unless it contains one. Each item is drawn as `" label "`.
- `place(width)` flows the items left to right with `gap` columns between
  them, starting a new row when the next item would pass the width (with
  `wrap`, the default). `preferredSize(w, h)` runs the same flow and returns
  the rows used, so `fit()` gives the toolbar exactly the rows it needs at
  the current width. Without `wrap`, items that do not fit are not drawn
  and cannot be clicked.
- Clicks: Press highlights, Release on the same item activates it. A menu
  item fills its `Menu` (from the ids, or by calling your fill function),
  places it under the item and opens it as a non-modal popup.
- Keys (when focused by Tab): ←/→ select, Enter/Space/↓ activate.
- `focusOnClick()` is false: see [the Widget contract](#the-widget-contract).
- Labels, ✓ (drawn as an accent background) and disabled state are read
  from the actions at every draw.

---

## Popups and focus

`App::openPopup(widget, modal)`:

- removes the widget from the popup stack if it was already there, records
  the current focus, pushes the widget, adopts it and focuses it;
- popups are drawn after all normal widgets, in order, each with a shadow;
  a modal one darkens everything below it;
- the top popup gets every key; keys it declines continue to `bindKey`
  bindings (actions are skipped while any popup is open). The built-in
  `Dialog`, `InputDialog`, `Menu` and `PopupList` take every key, so
  bindings never fire under them; a custom popup that returns false for
  keys lets bindings through;
- mouse events inside the top popup go to it; a Press outside closes a
  non-modal popup (and is swallowed); outside a modal one everything is
  swallowed; Esc closes a non-modal popup if it declined Esc.

The popup's `bounds` are in screen cells, set before opening:
`Menu::place(x, y, screen)`, `PopupList::place(anchor, screen)`,
`Dialog::place(screen, width)`, `InputDialog::place(screen, width)`.

`App::closePopup(widget)` removes it and **returns the keyboard focus to the
widget that had it when the popup opened**, whether the popup closed by a
pick, Esc or a click outside. If that widget is gone (removed from the App
meanwhile) the focus goes to the popup below, or with no popups left and
`autoFocus` on, to the first focusable widget. A widget removed from the App
is also removed from the stack and from the saved focus records.

A `Dropdown` inside a container records the App's focused widget (the
container) when it opens and focuses it again after the pick, so the
container gets the keys back.

`App::message`, `ask` and `confirm` reuse one dialog object each (owned by
the App), placed centred on `screen()` and opened modal. Calling `ask` again
while it is open reconfigures the same dialog.

---

## Timers and the time source

- `App::now()` is the monotonic clock in seconds (`CLOCK_MONOTONIC`), or the
  function given to `setTimeSource()`.
- `every(s, fn)` first runs at `now() + s` (s at least 1 ms), then every
  `s`. `after(s, fn)` runs once at `now() + s`. Both return an id for
  `cancelTimer(id)`.
- Timers run at the start of `frame()`, never during `dispatch()`. Each due
  timer runs **at most once per frame**: after running, a periodic timer's
  next time is `max(due + period, now)`, so a slow frame does not cause a
  burst of catch-up calls, and periods shorter than the frame time behave
  as "once per frame".
- The due timers are collected first, then run: a timer may add or cancel
  timers (including itself) safely.
- `notify()` uses the same clock for its expiry (`noticeActive()`).

`setTimeSource()` moves the existing timers to the new clock (each keeps the
time it had left), so timers created before a `TestScreen` (which installs
its own clock) still fire after `advance()`.

---

## Event filters

`app.eventFilter = [&](const Event& e) { ...; return swallow; };` sees every
event before anything else (including resizes). Uses:

- recording keys for a macro, or replaying them via `dispatch()`;
- global shortcuts that must win over a focused text field (Ctrl+Q, a
  push-to-talk key);
- debugging: show the last event in an overlay.

```cpp
std::string lastKey;
app.eventFilter = [&](const gfx::ui::Event& e) {
    if (e.type != gfx::terminal::EventType::Key) return false;
    lastKey = gfx::terminal::keyName(e);                     // e.g. for an overlay
    if (e.ctrl && e.key == 'q') { app.quit(); return true; }  // wins over text fields
    return false;
};
```

`onUnhandled` is the opposite end: it gets events nobody used (programs
whose main view is not a widget, such as a radio's tuning keys; combine it
with `app.clearFocus()`).

---

## Your own main loop

`run()` is optional. Any loop that calls `dispatch()` for input and
`frame()` for output works:

```cpp
#include <graphicx/tui.h>
#include <string>

int main() {
    using namespace gfx::ui;
    App app;
    Label status("own loop");
    app.setLayout(column().add(status, fixed(1)));

    gfx::terminal::Session session;          // full screen until it goes away
    session.enableMouse(true);
    std::string out;
    bool done = false;
    app.bindKey('q', [&]() { done = true; });

    while (!done && !gfx::terminal::Session::interrupted()) {
        gfx::terminal::Event e;
        // Wait up to 16 ms for input; use the time for your own work.
        if (session.readEvent(e, 16)) {
            app.dispatch(e);
            while (session.readEvent(e, 0)) app.dispatch(e);   // drain bursts
        }
        // ... poll sockets, advance an emulator, read audio ...
        out.clear();
        app.frame(out);                       // timers, layout, draw, diff
        session.write(out);
    }
}
```

`examples/ui-main-loop.cpp` is a complete program built this way.

To share a loop with sockets, pipes or audio, wait on all of them at once
and use `readEvent(e, 0)` (no wait) for the terminal:

```cpp
#include <graphicx/tui.h>
#include <poll.h>
#include <unistd.h>
#include <string>

// Feeding Graphicx from a poll() loop that also watches a socket.
void runWithSocket(gfx::ui::App& app, int socketFd) {
    gfx::terminal::Session session;
    session.enableMouse(true);
    std::string out;
    while (!app.quitting() && !gfx::terminal::Session::interrupted()) {
        pollfd fds[2] = {{STDIN_FILENO, POLLIN, 0}, {socketFd, POLLIN, 0}};
        poll(fds, 2, 33);                                   // ~30 frames per second
        gfx::terminal::Event e;
        while (session.readEvent(e, 0)) app.dispatch(e);    // keys / mouse / resize
        if (fds[1].revents & POLLIN) { /* read the socket, update widgets */ }
        out.clear();
        app.frame(out);
        session.write(out);
    }
}

int main() { return 0; }
```

Notes:

- `Session::readEvent` reports a pending resize first (as
  `EventType::Resize`); `dispatch()` handles it. `Session::resized()` is the
  same flag, if you poll it yourself (both clear it).
- `Session::interrupted()` becomes true after Ctrl+C, SIGTERM or SIGHUP.
- The input mode (`terminal::makeRaw()`) switches off canonical mode, echo,
  IEXTEN, XON/XOFF flow control and CR/NL translation, so **Ctrl+S and
  Ctrl+Q reach the program** (bind them freely) and Ctrl+S cannot freeze the
  output. ISIG stays on, so Ctrl+C still only sets the flag above.
  `makeRaw(termios&)` is public for programs that set up the terminal
  themselves.
- `session.enableMouse(true, true)` also reports the pointer's movement with
  no button held (`MouseAction::Move`), for hover effects.
- You can parse input bytes yourself with `terminal::parseEvent(bytes,
  event)` (for example input arriving over a network connection) and
  dispatch the events.
- `frame()` output is just bytes. You may send them anywhere: a socket (a
  remote terminal), a file (a replay). Use `app.setScreenSize(c, r)` when
  the target is not the local terminal.
- Without a terminal at all (servers, tests) call `setScreenSize()` and
  `frame()`; `TestScreen` does exactly that.
- Frame pacing is yours: call `frame()` only when something changed or at a
  fixed rate; it is safe to call it more or less often.

---

## Testing without a terminal

`TestScreen` runs an App offscreen at a fixed size with a clock you move:

```cpp
#include <graphicx/tui.h>
#include <cassert>
#include <cstdio>

int main() {
    using namespace gfx::ui;
    App app;
    int presses = 0;
    Button ok("OK");
    ok.onPress = [&]() { ++presses; };
    TextInput name("name");
    StatusBar status;
    app.setLayout(column().add(name, fixed(1)).add(ok, fit()).add(spacer(), flex()).add(status, fixed(1)));

    TestScreen screen(app, 40, 6);           // 40 x 6 cells, clock at t = 1000 s
    assert(screen.contains("[ OK ]"));
    screen.type("Ann");                      // the first focusable widget has the keys
    assert(name.text == "Ann");
    assert(screen.clickText("OK") && presses == 1);
    screen.key(gfx::terminal::KeyEnter);     // the click focused the button
    assert(presses == 2);

    app.notify("saved", 2);
    screen.frame();
    assert(screen.row(5).find("saved") != std::string::npos);
    screen.advance(3);                       // the clock moves; the notice is gone
    assert(screen.row(5).find("saved") == std::string::npos);

    int x, y;
    assert(screen.find("OK", x, y));
    assert(screen.at(x, y).fg == app.theme().text || screen.at(x, y).fg == app.theme().accentText);
    screen.resize(20, 6);                    // as a terminal resize
    assert(screen.columns() == 20);
    std::printf("tests OK\n%s\n", screen.text().c_str());
}
```

What it does:

- The constructor calls `setScreenSize(columns, rows)`, installs a clock
  starting at t = 1000 s, and draws a frame.
- Every input method dispatches synthetic events, then draws one frame:
  `key(k, shift, ctrl, alt)`, `type(text)` (each code point as a key, one
  frame at the end), `click(x, y, button)` (Press + Release),
  `clickText(text)` (clicks the middle of the first occurrence; false if not
  shown), `drag(x0, y0, x1, y1)` (Press, four Drag steps, Release),
  `wheel(x, y, up)`.
- `advance(seconds)` moves the clock and draws: timers fire and notices
  expire deterministically. `resize(c, r)` sends a Resize event.
- Reading: `row(y)` (trailing spaces trimmed), `text()`, `contains()`,
  `find(text, x, y)`, `at(x, y)` (the `Cell`, for colour and attribute
  checks, not range-checked), `columns()`, `rows()`.

Patterns:

- **Build the App exactly as the program does**, ideally with a function
  shared by `main` and the test (`void buildUi(App&, Model&)`).
- **Assert on the model, not only the screen**: `clickText("Save")` then
  check the variable changed.
- **Colours and focus**: compare `at(x, y).fg` with `app.theme().focus`,
  `.attrs & Bold`.
- **Layouts**: `resize()` and check `widget.bounds`.
- **Time**: `advance()` fires timers whenever they were created.
- **Screenshots in tests**: `screenshot(app)` after a frame gives the
  picture; compare pixels or save it for a manual look.

`examples/ui-testing.cpp` is a complete example, and the library's own
tests (`tests/test_*.cpp`) are many more.

---

## Exports

### Screenshots

`screenshot(app)` rasterises the cells of the last frame
(`App::surface()`). Each cell becomes a `cellWidth` x `cellHeight` box
(`ScreenshotOptions`, default 8 x 16): background, then the glyph in the
foreground colour, then underline / strike.

- Text: the 5x7 font scaled by `cellWidth / 6` across and `cellHeight / 8`
  down, centred (5 x 14 pixel letters at 8 x 16). Bold draws twice, one
  pixel apart (`boldThicker`).
- Half blocks, eighths and quadrants: exact fractions of the box.
- Braille: 2 x 4 dot boxes of `w/2` x `h/4`, each dot a square of
  `max(1, box - box/3)` pixels centred in its box.
- Box drawing: light lines `max(1, w/8)` thick, heavy `max(2, w/4)`,
  double lines two light lines `max(1, w/6)` from the centre; rounded,
  dashed corners and lines; shades `░▒▓` as 25/50/75 % mixes.
- Attributes: Dim, Reverse, Underline and Strike are applied; Italic and
  Blink are ignored. Unknown glyphs (CJK, emoji) show a small hollow box.

`drawCell(image, box, cell, options)` is the per-cell function, public so you
can rasterise cells of your own (a custom Surface, a terminal recording).
`screenshot(surface, cells)` crops; `screenshotWidget(app, widget)` crops to
a widget's bounds.

### renderImage: charts at pixel resolution

`renderImage(plot, image, area, theme[, options])` draws a `Plot` again,
from its data, at the image's resolution: bands, a dotted grid at the plot's
ticks, the series (each value maps to a pixel column, peak-preserving when
there are more values than columns, linear in between when fewer; filled
series shaded at `fillAlpha`), markers with a label box and axis labels.
The y range is `plotRange(plot, lo, hi)`: `yMin..yMax` when set, else the
data's range with the plot's `symmetric` / `minSpan` rules, without the
terminal's smoothing (`rangeFall`), so an export shows the data as it is.
Exact geometry (for overlays and tests) is in the comment of `renderImage`
in `export.h`.

`renderImage(waterfall, image, area, theme)` draws the raw rows
(`Waterfall::rows()`, kept only when `keepRows > 0`) through the waterfall's
colormap, stretched to the area, newest at the top; without raw rows it
scales `history()` (the widget's own cell-resolution picture). Set
`waterfall.keepRows` to the number of rows you want available for export.

### ImageComposer

A vertical stack of sections, all `width` pixels wide; each section is drawn
**when it is added** (the widgets may change afterwards). `custom(height,
fn)` gives you a `Canvas` with the clip set to the section:

```cpp
#include <graphicx/tui.h>
#include <cmath>
#include <cstdio>

int main() {
    using namespace gfx::ui;
    gfx::Theme theme = gfx::theme("cyan");
    Plot plot;
    plot.setXRange(0, 1).setYRange(-1, 1);
    std::vector<double> y;
    for (int i = 0; i < 2000; ++i) y.push_back(std::sin(i * 0.01) * std::cos(i * 0.0013));
    plot.series.push_back(Plot::Series(y, true));    // filled, theme accent

    // 1. One chart into part of your own picture.
    gfx::Image page(1200, 800, theme.background);
    ChartImageOptions o = ChartImageOptions::from(plot);
    o.lineWidth = 2;
    o.fontScale = 2;
    renderImage(plot, page, gfx::rect(20, 20, 1160, 500), theme, o);

    // 2. A report with a section drawn by your own code.
    ImageComposer report(800, theme);
    report.caption("Signal", 20, "run 42")
          .plot(plot, 240)
          .custom(60, [&](gfx::Canvas& c, const gfx::Rect& area) {
              c.fillRoundRect(gfx::inset(area, 8), 6, theme.panel);
              c.text(gfx::inset(area, 8), "CUSTOM SECTION", theme.accent, gfx::Align::Center,
                     gfx::Font::Font5x7, 2);
          })
          .text("Line one\nLine two", 1);
    std::string error;
    bool ok = report.save("report.png", error) && gfx::savePng("page.png", page, error);
    std::printf("%s %dx%d sections=%d\n", ok ? "saved" : error.c_str(), report.width(), report.height(),
                report.sections());
}
```

`section(i)` returns where section i is; `png()` returns the bytes (for
sending over a network); `clear()` starts again. PNG encoding is
`gfx::encodePng` (`png.h`): its own deflate with fixed Huffman codes and the
best PNG filter per row; grey images are written as 8-bit greyscale.

---

## Performance

### Bytes per frame

The output is proportional to the number of **changed** cells, not the
screen size. Rough costs per changed cell, in truecolor: the character
(1-3 bytes of UTF-8), plus a cursor move (up to about 9 bytes) when it does
not follow the previous changed cell, plus each colour that differs from the
previous cell sent (up to about 17 bytes per colour in truecolor, 9 in
256-colour mode), plus attributes when they change. An unchanged screen costs about 20
bytes. So:

- Animated parts cost what they change. A scrolling waterfall or a full
  picture rewrites every cell it covers each frame; a ticking clock a few.
- Neighbouring cells of the same colours are cheap (no SGR between them).
- Avoid gratuitous change: a spinner or a blinking element in a corner
  costs little, but recolouring a whole panel every frame (for example a
  background gradient that moves) costs the whole panel.

### Colour modes

`app.setColorMode(gfx::ColorMode::Palette256)` sends the nearest xterm-256
colour (`nearestPaletteIndex`, exact; a ~2 MB table built on first use,
about 0.2 s). Shorter SGR sequences and works in old terminals, at the cost
of exact colours. Truecolor (`ColorMode::TrueColor`) is the App's default.
Changing the mode repaints everything once.

### SSH and slow links

- Lower the frame rate: `app.run(15)`. Timers still work; they just run at
  most once per frame.
- Use Palette256.
- Keep big animated areas small, or update them at a lower rate than the
  rest (an `every(0.2, ...)` timer for the waterfall).
- Synchronized output (always on) prevents tearing in terminals that
  support it.

### CPU and allocations

- `frame()` redraws every widget every frame into memory; this is fast
  (microseconds for typical screens) but not free. Keep `draw()` cheap:
  no file access, no big allocations, cache wrapped text and scaled
  pictures, reuse vectors (`clear()` keeps capacity).
- Reuse the `std::string` you pass to `frame(out)`: `out.clear()` keeps its
  memory, as `run()` does.
- `Painter::image` allocates its scaling tables on each call; an
  `ImageView` with a big picture is scaled every frame. For a static
  picture in a fixed-size area, prescale it once (`Canvas::drawImage(src,
  targetRect)`) to the pixel size of the area.
- `Plot` with `maxDecimation` handles many more points than dots at the
  cost of a pass over all values; give it the resolution you need.
- `TextView` keeps `maxBytes` (16 KiB by default) of text and re-wraps only
  when the width or the text changes.
- Layouts are re-applied every frame; trees of a few dozen nodes cost
  nothing measurable. `preferredSize()` of `fit()` children is called each
  frame, so keep it cheap.

---

## Threads

The UI is **single-threaded**. `App`, widgets, layouts and actions are not
thread-safe, and nothing in Graphicx locks. Everything that touches them
must run on the thread that calls `run()` (or `dispatch()`/`frame()`).

To show data produced on another thread:

1. The producer writes into a buffer protected by a `std::mutex` (or a
   lock-free queue).
2. A timer on the UI thread (`app.every`) takes the data under the lock and
   copies it into the widgets.
3. Keep the critical section tiny: `swap` vectors instead of copying.

```cpp
#include <graphicx/tui.h>
#include <atomic>
#include <chrono>
#include <cmath>
#include <mutex>
#include <thread>
#include <vector>

int main() {
    using namespace gfx::ui;
    App app;
    Plot plot;
    plot.series.push_back(Plot::Series());       // theme colour, not filled
    app.setLayout(column().add(plot));

    std::mutex lock;
    std::vector<double> latest;          // written by the reader, read by the UI
    bool fresh = false;
    std::atomic<bool> stop(false);

    std::thread reader([&]() {           // e.g. an audio or network thread
        double t = 0;
        while (!stop) {
            std::vector<double> block(256);
            for (size_t i = 0; i < block.size(); ++i) block[i] = std::sin(t + i * 0.1);
            t += 0.2;
            {
                std::lock_guard<std::mutex> g(lock);
                latest.swap(block);      // cheap: no copy under the lock
                fresh = true;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
    });

    app.every(1.0 / 30, [&]() {          // UI thread: copy in, then draw
        std::lock_guard<std::mutex> g(lock);
        if (!fresh) return;
        plot.series[0].y.swap(latest);
        fresh = false;
    });
    app.bindKey('q', [&]() { app.quit(); });
    app.run();
    stop = true;
    reader.join();
}
```

Do not call `app.notify()`, `app.quit()` or any widget method from the
other thread; set a flag (`std::atomic<bool>`) and act on it in the timer.
`TextView::append()` and the `push*()` / `set()` methods of the views are
cheap, so draining a queue of messages into them in a timer is fine.

---

## Untrusted text and pictures

Programs built on Graphicx often show data from outside: radio messages,
network peers, files. This is what the library guarantees, and what stays
the program's job.

### What Graphicx guarantees

- **No control character reaches the terminal from any widget.** Every
  code point stored into a `Cell` goes through `gfx::ui::safeCodePoint()`:
  C0 controls (ESC, BEL, BS, CR, LF, TAB ...), DEL and C1 controls (some
  terminals read U+009B as CSI), and U+2028 / U+2029 become a space; bidi
  embeddings, overrides and isolates (U+202A-U+202E, U+2066-U+2069, which
  can make text read differently from what it is), surrogates and values
  above U+10FFFF become U+FFFD. `Display::render` and `renderLines` filter
  every code point again when they write bytes.
- **Invalid UTF-8 is harmless.** `nextCodePoint()` is strict: invalid bytes,
  overlong forms (`"\xC0\x9B"` can never become ESC), surrogates and
  values above U+10FFFF decode to U+FFFD, one byte at a time.
- **Characters of uncertain width cannot move other text**: the Display
  moves the cursor explicitly after them.
- **Input is parsed defensively** (`parseEvent`): malformed, overlong and
  unknown sequences are skipped, numbers saturate, nothing recurses or
  reads out of bounds. `Rect::right()` / `bottom()` saturate instead of
  overflowing on hostile sizes.
- **Pictures have limits.** `loadImage` / `loadImageFromMemory` check the
  header **before** decoding (no allocation for a picture that is too big).
  The default `ImageLimits()` accepts every format up to 16384 x 16384 and
  64 M pixels in all. `RasterView` keeps at most `maxPixels` (16 M by
  default; a fax that never ends drops its oldest rows), and a `TreeNode`
  frees any depth of subtree without recursion.
- **Decoding memory is budgeted.** Whatever the compressed data claims
  (a zlib bomb inside a small PNG, say), the decoder may allocate at most
  `pixels x 24 + 8 MB` for the size the header declared; past that the
  load fails with an `ImageError`.
- **`savePng` is atomic.** It writes a temporary file next to the target
  and renames it into place: a crash never leaves half a picture, and a
  symbolic link at the path is replaced, not written through.

### What the program must still do

- **Pass limits for pictures from outside.** Formats you do not expect
  are attack surface; `untrustedImageLimits()` allows JPEG and PNG only, at
  most 4096 x 4096 and 4 M pixels:

  ```cpp
  try {
      gfx::Image slide = gfx::loadImageFromMemory(bytes.data(), bytes.size(), gfx::rgb(0, 0, 0),
                                                   gfx::untrustedImageLimits());
      view.image = slide;
  } catch (const gfx::ImageError& e) {
      log.appendLine("[bad]picture refused:[/] " + gfx::ui::escapeRich(e.what()));
  }
  ```

  Adjust a copy (`gfx::ImageLimits l = gfx::untrustedImageLimits();
  l.formats |= gfx::FormatGif;`) when you need more. `detectImageFormat()`
  tells what bytes look like without decoding them.
- **Do not put outside text into RichText markup unescaped.** Text from
  outside may contain `[bad]` or `[#000000]` (hiding the rest of a line).
  Use `escapeRich(text)` when mixing it with your own tags, or turn markup
  off (`TextView::setMarkup(false)`, or a plain `Label`).
- **Sanitize text you write elsewhere.** The guarantees above cover what
  widgets draw. Before writing outside text to a file, a log, standard
  output or a window title, pass it through `gfx::ui::sanitize(text)`
  (`keepNewlines` false to turn `'\n'` into spaces too).
- **Write `Cell::ch` through `safeCodePoint()`** in custom code that fills
  cells directly instead of using `Painter`.
- **Keep the UI on one thread.** Widgets are not thread-safe; feed them
  from a network or decoder thread as shown in [Threads](#threads).

---

## Extending the library

New widgets, drawing primitives and examples are welcome. Read
[CONTRIBUTING.md](../CONTRIBUTING.md) first: strict C++11 with no
dependencies, the file header block, a comment on every public member (this
documentation is written from them), the two-level API rule (simple
constructors and defaults for juniors, public fields, chainable setters and
virtual hooks for seniors), keyboard and mouse equivalence, backward
compatibility, no allocation per frame, and a `TestScreen` test for every
behaviour.

Where things go: data displays in `views.h`, controls in `controls.h`,
charts in `charts.h`, the basic set only in `widgets.h`; a new public
interface header is also added to `tui.h`.
