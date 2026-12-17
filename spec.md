# Graphicx — Specification (SDD), v1.0.0

**What it is.** Graphicx is a C++11 library with no dependencies that draws pictures, animations, video and
complete user interfaces in a text terminal (Linux, macOS; any terminal with ANSI colours, truecolor or xterm-256).
It has layers that build on each other — pictures, drawing, cells, widgets, composition, tools — and every layer is
usable alone (§0.1). It is designed for every level of experience: one-line defaults that look good for beginners,
and full control (custom widgets, own main loop, offscreen testing) for experts (D5).

**Status (2026-11-29).** Pictures, drawing, cells and the first widget set were committed on 2026-11-24/25
(`ed3f135` … `f7e3cbb`). v1.0.0 adds the application core (layouts, actions, toolbar, dialogs, notices, timers,
TestScreen), the views (text log, strip, raster picture, scroll view, level meters), rich text, the controls (drop-
down, spin box, check list, tree, key–value list, form; sortable tables, closable tabs), charts (heatmap, gauge),
exports (screenshots, chart images, image composer), the `tui.h` umbrella header, the documentation set and the
examples, and two security reviews of the whole library (D13, R12; the second, independent one: E7). **Verified:** 653 self-test checks in 7 programs
pass (§10), also under AddressSanitizer and UndefinedBehaviorSanitizer; every source compiles under D3; TUIRadio (the
largest program built on it) runs entirely on it. **Not verified:** a Linux build of this version (P1).

This file is normative: a change of behaviour, API, file layout or tests is written here first. Where this file and
the code disagree, the disagreement is a defect to be resolved here first.

**Repository:** github.com/solariun/Graphicx. **Author:** Gustavo Campos. **License:** MIT (D2).

### Changelog

| Date | Change |
|---|---|
| 2026-12-15 | **PolarPlot, Scatter circles, BarChart colours and reference** (TUIRadio D65, its GNSS screen: "visual accuracy for the satellites and all graphical and visual elements"). `charts.h` gains `PolarPlot`: a sky plot (zenith in the middle, horizon at the edge, north up, east right; rings at chosen elevations, default 30 and 60; a dotted ring at the elevation mask; a dotted cross; N E S W), markers as labels at azimuth / elevation in their own colour (bold when `filled`, dim when predicted), braille trails, `onSelect` on a click, the selected marker reversed, `cellOf` / `markerAt`; directions below the horizon or not finite are skipped. `Scatter::Circle` / `circles` / `setCircles`: rings (CEP, 2DRMS) under the points with a label, in the fitted range; NaN, infinite, non-positive or absurdly large ones skipped. `BarChart::Bar` gains `color` / `useColor` and constructors (`{label, value}` still compiles); `BarChart::reference`: a dim tick in the gaps at a threshold (NaN default: none). Nothing changes for existing users. `test_export` 122 → 141 checks (circle labels and colour, the fitted range, hostile circles; bar colours, the reference ticks; polar: compass, zenith in the middle, east on the right, south half way down, below the horizon hidden, click selects, reversed, empty click, predicted dim, dots, NaN and a 3 x 2 area). REFERENCE, GUIDE, README. **Also:** a focused widget that the layout hides (empty bounds: a page switched away) no longer takes keys; they go on to the bindings and actions as with nothing focused (TUIRadio's arrows stopped tuning after its GNSS tabs were clicked and the screen closed). `test_core` 74 → 75 (failed before the fix). |
| 2026-12-12 | **Toolbar::alert** (TUIRadio D61, its emergency panel: "if the button on a visually easy accessible top way"). `Toolbar::alert(id, label)`: an action button drawn bold on the theme's `bad` colour whatever its state, inverted (`bad` text on `text`) while its action is checked or the button is held; otherwise an action item as any other (keys, click, menus unchanged). Nothing changes for existing users. `test_core` 69 → 74 checks (shown with the others; bold on `bad`; a plain action not red; runs and is inverted while checked; red again when unchecked). REFERENCE. |
| 2026-12-11 | **Waterfall: row marks and a scale; TextView: a colour per line that is not markup** (TUIRadio D58, its tone waterfall for FT8 / FT4 / JS8 / MTX: "the caller written on the tone waterfall at its tone, a line at every slot", "the color highlight for FT8/4"). `Waterfall::markRow(color, rowsAgo)` (a one-pixel line across a row) and `labelRow(x, text, color, rowsAgo)` (text on a row at x 0-1, over the theme's background, cut at the right edge): both belong to their row, scroll with it and drop off the bottom with it; `rowsAgo` places them on an older row; false when that row is not in the picture; `maxMarks` (512) bounds them; `clearMarks()`, `markCount()`; `clear()` drops them. Lines are drawn on a copy of the picture, so the rows stay clean. `showScale`, `scaleMin` / `scaleMax` / `scaleTicks` / `formatScale`: the top cell row a scale, the picture under it. `TextView::append(text, Rgb)` / `appendLine(line, Rgb)`: a colour run kept beside the text (byte offsets, moved when old text is dropped), drawn as a literal span even with `markup` on: text from outside is coloured without ever being parsed as tags. Nothing changes for existing users (all off by default). `test_ui` 206 → 240 checks (a line on its row, one row down, three down; labels literal, an escape byte never in a cell; moved with their row; refused off the picture or NaN; all gone off the bottom; maxMarks; the scale's labels and the picture under it; coloured lines with markup on and off, kept through `maxLines` and `maxBytes` trimming, forgotten by `clear`). REFERENCE. |
| 2026-12-11 | **BigText: `scale`** (TUIRadio's TV channel badge, "overlay in BIG LETTERS the channel number and the name of the channel", must be drawn by Graphicx widgets, not by the program). `int scale` (default 1, so nothing changes for existing users; 1 … `kMaxScale` = 8, outside it the nearest): every font pixel `scale` x `scale`, the margin with it; only the characters in view are still rendered (D13). `test_ui` +3 checks (5x7 HalfBlocks at 2: 24 x 8 cells for "AB", drawn, the margin untouched; 0 is 1). REFERENCE. |
| 2026-12-10 | **Splitter: panes resized with the mouse, horizontal and vertical** (TUIRadio: "I want to be able to resize vertically using mouse ... also port it on Graphics to be horizontal and vertical"). New `Splitter` widget (widgets.h) and `split(splitter, first, second)` layout node (`Layout::Kind::Split`). `vertical`: side by side, the bar a column; else stacked, the bar a row. `onBorder`: no cell of its own, the bar on the first pane's last row / column (a framed panel's border), only a grip (`═` / `║`) drawn until dragged. `fraction` (the first pane's share, NaN / out of range = 0.5), `minFirst` / `minSecond` (default 3), `onChange` when a drag ends; left button only. A collapsed pane gives the other all of the area and empties the bar's bounds. The bar comes after its panes in the widget list (drawn over them, first under the mouse). `test_core` 54 → 69 checks (both directions, the border mode, limits, resize keeps the share, hidden pane, NaN, other buttons). REFERENCE, COOKBOOK (4b), README. |
| 2026-12-09 | **make updates the git submodules first** (asked by Gustavo: TUIRadio and Graphicx "must run" `git submodule sync --recursive` and `git submodule update --init --recursive`, "and only have UPDATE=0 to avoid"). Every `make`, in a git checkout (`.git` a directory, or a file inside another project), first syncs and updates the submodules recursively and says so in one line; offline or on failure it warns on stderr and builds as it is. `make UPDATE=0` skips it. Graphicx has no submodules today: this keeps it the same as the projects that use it. |
| 2026-12-09 | **Gauge: the value can be typed** (D15), asked by Gustavo: "for the gauge the value must be editable, so if the user wants to enter the value manually just click and do it; also, checking the range and value is paramount". `Gauge::setEditable(true)` (default off: a gauge that shows a measurement stays read-only) makes it focusable; a click on the value, Enter, or a digit typed while focused opens the value for editing (the current number filled in; a digit starts afresh). Enter takes it only when it is valid: a number (`,` or `.` as the point, an optional sign, at most one point, optionally followed by the gauge's own units, spaces and case ignored), finite, within min … max (both included, whichever is larger), and accepted by the program's `setValidator` (empty text = accepted); then `value` is set and `onChange(value)` runs. Anything else is refused: the field turns the theme's bad colour and the reason replaces the label ("not a number", "below 0", "above 100", or the validator's text) until the text changes; Esc cancels; losing the focus keeps a valid entry and drops an invalid one (a value is never set to something refused). The number is read in the C locale whatever the program's (under de_DE `strtod("33.5")` gives 33; the gauge gives 33.5), and the number filled in is plain digits, never an exponent (`%.4g` would fill 12345 as `1.234e+04`, which Enter would then refuse). `editing()`, `editText()`, `editError()`, `beginEdit()`, `cancelEdit()`, `commitEdit()`; at most 32 printable characters typed. `test_controls`: 123 → 152 checks (17 gauge checks: not editable by default, click opens, 150 / -5 / abc / 12abc / 1e3 / 1.2.3 / empty / a sign alone / other units refused with the value untouched, "75 %" and "33,5" taken, min and max included, the validator, Tab with a refused and a valid entry, the 32-character cap, a reversed range, the plain pre-fill). `ui-charts`: the RPM gauge takes whole RPM typed. |
| 2026-12-08 | **SegmentDisplay: the middle bar as thin as the others; RasterView::mode / dots.** (TUIRadio: "I am hating this new LCD bulged center, please fix it"; "on FAX and SSTV ... add the [s] to change the type of the randering, cycling between the available modes on Graphicx".) The middle bar (g) was a pixel row thicker whenever that kept the upper and lower sides the same height; now every bar is `t` thick and the spare row goes to the lower sides (a real display's lower half is a little taller). `RasterView` gains `PixelMode mode` (default HalfBlocks, so nothing changes for existing users), `setMode()` and `DotOptions dots`; the cells it takes are the same in every mode. Tests updated and added (braille and dots modes). |
| 2026-12-08 | **LogicView; rich-text backgrounds `[on COLOR]`** (nanoemu: "make the ociloscope better", "see the FFT and a waterchannel, even on the digital"). `ui::LogicView` (charts.h): a logic analyzer / multi-channel oscilloscope, one lane per channel on a shared time axis; digital channels as levels, edges and an activity shade where changes outrun the columns; analog ones as braille envelopes; a label column with per-channel info, a division grid, labelled cursors, a selected channel (↑/↓, clicks; `onSelect`, `onActivate`), the time under the pointer for clicks, drags and the wheel (`onMouse`), scrolling to keep the selection in sight; `traceArea`, `timeAt`, `columnOf`, `channelAt`. Rich text: `[on #rrggbb]` / `[on accent]` ... `[/on]` set a background (`RichStyle::background`, `bgRgb`; `richBackground`); `drawRichLine` paints it under that text only. Tests in test_views.cpp and test_export.cpp; REFERENCE.md updated. All suites pass, also under ASan/UBSan. |
| 2026-12-08 | **PixelMode::Dots, Dither, DotOptions; Plot::Style::Dots** (TUIRadio: "can we port this kind of imaging rendering like that with dots ?", a fastfetch logo in braille dots). `Painter::image` (and `ImageView::dots`) gains a dots-only braille mode: the background is left as it is, a dot is lit where the picture is brighter than one cut for the whole picture (`DotOptions::threshold`, default 128; `invert` lights the dark parts), with `Dither::None` (hard cut), `Ordered` (4 x 4 Bayer, the default; the screen keeps its place in r) or `Diffuse` (Floyd-Steinberg over the visible cells), and each cell coloured by the average of its lit pixels. Bounded by the visible cells like the other modes. Tests: exact dots, invert, empty cells keep the background, the pixels' colour, mid grey about half lit by both dithers, a huge r partly off screen; test_security draws a large picture with it. `Plot::Style::Dots` (TUIRadio: "also add that to the tuiradio main wave type"): the thin dotted line over a halftone of braille dots under every series with fill, a 4 x 4 Bayer screen from 55 % of the dots at the top of the plot to 10 % at the floor, coloured 85 % to 35 % of the line's colour; the background untouched; the line drawn after the halftone so its cells keep its colour; tested (nothing above the line, background kept, denser higher up). All suites clean under ASan + UBSan. |
| 2026-12-07 | **SegmentDisplay margins and unit; Toolbar::bar; Button::padded / solid; Form::sectionTitles** (for TUIRadio: "make the lcd display looks right", "make a side to side background color to make it look like a menu", "add a callapce all and expand all at the top right of the setting pannel [-][+]", the step's "[match]" button). SegmentDisplay: from 4 rows a glass pixel row under the digits as over them (the middle bar a row thicker when that keeps the upper and lower sides equal), `unit` drawn on the glass after the digits on the last row, counted by `columnsFor`. Toolbar: `bar` fills the whole width (gaps and the row's end) in one colour, items on it. Button: `padded` (false: the label alone, a 3-column "[-]"), `solid` (the accent toned down, accent text, when idle). Form: `sectionTitles()`. Tests: test_ui (the margins, the equal sides, the unit), test_core (the bar side to side), test_controls (unpadded button, solid colour, sectionTitles). Docs: REFERENCE.md. |
| 2026-12-07 | **Gauge::setNoValue** (field `noValue`, default "-"): the text a NaN value shows, so a small gauge without room for its label can still say what it is ("SWR -", TUIRadio's SWR dial before any TUNE). Tests: test-export (+1). |
| 2026-12-07 | **TextInput::setText resets the scroll**: a field scrolled by a long text (an `App::ask` dialog reused after a file path) kept that scroll, so a shorter new text lay out of sight and the field looked empty; now the scroll restarts and `draw` scrolls to the cursor. Tests: test-controls (+1 `testTextInputSetTextScroll`, fails without the fix). |
| 2026-12-07 | **SegmentDisplay bigger and with separate segments** ("make the LCD digits bigger and with distinct digits like in the image"): `digitHeight` (rows, ≥ 3) next to `digitWidth`; every segment a separate bar, sides between the bars and bars between the sides, so the corners stay glass and no two segments touch (digits under 5 columns keep the corners joined: too small to read otherwise); bars two thick from 7 x 7; a point takes its width plus one column. **ListBox** without a border no longer paints its unselected rows with the screen background (black on dark themes): they lie on what is under the list, so a list inside a panel has the panel's colour ("the default background must be the same dim color of the theme and not black"). Tests: test-ui (+5). |
| 2026-12-07 | **SegmentDisplay** (asked for TUIRadio's dial: "like a digital 8 segments display, but like an old LCD, with color and background like the image"): digits, '-', '.' and ' ' as a seven-segment LCD in three rows of upper half blocks (six pixel rows: margin, top segment, upper and lower halves); dark segments (`lit`) on grey-green `glass`, unlit segments as faint `ghost`s, each point in a three-column gap of its own so it never merges with a digit; `digitWidth` (≥ 3), `columnsFor`, `segments`. Tests: test-ui (+5). |
| 2026-12-05 | `TextInput::masked`: the text drawn as • (U+2022), one per character, cursor and editing unchanged; `Form::password(label, &value, placeholder)` adds a masked text field (TUIRadio's ICOM radio passwords). The value itself is kept as typed. Tests: test-controls (+1 `testFormPassword`). |
| 2026-12-05 | `Table::scrollBar` (default true): a scroll bar (│ track, █ thumb) when the rows do not fit, in the frame's inner margin (a column of its own without a border); a click or drag on it scrolls there. The selection is brought into view only when it changes, so the wheel can scroll away from it (it was pulled back on every draw). Tests: test-controls (+4). |
| 2026-12-02 | **Diagonal arrows in screenshots**: `export.cpp` draws ↗ ↘ ↙ ↖ (U+2196–2199) as it already drew ← ↑ → ↓ (MapView's markers point their way). `test_maps` +1 (33). |
| 2026-12-02 | **MapView** (asked for TUIRadio's ADS-B flight map: "a Map … so it will show where it is live"): `maps.h` / `src/maps.cpp`, a map of the earth in braille dots — polylines in latitude / longitude with a style (coast, border, water, route) or their own colour, kept with bounding boxes so only what is in view is drawn, segments clipped before rastering, points closer than a dot skipped; markers with an arrow by heading (8 directions; a dot without one), a label and a detail line placed where they do not overlap, a highlight (the theme's bad colour) and a trail; range rings round a home position with their distances, a dotted grid of meridians and parallels on views wider than 2000 km, a scale bar; equirectangular projection round the centre (longitudes wrap at ±180°), `cellOf` / `placeAt` / `markerAt`; the wheel zooms about the pointer, a drag pans, a click selects a marker (`onSelect`), arrows / `+` / `-` / Home; `onViewChange`. `tests/test_maps.cpp` (32 checks: projection both ways, wrap, clamping and NaN, lines, arrows, labels, rings, scale, selection, zoom about the pointer, drag, keys, a world-long segment at a 1 km view, 60 000 points under 50 ms a frame). Docs: REFERENCE, GUIDE, README. |
| 2026-12-01 | **Scatter and Timeline** (asked for TUIRadio's VARA HF panel): `charts.h` gains `Scatter` (points in braille dots on a square plane, coloured by density through a colormap or in one colour, reference crosses, axes, a fitted or fixed range, a title) and `Timeline` (lanes of labelled, coloured spans along an axis, lane names, axis numbers with units, a cursor line, a highlighted selection, `onSelect` on a click). `tests/test_export.cpp`: `testScatter`, `testTimeline` (98 checks). Docs: REFERENCE, GUIDE, README. |
| 2026-11-30 | **Example screenshots and `gfx-snap`** (asked by Gustavo: "run all examples, save a screenshot and add it to the README"): `tools/gfx-snap.cpp` runs any program in a pseudo-terminal of a given size (POSIX `posix_openpt`, no library), reads what it writes through a small terminal emulator into a `ui::Surface` (UTF-8; cursor moves, erase, scrolling, auto-wrap, the alternate screen; SGR attributes and colours: 16, 256 and 24-bit), optionally types keys at given times, and saves `screenshot()` of the screen as PNG at a given time or when the program ends; then it ends the program (`q`, then SIGTERM, then SIGKILL). `make screenshots` runs all 39 examples through it (`docs/img/examples/<name>.png`, 1.1 MB); the README's example tables show each one's screen. Each picture is what the example really drew, not a mock-up. |
| 2026-11-30 | **The Graphicx logo** (D14), asked by Gustavo ("create a full set of logos and options … make it part of the repo in the logos"): `logos/` holds the brand set — the wordmark `graphicx` with the mark on its right; the mark is one terminal character cell holding 2 × 4 pixels in eight colours (amber → teal): pictures inside a text cell, which is what the library does. Variants: horizontal for dark and light backgrounds, single-colour white and black, stacked, mark alone, app icon (dark and light tiles), favicon, a 1280 × 640 banner for GitHub's social preview (dark and light), a contact sheet of every option, and the logo drawn by Graphicx itself (`gfx-convert`: truecolor half blocks to `cat`, and plain ASCII). Every SVG is outlined paths (no font needed); every PNG is rendered from its SVG. The README opens with the logo (dark or light by the reader's theme) and has a *Logo* section. |
| 2026-11-30 | **Display inside another program's screen** (asked for TBoyEmu's Quadrants / Braille picture modes): `Display::setOrigin(x, y)` draws the surface with its top-left cell at that 0-based terminal position (default 0, 0: as before); `Display::setSynchronized(bool)` (default true) leaves out the `?2026h` / `?2026l` wrapper for a program that wraps the whole frame itself. `test_ui` +checks. |
| 2026-11-29 | **Plot::Style::AsciiLine**: the ASCII line of `Ascii` without the glow, the background untouched (as `Line` is to `Shaded`). `test_ui` +2 checks. |
| 2026-11-29 | **Plot::Style::Ascii** (asked for TUIRadio: "plain ASCII line but filled … in the background color like you did"): the line in plain ASCII — `'` `-` `_` by the value's height inside its cell (thirds), `|` over the rows a steep step crosses — one character per cell column (the column's largest point with `maxDecimation`), in the series' colour; for series with `fill`, the same height-graded background glow as Shaded under the line; no braille at all (terminals and fonts without it). `test_ui` +6 checks (165). |
| 2026-11-29 | **Plot::Style::Shaded** (asked for TUIRadio: "a soft version of the color of the dotted line … like in radios … must respect the theme"): a thin dotted line over a glow of the series' own colour (the theme's accent unless the series has its own) for every series with `fill`; the glow is the cells' background, only in cells wholly under the line (never above the dots), blended by height — 45 % of the colour at the top of the plot to 5 % at the floor — into whatever background is there (theme, bands, grid), so strong signals glow and the noise floor stays faint; series without `fill` stay a plain line. `test_ui` +10 checks (159), under two themes. |
| 2026-11-29 | **Form: buttons wrap** — a run of buttons wider than the form goes on over the next rows instead of being cut (`[ Ren…`); `contentHeight` counts the rows; `test_controls` `testFormButtonWrap` (+5 checks, 123). |
| 2026-11-29 | **Plot: trace style and a labelled strip** (asked for TUIRadio: SDR++'s band plan, and thin traces — Gustavo: "much more neat"). `Plot::Style` (`AsSeries` — each `Series::fill` as before, the default; `Line` — every series a thin dotted line; `Filled` — every series filled to the bottom) in `Plot::style`. `Plot::Span {x0, x1, color, label}` in `Plot::spans`: one row at the top of the plot area (`spansAtBottom`: the bottom), each span in its colour, its label centred when it fits, in black or white by the colour's luminance; spans out of view skipped; drawn before the markers, so marker lines cross the strip. `Plot::markerLabelsAtBottom`; marker labels move one row inwards when the strip is on their edge. `test_ui` +25 checks (149). |
| 2026-11-29 | **Collapsible Form sections** (asked for TUIRadio's SDR++-style settings): `Form::section(title, open)` draws `▼ title` / `▶ title` and folds the fields up to the next separator or section (closed fields get empty bounds: no rows, no focus, no clicks); `setSectionOpen`, `sectionOpen`, `onSectionToggle`; `test_controls` `testFormSections` (118 checks). |
| 2026-11-29 | **Final independent security review** (E7): `TextInput` cursor clamped in `handle()` (a heap over-read/write after `text` was shortened by the program); `TreeView` expander click selects and runs `onSelect` first, then checks the node still exists before expanding (a use-after-free when the callback rebuilt the tree); stb_image allocations go through a per-thread budget (`pixels × 24 + 8 MB`), so a zlib bomb inside a small PNG (1,076 MB) is refused at 8.8 MB; `savePng` writes atomically (`mkstemp` + full write + `fchmod 0644` + `rename`: never a partial file, never through a link); rich-text tags looked for within 26 bytes (no quadratic scan on `[[[[…`); `TextView` trimming keeps a literal `[[`; `Painter::bar`/`columnBar` clip in double arithmetic (no int overflow on huge values); U+25FD/U+25FE/U+00AD no longer assumed narrow; `test_security` 110 checks (`testFinalReview`). |
| 2026-11-29 | **Security review** (D13, R12): `ui.h` gains `safeCodePoint`, `isSafeCodePoint`, `sanitize` — C0, DEL and C1 controls are stored and shown as a space, bidi overrides/isolates, surrogates and invalid code points as U+FFFD, when a code point enters a Cell and again when bytes leave (`Display`, `renderLines`); strict UTF-8 decoding (overlong forms, surrogates, cut sequences → U+FFFD); an explicit cursor move after characters of uncertain width; `terminal.cpp`: iterative parser, saturating parameters, mouse coordinates clamped, `makeRaw` (IXON/ICRNL/IEXTEN off, ISIG kept — Ctrl+S/Ctrl+Q reach programs); `image_io.h`: `ImageFormat`, `ImageLimits` (default 16384² / 64 M pixels), `untrustedImageLimits()` (JPEG/PNG, 4096², 4 M pixels), header checked before decoding, `detectImageFormat`; lifetimes: `App::~App` detaches its widgets, `App::attached`, callbacks run on copies, deferred `Form::clear`, timers re-checked before running; iterative `TreeNode`; linear-time `wrap`/`wrapRich`, at most 32 open markup tags; `RasterView::maxPixels`; bounded `StripView`, `Painter::image`, `BigText`, screenshots; saturating `Rect::right/bottom`, 64-bit `intersect`/`inset`, NaN-safe conversions in Canvas, layouts, plots, exports; `TextInput` refuses control and bidi characters; thread-safe PNG CRC table; `tests/test_security.cpp` (103 checks). |
| 2026-11-29 | **Fixes from writing the documentation and examples**: timers set before `setTimeSource` keep their time left; a second `setLayout` removes the old tree's widgets; a disabled action no longer hides a later one on the same key; `StatusBar::showTooltips` (the focused widget's `tooltip`, which had never been shown); `Slider` default format `%g` (100, not 1e+02); constructors for `Plot::Series` / `Marker` / `BandArea` (the brace forms still work); `Waterfall` keeps rows added before it has a size; `ScrollView` adopts its content; empty `Heatmap` column labels take no room; `Session::enableMouse(on, motion)` and `App::mouseMotion` (hover); `CheckList` keys start on the first item; menu separators joined to the frame; bordered `Table` cells kept off the frame; no empty last row in `TextView`; `Layout::apply` allocation-free; `ui::renderLines`; `tui.h`; `canvas.h` comments corrected. 11 regression checks in `test_core`. |
| 2026-11-29 | **v1.0.0, the complete toolkit.** New headers `layout.h`, `actions.h`, `dialogs.h`, `testing.h`, `views.h`, `richtext.h`, `controls.h`, `form.h`, `charts.h`, `export.h`, `tui.h`; `Widget::preferredSize` and `focusOnClick`; `App` gains `run()` without a Session, `setLayout`, `setScreenSize`/`screen`, `now`/`setTimeSource`, `every`/`after`/`cancelTimer`, `notify` (StatusBar or toast), `actions`/`trigger`, `message`/`ask`/`confirm`, `eventFilter`, `adopt`, `widgets()`; popups give the focus back to where it was; `Size` gains `fit()` and `atLeast`/`atMost`; `Extent`; `Rect ==`; chainable `setXxx` setters on the basic widgets; `Plot` smooth automatic range (`symmetric`, `rangeFall`, `minSpan`); `Panel::onTitleClick`; `Waterfall::keepRows`/`rows()`/`history()`; `Table` sorting and column widths; `Tabs` closable; tests `test_core`, `test_views`, `test_controls`, `test_export`; `docs/` (GUIDE, GRAPHICS, COOKBOOK, ADVANCED, REFERENCE), `CONTRIBUTING.md`, this file; examples `ui-*`, `gfx-*`. Defects found and fixed: `autoFocus` gave the keyboard to a toolbar (clicks then stole the arrow keys); closing a popup by clicking outside put the focus on the first widget; `Ctrl+s` shown instead of `Ctrl+S`. |
| 2026-11-25 | Tabs drop their padding when they would not fit (`f7e3cbb`). PNG writer with its own deflate (`b03690b`). |
| 2026-11-25 | Drawing canvas, interface toolkit and full terminal input (`c06f4d5`): `canvas.h`, `color.h`, `ui.h`, `widgets.h` (App and ~25 widgets), mouse and events in `terminal.h`. |
| 2026-11-24 | Pictures, animation and video (`ed3f135`); exact 256-colour lookup; contrast and brightness; MIT license. |

### How to read this document

§0 decisions, §1 files and build, §2 requirements (**R**), §3 architecture, §4–§9 each layer as built, §10 evidence
(**E**), §11 open problems (**P**), §12 plan, §13 glossary. "As built" means read from the code on 2026-11-29.

## 0. Decisions

### 0.1 The layers

```
 pictures      graphicx.h image_io.h png.h        Image, render(), Screen, load / save
 drawing       canvas.h color.h                   Canvas, fonts, colormaps, themes
 cells         ui.h                               Surface, Painter, DotCanvas, Display, Size, Extent
 widgets       widgets.h views.h controls.h       App + ~40 widgets
               charts.h richtext.h
 composition   layout.h actions.h dialogs.h form.h
 tools         testing.h export.h
 umbrella      tui.h (everything for interfaces)
```

A layer uses only the layers above it.

### 0.2 Decisions

| # | Decision | Why |
|---|---|---|
| D1 | **No dependencies.** The C++ standard library and POSIX only; stb_image (public domain/MIT) in `third_party/` for loading pictures; PNG writing with our own deflate. | Copy-in friendly; static builds (TUIRadio's D6). |
| D2 | **MIT.** | Usable by any project, including GPL ones (TUIRadio). |
| D3 | **Strict C++11**: `-std=c++11 -pedantic-errors -Werror=c++14-extensions -Werror=c++17-extensions -Wall -Wextra`, no warning. | The owner's rule for all projects. |
| D4 | **Only changed cells are sent** (`Display` diffs the `Surface`; colours re-sent only when they change). | Works over SSH; 60 fps video. |
| D5 | **Two levels in every API.** Constructors taking what most people set; public fields; chainable `setXxx` setters returning `*this` (never a method named like a field); `std::function` callbacks `onXxx`; virtual hooks for custom widgets; `tui.h` so a beginner needs one include. | "Simple calls for a junior to make something beautiful, ways for a senior to really go beyond" (Gustavo, 2026-11-29). |
| D6 | **Everything themed.** Widgets draw with the `Theme` passed to `draw()`; fixed colours only when the program asks (`useColor`). | Every theme works everywhere. |
| D7 | **Keyboard and mouse for everything**; actions (`actions.h`) give every key a menu item or button and generate the help. | Gustavo: "all keys must have at least a mouse button of clickable object". |
| D8 | **Layouts are trees applied every frame** (`App::setLayout`): hidden widgets collapse, sizes follow the window, toolbars wrap; widgets on branches not shown get empty bounds (not drawn, not clickable). | No rectangle arithmetic in programs; correct after every change. |
| D9 | **Widgets stay flat in the App**; containers that own children (Form, ScrollView) draw them through sub-Painters and forward events, giving them the App with `App::adopt`. | Simple routing; containers stay possible. |
| D10 | **Backward compatible.** Additions only; old programs (`onLayout`, `bounds`, `bindKey`) keep working. | TBoyEmu and TUIRadio build on earlier versions. |
| D11 | **Testable offscreen.** `TestScreen` fixes the size and the clock, sends input, reads the cells back. | Interfaces get unit tests without a terminal or waiting. |
| D13 | **Untrusted input is the normal case.** Text drawn by any widget may come from outside (files, networks, radio): no control character, bidi override or invalid UTF-8 can reach the terminal from any widget, enforced at the lowest layer (storing into a Cell, and again on output) so no widget can forget it. Pictures from outside are loaded with `untrustedImageLimits()`. Terminal input is parsed without recursion and with bounds. Programs remain responsible for markup (`escapeRich` or `setMarkup(false)`), for files they write, and for locking (widgets are single-threaded). | TUIRadio shows text and pictures received over the air; a sender must not be able to drive the terminal (escape injection), spoof text direction, or exhaust memory. |
| D14 | **One logo, drawn from its idea, portable everywhere.** The mark is a character cell split into 2 × 4 pixels — the braille cell, Graphicx's finest resolution — each pixel in one colour of an amber → teal ramp; the name is lowercase, set in Inter Display SemiBold with −3 % tracking and converted to outlines, so no file needs a font and the shapes never change with the reader's system. Colours: `#FFB000 #FF7A1A #FF4D6D #E040A0 #8B5CF6 #3B82F6 #06B6D4 #10E0B0`; text `#F4F1EA` on dark, `#121216` on light; background `#0E0E12`. Clear space around the logo: the width of one mark column. The mark never changes order, proportion or colours; the single-colour versions are for one-colour printing only. *Rejected:* Apple's SF Pro (the first draft: its licence does not allow it in a logo shipped with an MIT library); live text in the SVG (looks different on every system); a hand-drawn wordmark (less refined than the look Gustavo chose). Inter is © The Inter Project Authors, SIL Open Font License 1.1: outlined artwork is not font software, the font itself is not in the repository. | Gustavo (2026-11-30): "I loved this … make it part of the repo". |
| D15 | **A typed value is checked before it is taken, never after.** An editable gauge sets its value only from text that parses completely as a number in its range (and passes the program's own check); a refused entry stays visible in the bad colour with its reason, so the user sees why and fixes it. Editing is opt-in, because most gauges show measurements. *Rejected:* clamping an out-of-range entry to min / max (the user would not get what they typed, silently); taking the leading number of "12abc" as `strtod` does (SpinBox's leniency: not acceptable where the value matters); editing every gauge by default (a click on a meter would start typing over live data). | Gustavo (2026-12-09): "checking the range and value is paramount". |
| D12 | **Pictures out**: screenshots rasterise the cells (8×16 px default, built-in 5×7 font); charts export at full resolution from their data; `ImageComposer` stacks sections into reports. | Programs save "what you see" and reports without drawing code. |

## 1. Files and build

| Path | Contents |
|---|---|
| `include/graphicx/graphicx.h`, `src/graphicx.cpp` | `Image`, `Rgb`, `Options`, `render`, `Screen`, palettes |
| `include/graphicx/image_io.h`, `src/image_io.cpp` | `loadImage`, `loadImageFromMemory` (stb_image) |
| `include/graphicx/png.h`, `src/png.cpp` | `savePng`, PNG bytes |
| `include/graphicx/terminal.h`, `src/terminal.cpp` | `Session`, `size`, `Event`, `parseEvent`, `keyName` |
| `include/graphicx/color.h`, `src/color.cpp` | colours, colormaps, `Theme`, `theme(name)` |
| `include/graphicx/canvas.h`, `src/canvas.cpp`, `src/font_data.h` | `Rect`, `Canvas`, fonts |
| `include/graphicx/ui.h`, `src/ui.cpp` | `Cell`, `Surface`, `Painter`, `DotCanvas`, `Display`, `Size`, `Extent`, `splitRows/Columns` |
| `include/graphicx/widgets.h`, `src/widgets.cpp` | `Widget`, `App`, the basic widgets |
| `include/graphicx/layout.h`, `src/layout.cpp` | `Layout`, `column/row/stack/overlay/grid/framed/responsive/spacer` |
| `include/graphicx/actions.h`, `src/actions.cpp` | `Action`, `ActionRef`, `Actions`, `fillMenu`, `Toolbar` |
| `include/graphicx/dialogs.h`, `src/dialogs.cpp` | `InputDialog`; App services (run, layout, time, timers, notices, dialogs) |
| `include/graphicx/views.h`, `src/views.cpp` | `TextView`, `StripView`, `RasterView`, `ScrollView`, `LevelMeter` |
| `include/graphicx/richtext.h`, `src/richtext.cpp` | markup, `RichLabel` |
| `include/graphicx/controls.h`, `src/controls.cpp` | `PopupList`, `Dropdown`, `SpinBox`, `CheckList`, `TreeNode`, `TreeView`, `KeyValue` |
| `include/graphicx/form.h`, `src/form.cpp` | `Form` |
| `include/graphicx/charts.h`, `src/charts.cpp` | `Heatmap`, `Gauge`, `Scatter`, `PolarPlot`, `Timeline` |
| `include/graphicx/maps.h`, `src/maps.cpp`, `tests/test_maps.cpp` | `MapView` |
| `include/graphicx/export.h`, `src/export.cpp` | `screenshot`, `renderImage`, `ImageComposer` |
| `include/graphicx/testing.h`, `src/testing.cpp` | `TestScreen` |
| `include/graphicx/tui.h` | the umbrella include |
| `tools/` | `gfx-convert`, `gfx-play`, `gfx-snap` (a program's screen as PNG, through a pseudo-terminal) |
| `examples/` | `ui-*` (interfaces), `gfx-*` (pictures), `hello`, `show-image`, `animation`, `canvas`, `dashboard` |
| `tests/` | `test_graphicx`, `test_ui`, `test_core`, `test_views`, `test_controls`, `test_export`, `test_security`, `test_maps` |
| `docs/` | `GUIDE.md`, `GRAPHICS.md`, `COOKBOOK.md`, `ADVANCED.md`, `REFERENCE.md`; `docs/img/examples/` the examples' screenshots (`make screenshots`) |
| `logos/` | the logo set (D14): `*.svg` outlined, `*.png` rendered from them, `graphicx-logo.ans` / `.txt` drawn by `gfx-convert` |
| `README.md`, `CONTRIBUTING.md`, `spec.md`, `LICENSE`, `third_party/stb_image.h` | |

**Make targets:** `make` (library `build/libgraphicx.a`, tools, examples), `make lib`, `make examples` (every
`examples/*.cpp` → `bin/example-<name>`), `make test` (every test program), `make screenshots` (every example run
through `gfx-snap` into `docs/img/examples/`), `make clean`.

## 2. Requirements

**R1 Build.** R1.1 C++11 strict (D3). R1.2 No dependencies (D1). R1.3 POSIX terminals (macOS, Linux).

**R2 Pictures.** R2.1 Any `Image` rendered as half blocks, coloured ASCII or plain ASCII, truecolor or 256 colours.
R2.2 `Screen` sends only changed cells (D4). R2.3 Load JPG/PNG/BMP/GIF; save PNG.

**R3 Drawing.** Lines (anti-aliased, thick, dashed), rectangles, rounded rectangles, circles, ellipses, arcs, pies,
polygons, gradients, images, two bitmap fonts, colormaps, themes.

**R4 Cells.** Surface, clipped Painter with local coordinates, boxes in 8 border styles, pictures in half blocks /
quadrants / braille / ASCII, braille dot plotting, a diff renderer with a cursor.

**R5 App.** Focus (Tab, Shift+Tab, click; `focusOnClick`), mouse routing (press, drag capture, release, wheel),
popups (modal or not; focus restored on close), key bindings and actions, an event filter, a frame loop
(`run`, or `dispatch` + `frame`), timers, notices, a fixed size and time source for tests.

**R6 Layout.** Trees of columns, rows, stacks, overlays, grids, framed panels and responsive choices; sizes
fixed / percent / flex / fit with limits; gaps and padding; collapse of hidden parts; applied every frame (D8).

**R7 Actions.** Named commands with keys (Ctrl, Alt, Shift), labels (fixed or computed), checked / enabled states,
groups and help lines; menus filled from them; a wrapping toolbar; generated help (D7).

**R8 Widgets.** The set in §6–§8, each themed, keyboard- and mouse-complete, with a preferred size.

**R9 Dialogs.** message, ask (with validation), confirm; notices in the status bar or as a toast.

**R10 Tools.** Offscreen testing (D11); screenshots and chart exports (D12).

**R12 Security.** R12.1 No byte sequence from any widget's text reaches the terminal as a control, escape or bidi
code. R12.2 Invalid UTF-8 never decodes to a control. R12.3 Hostile terminal input cannot crash, recurse deeply or
overflow. R12.4 Image loading refuses declared sizes over its limits before decoding. R12.5 No undefined behaviour
from NaN/Inf/huge values in drawing, layout, plots or exports. R12.6 Widget lifetimes: removing or destroying
widgets, and callbacks that replace themselves, are memory-safe as documented. R12.7 Decoding a picture never
allocates more than a budget set by its declared size (`pixels × 24 + 8 MB`), whatever its compressed data says.
R12.8 `savePng` never leaves a partial file and never writes through a symbolic link.

**R11 Documentation.** Every public member commented in its header; GUIDE, GRAPHICS, COOKBOOK, ADVANCED, REFERENCE;
examples for every widget and drawing feature; CONTRIBUTING.

## 3. Architecture

**Frame loop.** `App::run()` (or the program) repeats: read events (`Session::readEvent`) → `dispatch()` →
`frame()`. `frame()` runs due timers, applies `onLayout` (on resize) and the layout tree (every frame), clears the
`Surface`, draws `onDrawBackground`, every visible widget with bounds (in the order added; a sub-Painter clipped to
its bounds; `focused` = it has the keys and no popup is open), each popup (darkening the screen if modal, a shadow),
the toast (if no StatusBar showed the notice), `onDrawOverlay`, then `Display::render` appends only the changes.

**Event routing.** `eventFilter` first. Resize: relayout. Mouse: a drag or release goes to the widget that got the
press (capture); with a popup open, clicks inside go to it and a press outside closes a non-modal one; else the
topmost visible widget under the pointer; a press focuses it if `focusable() && focusOnClick()`; coordinates are made
local; unused events go to `onUnhandled`. Keys: the top popup or the focused widget, then Tab/Shift+Tab focus
movement (no popup), Esc closes a non-modal popup, then `bindKey` bindings, then actions (no popup), then
`onUnhandled`.

**Ownership.** The App does not own widgets (except its own dialogs and the toolbar's menus); programs keep them
alive longer than the App uses them. `Layout` is a shared handle.

## 4. Pictures and drawing (as built)

Unchanged in v1.0.0; see README §API and `docs/GRAPHICS.md`. `Rect` gained `==`/`!=`.

## 5. Cells (as built)

`Size` (ui.h) is `{kind Fixed|Percent|Flex|Fit, value, min, max}`; `fit()` is treated as `flex(1)` by
`splitRows/Columns` and resolved from `preferredSize` by layouts. `Extent {width, height}`.

## 6. App and the basic widgets (as built)

As R5. Time: `now()` is `CLOCK_MONOTONIC` unless `setTimeSource` replaces it. Timers due at `now()` run at the start
of the next `frame()` (periodic ones are rescheduled from their due time; an action may add or cancel timers).
Notices last `seconds` (default 4); a `StatusBar` with `showNotices` (default true) draws the active notice first,
coloured by its `Tone`, and marks it shown; otherwise a rounded toast is drawn bottom right. Dialog helpers keep one
dialog of each kind inside the App and reuse it (`ask`: centred, 64 columns, 6 rows; `confirm`: the safe answer
selected). Basic widgets gained `preferredSize` (Label: text or wrapped lines; Button: label + 4 or + 2; Toggle: +4;
Led; Meter 1 or 2 rows; RadioGroup; BigText measured; Slider/TextInput/ProgressBar/Sparkline 1 row; Separator),
chainable setters, `Plot` smooth range (grows at once, shrinks by `rangeFall` per frame; `symmetric` ±max×1.15;
`minSpan`), `Panel::onTitleClick`, `Waterfall` raw rows (`keepRows`, newest first), `Table` sorting (numbers by
value, text ignoring case; ▲/▼; `<` `>` `/` keys; `autoSort`, `onSort`, `-1` width = fit) and `Tabs` closing (×,
Delete, Ctrl+W).

## 7. Composition (as built)

**Layout** (`layout.cpp`): `apply(r)` clears the bounds of every widget in the subtree, then places the shown
branch. Column/Row: collapsed children (hidden widget; `showIf` false; all children collapsed) get nothing and no gap;
fixed/percent/fit are clamped by their limits, then cut from the end if they overflow; flex children share the rest
by weight, limited children giving the excess to the others (up to 4 rounds), minimums applied last (may overflow:
clipped to the container). Stack shows `page()` (clamped). Responsive picks the first `when(minWidth)` that fits, else
`otherwise`. Grid: equal cells, row by row. Framed: the panel gets the rectangle, the content `inset(r, 1)`.
`preferredSize` sums along the axis (fixed sizes count as given) and takes the maximum across.

**Actions** (`actions.cpp`): a chord with `shift = false` matches printable keys whatever Shift says and special keys
(≥ KeyUp, Tab, Enter) only without Shift; disabled actions ignore their keys. `shortcut()` shows `keyText` or the first
chord (arrows as ← → ↑ ↓, Ctrl/Alt letters upper-case). `fillMenu` rebuilds items (label, shortcut, ✓, disabled) and
runs the action on pick. `Toolbar` items: action buttons (✓ actions highlighted), plain buttons, menus (filled each
time they open, placed under the item); wraps when `wrap`; `preferredSize` = rows at the width; does not take the
focus on click (D7).

**Dialogs** (`dialogs.cpp`): `InputDialog` (label, input, hint or error line, clickable OK / Cancel; validation keeps
it open). **Form** (`form.cpp`): fields bound by pointer, written on every edit, read back by `refresh()` (every frame
with `autoRefresh`, except the field being edited); labels auto width; Tab / arrows move between fields; scrolls when
taller than its area.

## 8. Views, rich text, controls, charts (as built)

See the headers (fully commented) and `docs/REFERENCE.md`. Highlights: `TextView` follows its tail until scrolled
up (End or reaching the bottom resumes), trims by bytes or lines at line or UTF-8 boundaries; `RasterView` shows the
whole picture to scale when its height is known, else the newest rows across the width; rich-text markup leaves
unknown tags as text (so ordinary logs are safe); `Dropdown`'s list opens below (or above) and returns the focus.

## 9. Tools (as built)

**TestScreen**: fixes the App's size and clock (t = 1000 s, moved by `advance`), sends keys, typing, clicks, drags,
wheel, draws after each, reads rows/text/cells. **Exports**: `screenshot` rasterises cells (text in the 5×7 font
stretched to the cell, Latin-1 accents stripped, unknown code points as a hollow box; half blocks, quadrants,
braille, box drawing, shades); `renderImage(Plot)` draws series, fill, bands, markers, grid and axes at pixel
resolution (without `rangeFall` smoothing); `renderImage(Waterfall)` uses the raw rows (or the history);
`ImageComposer` stacks caption, text, plot, waterfall, image, gap and custom sections and saves PNG.

**gfx-snap** (`tools/gfx-snap.cpp`): runs a program in a pseudo-terminal (`posix_openpt`, `grantpt`, `unlockpt`; the
child gets its own session, the terminal as controlling terminal, `TIOCSWINSZ` of `-w` × `-h`, `TERM=xterm-256color`,
`COLORTERM=truecolor`, `COLUMNS` / `LINES`). Its output goes through an emulator into two `ui::Surface`s (main and
alternate screen): UTF-8 (every code point one column wide, through `safeCodePoint`; a broken sequence is U+FFFD),
CR LF VT FF BS TAB, ESC c / ESC M, CSI H f A B C D E F G ` d J K m s u, DEC private modes 7 (auto-wrap) and
47 / 1047 / 1049 (alternate screen; the cursor saved and restored), scrolling at the bottom row, at most 32
parameters per sequence, OSC and charset selections read and ignored; SGR 0–9, 22–29, 30–37, 38;5 / 38;2, 39, 40–47,
48;5 / 48;2, 49, 90–97, 100–107 (reverse is applied when the cell is written). Default colours `#E6E2D9` on
`#0E0E12`. `-k S:TEXT` writes TEXT at S seconds. The picture is taken at `-t` seconds or when the program closes its
terminal or exits (its remaining output read for up to 0.5 s), whichever comes first; `--trim` keeps the cells from the
top-left corner to the last non-blank one (a blank: a space on the default background), `--max-rows N` at most N
rows. Then a running program gets `q`, 0.5 s later SIGTERM, 0.5 s later SIGKILL. Exit 0 with the PNG written; 1 when
the terminal, the fork or the PNG fails; 2 on bad options. **`make screenshots`** (`tools/screenshots.sh`): every
example, in a temporary working directory, into `docs/img/examples/<name>.png` — interactive ones 120 × 36 after
3 s (`ui-dialogs` with `m` typed, `ui-main-loop` with Enter and 4 s, `ui-custom-widget` with a sine wave dragged with
SGR mouse reports), printing ones in a 200-row terminal (420 for `canvas`) trimmed to at most 48 rows,
`gfx-chart-image` / `gfx-png-save` / `ui-screenshot` as the PNG they write; the picture examples read
`logos/graphicx-banner-dark.png` by a relative name (no home directory in the pictures), `ui-file-browser` lists
`src/`.

## 10. Validation evidence

All on 2026-11-29, macOS (Apple clang), unless stated.

| # | What | Result |
|---|---|---|
| E1 | `make test` | test_graphicx 62, test_ui 140, test_core 52, test_views 83, test_controls 118, test_export 88, test_security 110: **653 checks, 0 failures**; the same with `-fsanitize=address,undefined`: no reports |
| E2 | Strict C++11 (D3) on every file of `src/`, `tests/`, `examples/`, `tools/` and `tui.h` | no error, no warning |
| E3 | TUIRadio on Graphicx v1.0.0 | its interface has no drawing code (`make check-no-render`), 24 interface checks through `TestScreen` at 160/100/80 columns, its 1,109 other checks pass; the snapshot PNG from `ImageComposer` viewed |
| E4 | Exports | screenshots of a full app, a composer report, gauges and every glyph class viewed (`tests/test_export.cpp` writes them with `GFX_EXPORT_SAMPLES=dir`) |
| E8 | `make test` with MapView (2026-12-02) | test_graphicx 62, test_ui 172, test_core 52, test_views 83, test_controls 123, test_export 98, test_security 110, **test_maps 33**: 733 checks, 0 failures; MapView: 60 000 points at the world view 2 ms a frame, a world-long segment at a 1 km view 0.15 ms (clipped) |
| E6 | Security review (R12) | hostile text (OSC/CSI, C1, overlong ESC, bidi, DEL/CR/BS, surrogates, invalid UTF-8) through every widget, toast, menu and dialog: output bytes contain only the library's own escape sequences; parser fed 200 k random inputs, rich text 3 k, 20 k mutated PNGs under ASan+UBSan: clean; a crafted 16384² PNG header refused before decoding; deep trees, quadratic wrapping, layout/canvas extremes, lifetime scenarios: covered by `test_security` |
| E7 | Final independent review | a second reviewer, not told the first one's findings, read every source: 7 defects (TextInput cursor, TreeView lifetime, zlib bomb in stb_image, partial PNG writes, `[[[…` scans, `[[` trimming, bar overflow), each fixed with a regression check in `testFinalReview`; ASan+UBSan clean |
| E5 | Examples | every `examples/*.cpp` built and run (interactive ones in a pseudo-terminal) |

## 11. Open problems

| # | Problem | Next step |
|---|---|---|
| P1 | No Linux build of v1.0.0 has been run (only macOS clang). | Build and `make test` on Linux (GCC, glibc and musl). |
| P2 | Double-width characters (CJK, many emoji) count as one column everywhere. | A width table in `columns()`, `Painter::text` and the screenshot. |
| P3 | Screenshots ignore italic and blink; Latin-1 accents are stripped. | Accented glyphs in the font. |
| P4 | `TextView` scrolled up can shift when old text is trimmed. | Keep the anchor line. |
| P5 | `SpinBox` arrows have no press-and-hold repeat. | A timer while pressed. |
| P6 | Clicks on a `Heatmap` cell report the upper of its two data rows (the mouse reports whole cells). | Use the mouse's pixel reporting where terminals have it. |
| P8 | stb_image's decoders are not hardened beyond the size limits; malformed data after a valid header is stb's to handle. | Keep stb_image current; untrusted pictures use `untrustedImageLimits()` (JPEG/PNG only). |
| P9 | A widget destroyed from inside its own callback is only safe for the cases in widgets.h (Button, Menu, Dialog, actions, Form, Toolbar); ListBox/Table/TreeView callbacks still touch the widget after calling back. | Defer with `app.after(0, ...)` (documented); make those callbacks copy-then-return. |
| P10 | `TextInput` cannot take characters from U+03E8 up (they collide with the special key numbers). | Move special keys above U+10FFFF. |
| P11 | A `Layout` that contains itself recurses forever; `RasterView` copies the picture every frame. | A visit guard; cache the scaled picture. |
| P7 | Widgets are not thread-safe; programs feeding data from other threads must lock. | Document (done); an optional post-to-UI-thread helper. |

## 12. Plan

| Version | Content |
|---|---|
| 1.1 | Linux CI build; double-width characters; a post-to-UI-thread helper; press-and-hold repeat |
| 1.2 | Text editing area (multi-line), date/time pickers, a command palette built on actions |

## 13. Glossary

**Cell**: one character position. **Surface**: what the screen should show. **Painter**: draws on part of a
Surface, clipped, in local coordinates. **Display**: sends the changes to the terminal. **Pixel mode**: how pixels
map to characters (half blocks 1×2, quadrants 2×2, braille 2×4). **Action**: a named command with keys, shown in menus
and toolbars. **Layout tree**: the description of where widgets go. **Collapse**: a hidden part taking no space.
**Toast**: a notice drawn in a small box when there is no status bar.
