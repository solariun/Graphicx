# Contributing to Graphicx

Thank you for helping. Graphicx is small on purpose: one C++11 library with no
dependencies that draws pictures, animations and whole user interfaces in a
text terminal. This page tells you how the code is organised, the rules every
change follows, and how to add a widget, a drawing primitive or an example
without breaking anyone.

## The layers

```
 pictures                 graphicx.h  canvas.h  color.h  image_io.h  png.h
   Image, Rgb, Canvas (shapes, text, images), colormaps, PNG out, files in
 terminal                 terminal.h
   Session (raw mode, alternate screen, mouse), events, keys, size
 cells                    ui.h
   Cell, Surface, Painter (text, boxes, pixel modes), DotCanvas, Display
   (only changed cells sent), splitRows/splitColumns, Size, Extent
 widgets                  widgets.h   (+ views.h controls.h charts.h richtext.h)
   Widget, App (focus, mouse, popups, timers, notices), ~40 widgets
 composition              layout.h  actions.h  dialogs.h  form.h
   layout trees, actions/menus/toolbars, ready-made dialogs, forms
 tools                    testing.h  export.h
   TestScreen (offscreen testing), screenshots and chart exports to PNG
```

A layer only uses the layers above it. Pictures know nothing about the
terminal; cells know nothing about widgets; widgets know nothing about the
program that uses them.

## The rules

1. **Strict C++11.** Every file compiles with
   `-std=c++11 -pedantic-errors -Werror=c++14-extensions -Werror=c++17-extensions -Wall -Wextra`
   and no warning, on clang and GCC. No `auto` return types, no generic
   lambdas, no `std::make_unique`, no `[[attributes]]`, no digit separators.
2. **No dependencies.** Only the C++ standard library and the operating
   system. Third-party code (stb_image) lives in `third_party/` and is included
   with `-isystem`.
3. **Every file starts with the header block**: the two title lines, the SPDX
   line, `File:`, then *What this file does* (with a short usage example),
   *How it fits in*, and *Contributing* (what to watch when you change it).
   Copy it from any file in `src/`.
4. **Comment every public member**: what it is, its units, its default. The
   documentation (`docs/REFERENCE.md`) is written from these comments; if a
   comment is wrong, the docs are wrong.
5. **Two levels in every API.** A junior must get something good in one line
   with the defaults; a senior must be able to change everything. In practice:
   - constructors that take what most people set (`Slider("Volume", 0, 100, 80)`);
   - public fields for direct access, plus chainable `setXxx(...)` methods that
     return `*this` (`slider.setStep(5).setOnChange(f)`) — never a member
     function with the same name as a field;
   - virtual hooks (`draw`, `handle`, `preferredSize`, `focusOnClick`) for
     custom widgets;
   - everything themed: use the `Theme` passed to `draw()`, never fixed
     colours (unless the program asked for one with a `useColor`-style field).
6. **Keyboard and mouse.** Every interactive widget works with both. Every
   action a key does should also be reachable by clicking (see `actions.h`).
7. **Backward compatible.** Programs built on Graphicx must keep compiling.
   Add, don't rename; if something must go, keep the old name working and say
   in the comment what replaces it.
8. **No allocation per frame** in drawing paths once sizes are stable, and no
   output except through `Display` (only changed cells are sent).

## Adding a widget (checklist)

1. Pick the header by kind: `views.h` (displays of data), `controls.h`
   (things you click and type into), `charts.h` (charts), `widgets.h` (the
   basic set only). Declare the class in `namespace gfx::ui`, derived from
   `Widget`.
2. Public fields with defaults set in the constructor; `setXxx` setters;
   callbacks as `std::function` fields named `onSomething`.
3. Implement `draw(Painter&, const Theme&, bool focused)`. Draw only inside
   the painter (it is clipped to your bounds; coordinates are local). Use
   `t.text`, `t.dim`, `t.accent`, `t.accentText`, `t.panel`, `t.border`,
   `t.focus`, `t.good`, `t.warn`, `t.bad`.
4. Implement `handle(const Event&)` if it is interactive: mouse coordinates
   arrive local to your bounds; return `true` when you used the event.
   Return `focusable()` true if it takes keys; override `focusOnClick()` to
   return false if clicking it should not steal the keyboard (toolbars).
5. Implement `preferredSize(width, height)` so `fit()` works in layouts.
6. Write tests with `TestScreen` (`testing.h`): build a tiny App, lay your
   widget out, click and type, and read the screen back with `row()`,
   `contains()`, `at(x, y).fg`. Add them to the test file of the header you
   used (`tests/test_views.cpp`, `tests/test_controls.cpp` ...).
7. If you made a new public header, include it from `include/graphicx/tui.h`
   (the one include beginners use).
8. Add a short example to `docs/REFERENCE.md` and, if it is a big feature, a
   recipe to `docs/COOKBOOK.md` and a program to `examples/`.
9. Update `spec.md` (the changelog row and the section of the layer).

## Building and checking

```bash
make                 # library, tools, examples
make test            # every test program (they print PASS/FAIL lines)
make examples        # bin/example-*
```

Before sending a change:

```bash
for f in src/*.cpp tests/*.cpp examples/*.cpp tools/*.cpp; do
  c++ -std=c++11 -pedantic-errors -Werror=c++14-extensions -Werror=c++17-extensions \
      -Wall -Wextra -Iinclude -isystem third_party -fsyntax-only "$f" || echo "FAILED: $f"
done
make test
```

Try interactive changes in a real terminal too, at a small size (80x24) and a
large one, in truecolor and with `ColorMode::Palette256`.

## Tests

- `tests/test_graphicx.cpp`: pictures, rendering, palettes.
- `tests/test_ui.cpp`: cells, painter, display, the basic widgets.
- `tests/test_core.cpp`: layouts, actions, toolbar, dialogs, notices, timers.
- `tests/test_views.cpp`, `tests/test_controls.cpp`, `tests/test_export.cpp`:
  the newer widgets, forms, charts and exports.

Each prints one `PASS`/`FAIL` line per check, then `N checks, M failures`, and
exits non-zero on failure. Keep them deterministic: `TestScreen` gives you a
fixed screen size and a clock you move yourself (`advance(seconds)`).

## Documentation

- `README.md`: what Graphicx is, a 10-line program, a tour.
- `docs/GUIDE.md`: the tutorial (juniors start here).
- `docs/GRAPHICS.md`: pictures, drawing, animation.
- `docs/ADVANCED.md`: custom widgets, layout internals, actions, testing,
  performance.
- `docs/REFERENCE.md`: every public class and function.
- `docs/COOKBOOK.md`: recipes.
- `spec.md`: the specification (decisions, requirements, evidence, open
  problems); a change in behaviour is written there first.

## Commits

One topic per commit, a short imperative title ("Add a TreeView"), a body
that says what changed and why. The tests and the strict build must pass at
every commit.

## License

Graphicx is MIT. By contributing you agree that your contribution is released
under the same license. Code you bring from elsewhere must have a compatible
license, and its notice goes with it (see `third_party/`).
