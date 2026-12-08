// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   tests/test_security.cpp
//
//  What this file does
//  -------------------
//  Regression tests for the security and robustness rules: hostile text
//  (escape sequences, C0 / C1 controls, bidi overrides, invalid and
//  overlong UTF-8) never reaches the terminal through any widget;
//  terminal input parsing is bounded and never recurses; sizes, NaN and
//  huge coordinates never overflow or allocate without bound; image
//  decoding refuses decompression bombs before allocating; and objects
//  destroyed or replaced from callbacks are never used afterwards.  Prints
//  PASS/FAIL per check and returns nonzero on failure.
//
//  How it fits in
//  --------------
//  `make test` builds and runs it; everything runs offscreen.  Timing
//  checks use generous limits: they catch quadratic or unbounded work, not
//  small slowdowns.
// ============================================================================
#include <termios.h>

#include <chrono>
#include <climits>
#include <cmath>
#include <cstdio>
#include <limits>
#include <memory>
#include <string>
#include <vector>

#include "graphicx/actions.h"
#include "graphicx/canvas.h"
#include "graphicx/charts.h"
#include "graphicx/controls.h"
#include "graphicx/dialogs.h"
#include "graphicx/export.h"
#include "graphicx/form.h"
#include "graphicx/graphicx.h"
#include "graphicx/image_io.h"
#include "graphicx/layout.h"
#include "graphicx/png.h"
#include "graphicx/richtext.h"
#include "graphicx/terminal.h"
#include "graphicx/testing.h"
#include "graphicx/views.h"

using namespace gfx;
using namespace gfx::ui;
using gfx::terminal::Event;
using gfx::terminal::EventType;

namespace {

int checks = 0, failures = 0;

void check(bool ok, const std::string& what, const std::string& detail = std::string()) {
    ++checks;
    if (!ok) ++failures;
    std::printf("%s  %s%s%s\n", ok ? "PASS" : "FAIL", what.c_str(), detail.empty() ? "" : "  -- ", detail.c_str());
}

double seconds() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

// Everything hostile at once: OSC title + BEL, CSI clear screen, a raw C1
// CSI byte, an encoded C1 CSI (U+009B), an overlong ESC, a bidi override,
// DEL, CR, BS, a surrogate, a value above U+10FFFF, F5 and a cut sequence.
const std::string kHostile =
    "A\x1b]0;pwned\x07"
    "B\x1b[2J"
    "C\x9b"
    "31mD\xc2\x9b"
    "2J\xc0\x9b[5m\xe2\x80\xae"
    "E\x7f\rF\x08G\xed\xa0\x80H\xf4\x90\x80\x80I\xf5J\xe2\x82";

// Strict UTF-8 check of a byte string.
bool validUtf8(const std::string& s) {
    for (size_t i = 0; i < s.size();) {
        size_t before = i;
        std::uint32_t cp = nextCodePoint(s, i);
        if (cp == 0xFFFD && !(i - before == 3 && static_cast<unsigned char>(s[before]) == 0xEF)) return false;
    }
    return true;
}

// The output bytes with the library's own sequences (CSI [?]digits;... +
// one of m H h l) removed; `why` says what is wrong, empty when clean:
// no other ESC, no C0 (except '\n' when allowed), no DEL, no C1 (as
// UTF-8), no bidi overrides, valid UTF-8.
std::string dirt(const std::string& out, bool allowNewline) {
    std::string text;
    for (size_t i = 0; i < out.size();) {
        if (out[i] == '\x1b') {
            if (i + 1 >= out.size() || out[i + 1] != '[') return "ESC not followed by [ at " + std::to_string(i);
            size_t j = i + 2;
            if (j < out.size() && out[j] == '?') ++j;
            while (j < out.size() && ((out[j] >= '0' && out[j] <= '9') || out[j] == ';')) ++j;
            if (j >= out.size() || (out[j] != 'm' && out[j] != 'H' && out[j] != 'h' && out[j] != 'l'))
                return "unexpected escape sequence at " + std::to_string(i);
            i = j + 1;
            continue;
        }
        text.push_back(out[i]);
        ++i;
    }
    for (size_t i = 0; i < text.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(text[i]);
        if (c == '\n' && allowNewline) continue;
        if (c < 0x20 || c == 0x7F) return "control byte " + std::to_string(c);
    }
    if (!validUtf8(text)) return "invalid UTF-8";
    for (size_t i = 0; i < text.size();) {
        std::uint32_t cp = nextCodePoint(text, i);
        if (cp >= 0x80 && cp < 0xA0) return "C1 control";
        if ((cp >= 0x202A && cp <= 0x202E) || (cp >= 0x2066 && cp <= 0x2069)) return "bidi override";
    }
    return std::string();
}

// The full terminal update of an App (everything, not a diff).
std::string appBytes(App& app) {
    std::string out;
    app.invalidate();
    app.frame(out);
    return out;
}

// ------------------------------------------------------------------ text --

void testCodePoints() {
    check(safeCodePoint(0x1B) == ' ' && safeCodePoint(0) == ' ' && safeCodePoint(0x7F) == ' ' && safeCodePoint(0x9B) == ' ' &&
              safeCodePoint(0x85) == ' ' && safeCodePoint(0x2028) == ' ',
          "safeCodePoint: C0, DEL, C1, line separator -> space");
    check(safeCodePoint(0x202E) == 0xFFFD && safeCodePoint(0x2066) == 0xFFFD && safeCodePoint(0xD800) == 0xFFFD &&
              safeCodePoint(0x110000) == 0xFFFD,
          "safeCodePoint: bidi overrides, surrogates, > U+10FFFF -> U+FFFD");
    check(safeCodePoint('a') == 'a' && safeCodePoint(0xE9) == 0xE9 && safeCodePoint(0x2500) == 0x2500 && safeCodePoint(0x1F600) == 0x1F600 &&
              safeCodePoint(0x200F) == 0x200F,
          "safeCodePoint: printable text unchanged (RLM kept)");

    size_t i = 0;
    std::string s = "\xc0\x9b";
    check(nextCodePoint(s, i) == 0xFFFD && i == 1, "nextCodePoint: overlong ESC (C0 9B) -> U+FFFD, one byte");
    i = 0;
    s = "\xe0\x80\x9b";
    check(nextCodePoint(s, i) == 0xFFFD, "nextCodePoint: 3-byte overlong -> U+FFFD");
    i = 0;
    s = "\xed\xa0\x80";
    check(nextCodePoint(s, i) == 0xFFFD, "nextCodePoint: surrogate -> U+FFFD");
    i = 0;
    s = "\xf4\x90\x80\x80";
    check(nextCodePoint(s, i) == 0xFFFD, "nextCodePoint: above U+10FFFF -> U+FFFD");
    i = 0;
    s = "\xf5\x80\x80\x80";
    check(nextCodePoint(s, i) == 0xFFFD, "nextCodePoint: F5 lead byte -> U+FFFD");
    i = 0;
    s = "\xe2\x82";
    check(nextCodePoint(s, i) == 0xFFFD && i == 1, "nextCodePoint: cut sequence -> U+FFFD");
    i = 5;
    check(nextCodePoint(s, i) == 0xFFFD && i == 6, "nextCodePoint: past the end reads nothing");
    i = 0;
    s = "\xe2\x82\xac\xf0\x9f\x98\x80";
    check(nextCodePoint(s, i) == 0x20AC && nextCodePoint(s, i) == 0x1F600 && i == s.size(), "nextCodePoint: valid 3 and 4 byte forms");

    std::string out;
    appendUtf8(out, 0xD800);
    appendUtf8(out, 0x110000);
    check(out == "\xEF\xBF\xBD\xEF\xBF\xBD", "appendUtf8: surrogate / too large written as U+FFFD");

    const std::string clean = sanitize(kHostile);
    check(dirt(clean, false).empty() && clean.find("pwned") != std::string::npos, "sanitize: hostile text made inert, letters kept",
          dirt(clean, false));
    check(sanitize("a\nb") == "a\nb" && sanitize("a\nb", false) == "a b", "sanitize: newline kept or turned into a space");
}

void testCellsAndDisplay() {
    Surface s(60, 3, rgb(0, 0, 0));
    Painter p(s);
    p.text(0, 0, kHostile, rgb(255, 255, 255));
    bool cellsClean = true;
    for (int y = 0; y < s.height(); ++y)
        for (int x = 0; x < s.width(); ++x) cellsClean = cellsClean && isSafeCodePoint(s.at(x, y).ch);
    check(cellsClean, "Painter::text never stores a control character in a Cell");
    p.put(0, 1, 0x1B, rgb(255, 0, 0));
    p.put(1, 1, 0x9B, rgb(255, 0, 0), rgb(0, 0, 0));
    p.fill(rect(2, 1, 3, 1), rgb(0, 0, 0), 0x202E);
    check(s.at(0, 1).ch == ' ' && s.at(1, 1).ch == ' ' && s.at(2, 1).ch == 0xFFFD, "Painter::put / fill sanitise too");

    // Second line of defence: a Cell written directly.
    s.at(10, 2).ch = 0x1B;
    s.at(11, 2).ch = 0x9B;
    s.at(12, 2).ch = 0x202E;
    s.at(13, 2).ch = 0xD800;
    s.at(14, 2).ch = 0x7F;
    Display d;
    std::string out;
    d.render(s, out);
    check(dirt(out, false).empty(), "Display::render: no control bytes or foreign escapes", dirt(out, false));
    Display d256(gfx::ColorMode::Palette256);
    out.clear();
    d256.render(s, out);
    check(dirt(out, false).empty(), "Display::render (256 colours): clean", dirt(out, false));
    std::string lines = renderLines(s);
    check(dirt(lines, true).empty(), "renderLines with colours: clean", dirt(lines, true));
    lines = renderLines(s, gfx::ColorMode::TrueColor, false);
    check(dirt(lines, true).empty() && lines.find('\x1b') == std::string::npos, "renderLines without colours: no escape at all",
          dirt(lines, true));
    check(dirt(s.rowText(2), false).empty(), "Surface::rowText: clean");

    // Width-uncertain glyphs: the next cell is placed with an explicit move.
    Surface w(6, 1, rgb(0, 0, 0));
    Painter pw(w);
    pw.text(0, 0, "\xe4\xb8\xad" "ab", rgb(255, 255, 255));  // a CJK (wide) character
    Display dw;
    out.clear();
    dw.render(w, out);
    check(out.find("\xe4\xb8\xad\x1b[1;2H") != std::string::npos, "Display: explicit cursor move after a wide / combining glyph");
}

void testWidgetsShowNoControls() {
    App app;
    Label label(kHostile);
    StatusBar status;
    status.addLeft(kHostile);
    status.addRight(kHostile);
    TextView log("log");
    log.setMarkup(false);
    log.append(kHostile + "\n" + kHostile);
    TextView rich("rich");
    rich.append("[b]" + kHostile + "[/b]");
    RichLabel rl("[bad]" + kHostile);
    Table table;
    table.addColumn(kHostile, 20);
    table.rows.push_back(std::vector<std::string>(1, kHostile));
    ListBox list;
    list.setItems(std::vector<std::string>(2, kHostile));
    TreeView tree;
    tree.root.add(kHostile).add(kHostile);
    tree.root.expandAll();
    KeyValue kv;
    kv.add(kHostile, kHostile);
    Tabs tabs;
    tabs.tabs.push_back(kHostile);
    Button button(kHostile);
    TextInput input;
    input.setText(kHostile);
    label.bounds = rect(0, 0, 70, 1);
    status.bounds = rect(0, 1, 70, 1);
    log.bounds = rect(0, 2, 70, 4);
    rich.bounds = rect(0, 6, 70, 3);
    rl.bounds = rect(0, 9, 70, 1);
    table.bounds = rect(0, 10, 70, 4);
    list.bounds = rect(0, 14, 70, 2);
    tree.bounds = rect(0, 16, 70, 2);
    kv.bounds = rect(0, 18, 70, 2);
    tabs.bounds = rect(0, 20, 70, 1);
    button.bounds = rect(0, 21, 70, 1);
    input.bounds = rect(0, 22, 70, 1);
    Widget* all[] = {&label, &status, &log, &rich, &rl, &table, &list, &tree, &kv, &tabs, &button, &input};
    for (size_t i = 0; i < sizeof(all) / sizeof(all[0]); ++i) app.add(*all[i]);
    TestScreen screen(app, 80, 30);
    app.notify(kHostile);  // toast (no StatusBar showing it? it does: both paths below)
    std::string out = appBytes(app);
    check(dirt(out, false).empty(), "every widget: hostile text reaches the terminal inert", dirt(out, false));
    check(screen.contains("pwned"), "the hostile text is still visible as text");

    status.showNotices = false;  // the toast path
    out = appBytes(app);
    check(dirt(out, false).empty(), "toast: clean", dirt(out, false));

    Menu menu;
    menu.title = kHostile;
    menu.addItem(kHostile, kHostile);
    menu.place(2, 2, app.screen());
    app.openPopup(menu);
    out = appBytes(app);
    check(dirt(out, false).empty(), "menu: clean", dirt(out, false));
    app.closePopup(menu);

    app.message(kHostile, kHostile);
    out = appBytes(app);
    check(dirt(out, false).empty(), "message dialog: clean", dirt(out, false));
    screen.key(gfx::terminal::KeyEnter);
    app.ask(kHostile, kHostile, kHostile, [](const std::string&) {}, kHostile);
    out = appBytes(app);
    check(dirt(out, false).empty(), "input dialog: clean", dirt(out, false));
    screen.key(gfx::terminal::KeyEscape);
}

void testTextInputFiltersKeys() {
    App app;
    TextInput in;
    in.bounds = rect(0, 0, 30, 1);
    app.add(in);
    TestScreen screen(app, 40, 3);
    screen.key(0x9B);    // C1 CSI
    screen.key(0x85);    // NEL
    screen.key(0x202E);  // RLO
    screen.key(0x7F + 0);  // DEL arrives as Backspace normally; as a code point it is not text
    screen.type("ok");
    check(in.text == "ok", "TextInput: C1, bidi override and DEL code points are not inserted", in.text);
}

// ---------------------------------------------------------------- input --

void testParseEvent() {
    using namespace gfx::terminal;
    Event e;
    std::string in = "\x1b[<0;99999999999999999999;5M";
    check(parseEvent(in, e) && e.type == EventType::Mouse && e.x == 32767 && e.y == 4, "mouse: huge coordinates saturate (no overflow)");
    in = "\x1b[<0;0;0M";
    check(parseEvent(in, e) && e.x == 0 && e.y == 0, "mouse: 0 coordinates give 0, not -1");
    in = "\xc0\x9b";
    check(parseEvent(in, e) && e.key == 0xFFFD && !e.isKey(KeyEscape), "overlong UTF-8 Esc is U+FFFD, not the Esc key");
    in = "\xed\xa0\x80";
    check(parseEvent(in, e) && e.key == 0xFFFD, "surrogate in input is U+FFFD");
    in = "\xe2\x82";
    check(!parseEvent(in, e) && in.size() == 2, "incomplete UTF-8 waits for the rest");
    in = "\xe2" "a";
    check(parseEvent(in, e) && e.key == 0xFFFD && parseEvent(in, e) && e.key == 'a', "broken UTF-8: U+FFFD, then the next key");
    in = "\x1b[155u";
    check(!parseEvent(in, e) && in.empty(), "kitty code of a C1 control is ignored");

    // Thousands of unknown sequences and Esc prefixes: no recursion.
    std::string many;
    for (int i = 0; i < 200000; ++i) many += "\x1b[?1;2c";
    many += "x";
    double t0 = seconds();
    bool got = parseEvent(many, e);
    check(got && e.key == 'x', "200000 unknown sequences skipped iteratively", std::to_string(seconds() - t0) + " s");
    std::string escs(200000, '\x1b');
    escs += "y";
    check(parseEvent(escs, e) && e.key == 'y' && e.alt, "200000 Esc prefixes: Alt+y, no recursion");
    std::string longCsi = "\x1b[" + std::string(5000, '1') + "A" + "z";
    check(parseEvent(longCsi, e) && e.isKey(KeyUp) && parseEvent(longCsi, e) && e.key == 'z',
          "a CSI with a 5000-digit parameter: saturated, parsed, the key after it survives");
    std::string endless = "\x1b[" + std::string(10000, '1');
    check(!parseEvent(endless, e) && endless.empty(), "an unterminated 10 KB CSI is dropped, not waited for");
    std::string cut = "\x1b[12\x1b[A";
    check(parseEvent(cut, e) && e.isKey(KeyUp), "a control byte cuts a sequence; the next one parses");
    std::string params = "\x1b[1;" + std::string(100, ';') + "5A";
    check(parseEvent(params, e) && e.isKey(KeyUp), "many parameters are bounded");

    e = Event();
    e.type = EventType::Key;
    e.key = 7;
    check(keyName(e) == "?", "keyName never returns a control character", keyName(e));

    termios t = termios();
    t.c_iflag = IXON | IXOFF | ICRNL | INLCR | IGNCR | ISTRIP | BRKINT;
    t.c_lflag = ICANON | ECHO | IEXTEN | ISIG;
    makeRaw(t);
    check(!(t.c_iflag & (IXON | IXOFF | ICRNL | INLCR | IGNCR | ISTRIP)) && !(t.c_lflag & (ICANON | ECHO | IEXTEN)),
          "makeRaw: flow control (Ctrl+S / Ctrl+Q), CR/NL translation, canonical, echo, IEXTEN off");
    check((t.c_lflag & ISIG) && t.c_cc[VMIN] == 0 && t.c_cc[VTIME] == 0, "makeRaw: ISIG kept (Ctrl+C -> interrupted()), VMIN = VTIME = 0");
}

// ------------------------------------------------------ text processing --

void testLinearText() {
    const std::string word(2000000, 'w');
    double t0 = seconds();
    std::vector<std::string> lines = wrap(word, 10);
    check(lines.size() == 200000 && lines.back() == "wwwwwwwwww", "wrap: a 2 MB word splits in linear time",
          std::to_string(seconds() - t0) + " s");
    check(seconds() - t0 < 5, "wrap: fast");
    t0 = seconds();
    std::vector<RichLine> rl = wrapRich(word, 10);
    check(rl.size() == 200000 && seconds() - t0 < 5, "wrapRich: a 2 MB word in linear time", std::to_string(seconds() - t0) + " s");
    std::string tags;
    for (int i = 0; i < 300000; ++i) tags += "[b]";
    tags += "x";
    t0 = seconds();
    std::vector<RichSpan> spans = parseRich(tags);
    check(spans.size() == 1 && spans[0].text == "x" && seconds() - t0 < 5, "parseRich: 300000 open tags bounded",
          std::to_string(seconds() - t0) + " s");
    std::vector<std::string> small = wrap("aaaa bb cccccccccc d", 4);
    check(small.size() == 5 && small[0] == "aaaa" && small[1] == "bb" && small[2] == "cccc" && small[4] == "cc d",
          "wrap: same lines as before for normal text");
}

// --------------------------------------------------------- sizes, NaN --

void testSizes() {
    Rect huge = rect(2000000000, 2000000000, 2000000000, 2000000000);
    check(huge.right() == INT_MAX && huge.bottom() == INT_MAX, "Rect::right / bottom saturate");
    Rect i = intersect(rect(INT_MIN, INT_MIN, INT_MAX, INT_MAX), rect(-10, -10, INT_MAX, INT_MAX));
    check(i.width >= 0 && i.height >= 0, "intersect of extreme rectangles: no overflow");
    Rect in = inset(rect(0, 0, 10, 10), INT_MIN / 2);
    check(in.width >= 0, "inset with a huge negative amount: no overflow");

    std::vector<Size> sizes;
    sizes.push_back(fixed(INT_MAX));
    sizes.push_back(fixed(INT_MAX));
    sizes.push_back(percent(std::numeric_limits<double>::quiet_NaN()));
    sizes.push_back(percent(1e300));
    sizes.push_back(flex(std::numeric_limits<double>::infinity()));
    sizes.push_back(flex(std::numeric_limits<double>::quiet_NaN()));
    std::vector<Rect> rows = splitRows(rect(0, 0, 80, 24), sizes, INT_MAX);
    bool sane = rows.size() == sizes.size();
    for (size_t k = 0; k < rows.size(); ++k) sane = sane && rows[k].height >= 0 && rows[k].height <= 24;
    check(sane, "splitRows: INT_MAX / NaN / inf / huge gap sizes stay within the space");
    rows = splitColumns(rect(0, 0, 80, 24), sizes, 1);
    int total = 0;
    for (size_t k = 0; k < rows.size(); ++k) total += rows[k].width;
    check(total <= 80, "splitColumns: never more than the space");

    App app;
    Label a("a"), b("b");
    Layout l = column();
    l.add(Layout(a), fixed(INT_MAX)).add(Layout(b), percent(1e300)).gap(INT_MAX).padding(INT_MAX);
    Layout g = grid(1000000000);
    g.add(l);
    app.setLayout(g);
    TestScreen screen(app, 40, 10);
    check(a.bounds.width >= 0 && a.bounds.height <= 10 && b.bounds.height >= 0, "layout: huge sizes / gaps / padding / grid columns are safe");
    Extent e = g.preferredSize(INT_MAX, INT_MAX);
    check(e.width >= 0 && e.height >= 0, "layout preferredSize: no overflow");

    int cols = 0, rws = 0;
    Options o;
    o.columns = INT_MAX;
    gridSize(1, 16384, o, cols, rws);
    check(cols <= 65536 && rws <= 65536 && rws > 0, "gridSize: extreme aspect ratios are capped");

    check(hsv(std::numeric_limits<double>::quiet_NaN(), 1, 1).r == hsv(std::numeric_limits<double>::quiet_NaN(), 1, 1).r,
          "hsv(NaN): defined result");
    Rgb c = gfx::scale(rgb(10, 10, 10), std::numeric_limits<double>::quiet_NaN());
    check(c.r == 0, "scale(color, NaN): 0, no undefined conversion");
    check(adjustContrast(rgb(10, 10, 10), std::numeric_limits<double>::quiet_NaN()).r <= 255 &&
              adjustBrightness(rgb(10, 10, 10), std::numeric_limits<double>::quiet_NaN()).r == 0,
          "adjustContrast / adjustBrightness(NaN): defined");
}

void testCanvas() {
    Image img(64, 48, rgb(0, 0, 0));
    Canvas c(img);
    const double nan = std::numeric_limits<double>::quiet_NaN(), inf = std::numeric_limits<double>::infinity();
    double t0 = seconds();
    c.line(INT_MIN, INT_MIN, INT_MAX, INT_MAX, rgb(255, 0, 0));
    c.line(-2000000000, 10, 2000000000, 10, rgb(255, 0, 0));
    c.dashedLine(INT_MIN, 0, INT_MAX, 0, rgb(255, 0, 0), INT_MIN, INT_MAX);
    c.lineAA(nan, 0, 10, 10, rgb(255, 0, 0));
    c.lineAA(-1e300, 5, 1e300, 5, rgb(255, 0, 0));
    c.thickLine(0, 0, inf, 1e300, 1e300, rgb(255, 0, 0));
    c.thickLine(0, 0, 10, 10, nan, rgb(255, 0, 0));
    c.circle(10, 10, INT_MAX, rgb(255, 0, 0));
    c.circle(0, 0, 100000, rgb(255, 0, 0));
    c.fillCircle(10, 10, INT_MAX, rgb(255, 0, 0));
    c.circleAA(nan, 0, 5, rgb(255, 0, 0));
    c.circleAA(0, 0, 1e300, rgb(255, 0, 0));
    c.arc(0, 0, 1e300, 0, 90, rgb(255, 0, 0));
    c.pie(nan, nan, nan, 0, 90, rgb(255, 0, 0));
    c.ellipse(0, 0, INT_MAX, INT_MAX, rgb(255, 0, 0));
    c.ellipse(0, 0, INT_MIN, INT_MIN, rgb(255, 0, 0));
    c.fillEllipse(0, 0, INT_MAX, INT_MAX, rgb(255, 0, 0));
    c.fillRect(rect(INT_MIN, INT_MIN, INT_MAX, INT_MAX), rgb(1, 2, 3));
    c.fillRoundRect(rect(-1000000000, -1000000000, 2000000000, 2000000000), INT_MAX, rgb(1, 2, 3));
    c.roundRect(rect(-1000000000, -1000000000, 2000000000, 2000000000), INT_MAX, rgb(1, 2, 3));
    c.gradient(rect(INT_MIN, 0, INT_MAX, 10), rgb(0, 0, 0), rgb(255, 255, 255));
    c.scroll(rect(0, 0, 64, 48), INT_MIN, INT_MIN, rgb(0, 0, 0));
    std::vector<Point> poly;
    poly.push_back(point(INT_MIN, INT_MIN));
    poly.push_back(point(INT_MAX, 0));
    poly.push_back(point(0, INT_MAX));
    c.fillPolygon(poly, rgb(9, 9, 9));
    int end = c.text(0, 0, std::string(1000000, 'A'), rgb(255, 255, 255), Font::Font5x7, INT_MAX);
    check(end > 0, "Canvas::text: a long text at a huge scale stops at the edge");
    check(seconds() - t0 < 10, "Canvas: extreme coordinates, NaN and huge radii are bounded and safe",
          std::to_string(seconds() - t0) + " s");
    check(textWidth(std::string(100, 'x'), Font::Font5x7, INT_MAX) > 0, "textWidth: no overflow at a huge scale");

    // The Image shrinks after the Canvas set its clip: no write outside.
    Image small(100, 100);
    Canvas stale(small);
    small.resize(4, 4);
    stale.drawImage(Image(50, 50), 0, 0);
    stale.fillRect(rect(0, 0, 100, 100), rgb(1, 1, 1));
    stale.line(0, 0, 99, 99, rgb(1, 1, 1));
    stale.pixel(50, 50, rgb(1, 1, 1));
    check(small.get(3, 3).r == 1, "Canvas: a resized Image is never written outside its pixels");
}

void testPictures() {
    // Painter::image: a huge picture in few cells, and a huge target rect.
    Image big(4096, 4096, rgb(200, 100, 50));
    Surface s(80, 24);
    Painter p(s);
    double t0 = seconds();
    for (int k = 0; k < 5; ++k) p.image(p.bounds(), big, PixelMode::Braille, Filter::Box);
    for (int k = 0; k < 5; ++k) p.image(p.bounds(), big, PixelMode::Dots, Filter::Box);
    check(seconds() - t0 < 5, "Painter::image: cost bounded by the cells, not the picture size", std::to_string(seconds() - t0) + " s");
    t0 = seconds();
    p.image(rect(-1000000000, -1000000000, 2000000000, 2000000000), big, PixelMode::Quadrants, Filter::Box);
    check(seconds() - t0 < 5, "Painter::image: a huge target rectangle only computes the visible cells");

    // RasterView: hostile header sizes and endless streams.
    RasterView rv;
    rv.maxPixels = 10000;
    rv.beginPicture(100, INT_MAX);
    check(rv.expectedHeight() <= 100, "RasterView: an absurd announced height is limited by maxPixels");
    rv.setRow(INT_MAX - 1, std::vector<Rgb>(100));
    check(rv.rowCount() == 0, "RasterView: setRow past the limit is ignored");
    rv.beginPicture(100);
    for (int k = 0; k < 1000; ++k) rv.addRow(std::vector<Rgb>(100, rgb(static_cast<std::uint8_t>(k), 0, 0)));
    check(static_cast<size_t>(rv.rowCount()) * 100 <= rv.maxPixels && rv.rowCount() > 0, "RasterView: endless addRow keeps memory bounded",
          std::to_string(rv.rowCount()) + " rows");
    rv.clear();
    rv.addRow(std::vector<std::uint8_t>(3000000, 7));
    check(rv.pictureWidth() <= 10000, "RasterView: a giant first row is cut to the limit");

    // StripView: a column with millions of values.
    App app;
    StripView strip;
    strip.pushColumn(std::vector<float>(4000000, 0.5f));
    strip.bounds = rect(0, 0, 40, 6);
    app.add(strip);
    t0 = seconds();
    TestScreen screen(app, 40, 6);
    check(seconds() - t0 < 5, "StripView: a 4 M value column draws within bounds", std::to_string(seconds() - t0) + " s");

    LevelMeter lm;
    t0 = seconds();
    lm.setScaleEvery(1e-300);
    check(lm.scale.size() <= 1001 && seconds() - t0 < 1, "LevelMeter::setScaleEvery: a tiny step cannot loop forever");

    BigText bt(std::string(2000000, 'W'));
    bt.bounds = rect(0, 0, 40, 3);
    bt.align = Align::Right;
    App app2;
    app2.add(bt);
    t0 = seconds();
    TestScreen screen2(app2, 40, 3);
    check(seconds() - t0 < 5, "BigText: a 2 MB text renders only what shows", std::to_string(seconds() - t0) + " s");

    // Plot / Waterfall markers at NaN or huge x; export of the same.
    Plot plot;
    Plot::Marker m = {std::numeric_limits<double>::quiet_NaN(), rgb(255, 0, 0), "nan"};
    plot.markers.push_back(m);
    m.x = 1e300;
    plot.markers.push_back(m);
    Plot::BandArea band = {-1e300, 1e300, rgb(0, 0, 255)};
    plot.bands.push_back(band);
    Plot::Series se;
    se.y.push_back(1);
    se.y.push_back(std::numeric_limits<double>::infinity());
    se.y.push_back(std::numeric_limits<double>::quiet_NaN());
    se.useColor = false;
    se.fill = true;
    se.color = rgb(0, 0, 0);
    plot.series.push_back(se);
    plot.bounds = rect(0, 0, 40, 10);
    Waterfall wf;
    wf.markers.push_back(m);
    m.x = std::numeric_limits<double>::quiet_NaN();
    wf.markers.push_back(m);
    wf.bounds = rect(0, 10, 40, 6);
    wf.addRow(std::vector<float>(10, std::numeric_limits<float>::quiet_NaN()));
    App app3;
    app3.add(plot);
    app3.add(wf);
    TestScreen screen3(app3, 40, 16);
    Image out(320, 200);
    renderImage(plot, out, rect(0, 0, 320, 200), app3.theme());
    renderImage(wf, out, rect(0, 0, 320, 100), app3.theme());
    check(true, "Plot / Waterfall / renderImage: NaN and huge marker and band positions are safe");

    ScreenshotOptions so;
    so.cellWidth = INT_MAX;
    so.cellHeight = INT_MAX;
    Image shot = screenshot(app3, so);
    check(shot.width() <= 40 * 256 && shot.height() <= 16 * 256, "screenshot: cell sizes are clamped (no overflow)");
    ImageComposer composer(400);
    composer.image(Image(1, 16384), 0);
    check(composer.height() <= 4 * 400, "ImageComposer::image: a needle-shaped picture can't ask for millions of rows");

    // gfx::render with a ramp holding control bytes.
    Options ro;
    ro.style = Style::Ascii;
    ro.ramp = "\x1b\x07\x9b@";
    std::string text = render(Image(8, 8, rgb(128, 128, 128)), ro);
    check(text.find('\x1b') == std::string::npos && text.find('\x07') == std::string::npos && text.find('\x9b') == std::string::npos,
          "render: a ramp with control bytes never writes them");
}

// --------------------------------------------------------------- images --

// A PNG signature + IHDR that claims width x height (valid CRC), no data.
std::string pngHeader(unsigned width, unsigned height) {
    // Take a real 1x1 PNG and patch its IHDR, then fix the CRC by encoding
    // our own chunk.
    std::string ihdr;
    const unsigned v[2] = {width, height};
    for (int k = 0; k < 2; ++k)
        for (int b = 3; b >= 0; --b) ihdr.push_back(static_cast<char>((v[k] >> (8 * b)) & 0xFF));
    ihdr += std::string("\x08\x02\x00\x00\x00", 5);
    std::string body = "IHDR" + ihdr;
    unsigned crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < body.size(); ++i) {
        crc ^= static_cast<unsigned char>(body[i]);
        for (int k = 0; k < 8; ++k) crc = (crc & 1) ? 0xEDB88320u ^ (crc >> 1) : crc >> 1;
    }
    crc = ~crc;
    std::string png("\x89PNG\r\n\x1a\n", 8);
    png += std::string("\x00\x00\x00\x0d", 4) + body;
    for (int b = 3; b >= 0; --b) png.push_back(static_cast<char>((crc >> (8 * b)) & 0xFF));
    png += std::string("\x00\x00\x00\x00IDAT\x35\xaf\x06\x1e", 12);  // an empty IDAT: the header scan stops there
    png += std::string(64, '\0');
    return png;
}

bool throwsImageError(const std::string& bytes, const ImageLimits& limits, std::string& message) {
    try {
        loadImageFromMemory(bytes.data(), bytes.size(), rgb(0, 0, 0), limits);
    } catch (const ImageError& e) {
        message = e.what();
        return true;
    }
    return false;
}

void testImages() {
    std::string msg;
    check(throwsImageError(std::string(1000, '\x42'), untrustedImageLimits(), msg), "garbage bytes: ImageError", msg);
    check(throwsImageError(std::string(), ImageLimits(), msg), "no bytes: ImageError", msg);
    try {
        loadImageFromMemory(0, 100);
        check(false, "null data: ImageError");
    } catch (const ImageError& e) {
        check(true, "null data: ImageError", e.what());
    }
    check(throwsImageError(pngHeader(100000, 100000), ImageLimits(), msg), "PNG claiming 100000 x 100000: refused", msg);
    check(throwsImageError(pngHeader(16384, 16384), ImageLimits(), msg) && msg.find("too large") != std::string::npos,
          "PNG claiming 16384 x 16384 (268 M pixels): refused by the pixel limit before decoding", msg);
    check(throwsImageError(pngHeader(4097, 10), untrustedImageLimits(), msg), "untrusted limits: 4097 wide refused", msg);
    check(throwsImageError(pngHeader(4000, 4000), untrustedImageLimits(), msg), "untrusted limits: 16 M pixels refused", msg);

    Image pic(32, 16, rgb(10, 200, 30));
    const std::string png = encodePng(pic);
    Image back;
    try {
        back = loadImageFromMemory(png.data(), png.size(), rgb(0, 0, 0), untrustedImageLimits());
    } catch (const ImageError&) {
    }
    check(back.width() == 32 && back.height() == 16 && back.get(5, 5).g == 200, "untrusted limits: a normal PNG loads");
    std::string bmp = "BM" + std::string(100, '\0');
    check(throwsImageError(bmp, untrustedImageLimits(), msg) && msg.find("not allowed") != std::string::npos,
          "untrusted limits: BMP (and every format but JPEG / PNG) refused", msg);
    check(detectImageFormat(png.data(), png.size()) == FormatPng && detectImageFormat("\xff\xd8\xff", 3) == FormatJpeg &&
              detectImageFormat("GIF89a", 6) == FormatGif && detectImageFormat("xyz", 3) == 0,
          "detectImageFormat: signatures");
    check(encodePng(Image()).empty(), "encodePng: empty picture gives no bytes");
}

// ---------------------------------------------------------- lifetimes --

class Counter : public Widget {
public:
    Counter() : draws(0) {}
    int draws;
    bool focusable() const { return true; }
    void draw(Painter& p, const Theme& t, bool) {
        ++draws;
        p.fill(t.panel);
    }
};

void testLifetimes() {
    // Widgets that outlive their App (added, adopted, popup, closed popup).
    {
        Counter added, adopted;
        Menu popup, closed;
        {
            App app;
            app.add(added);
            app.adopt(adopted);
            app.openPopup(closed);
            app.closePopup(closed);
            app.openPopup(popup, true);
            app.message("t", "m");
        }
        check(added.app() == 0 && adopted.app() == 0 && popup.app() == 0 && closed.app() == 0,
              "App destroyed first: every widget it knew is detached");
    }  // the widgets' destructors must not touch the dead App
    check(true, "widgets destroyed after their App: no use of the App");

    // remove() of an open popup keeps the focus bookkeeping aligned.
    {
        App app;
        Counter main;
        main.bounds = rect(0, 0, 5, 1);
        app.add(main);
        Menu m1, m2;
        m1.addItem("one");
        m2.addItem("two");
        app.openPopup(m1);
        app.openPopup(m2);
        app.remove(m1);
        app.closePopup(m2);
        check(app.focused() == &main, "remove() of a popup below another: focus comes back to the right widget");
    }

    // Timers: a due timer cancelled by an earlier one never runs; timers
    // added or cancelled from actions are safe.
    {
        App app;
        TestScreen screen(app, 20, 5);
        int ran2 = 0, ran3 = 0;
        int id2 = 0;
        app.after(0, [&]() {
            app.cancelTimer(id2);
            for (int k = 0; k < 100; ++k) app.after(1, [&]() { ++ran3; });
        });
        id2 = app.after(0, [&]() { ++ran2; });
        int self = 0;
        self = app.every(0.5, [&]() { app.cancelTimer(self); });
        screen.advance(0.6);
        screen.advance(2);
        check(ran2 == 0 && ran3 == 100, "timers: a timer cancelled by an earlier due action does not run; new ones run later",
              std::to_string(ran2) + " / " + std::to_string(ran3));
    }

    // Key bindings that add bindings while running (the list reallocates).
    {
        App app;
        TestScreen screen(app, 20, 5);
        std::string data = "captured text that must survive";
        std::string seen;
        app.bindKey('k', [&app, &seen, data]() {
            for (int k = 0; k < 1000; ++k) app.bindKey(10000 + k, []() {});
            seen = data;  // uses the closure after the list moved
        });
        screen.key('k');
        check(seen == data, "bindKey from a binding: the running action stays valid");
    }

    // An action that replaces itself while it runs.
    {
        App app;
        TestScreen screen(app, 20, 5);
        std::string data = "action closure data";
        std::string seen;
        app.actions().add("a", "A", [&app, &seen, data]() {
            app.actions().add("a", "A2", []() {});
            seen = data;
        });
        app.trigger("a");
        check(seen == data, "an action replacing itself while running: no use of the old closure after free");
    }

    // A message whose onClose opens another message (same dialog object).
    {
        App app;
        TestScreen screen(app, 60, 20);
        std::string data = "first dialog's closure";
        std::string seen;
        app.message("one", "first", [&app, &seen, data]() {
            app.message("two", "second", []() {});
            seen = data;
        });
        screen.key(gfx::terminal::KeyEnter);
        check(seen == data && screen.contains("second"), "message onClose opening another message: safe");
        screen.key(gfx::terminal::KeyEnter);
    }

    // A menu whose onPick replaces onPick.
    {
        App app;
        TestScreen screen(app, 40, 10);
        Menu m;
        m.addItem("pick");
        std::string data = "menu closure";
        std::string seen;
        m.onPick = [&m, &seen, data](int) {
            m.onPick = [](int) {};
            seen = data;
        };
        m.place(0, 0, app.screen());
        app.openPopup(m);
        screen.key(gfx::terminal::KeyEnter);
        check(seen == data, "Menu onPick replacing itself: safe");
    }

    // A Form rebuilt from one of its own buttons.
    {
        App app;
        Form form;
        std::string name = "x";
        int rebuilt = 0;
        std::function<void()> build;
        build = [&]() {
            form.clear();
            form.text("Name", &name);
            form.button("Reset", [&]() {
                ++rebuilt;
                build();  // clears the form, deleting this very button
            });
        };
        build();
        form.bounds = rect(0, 0, 40, 5);
        app.add(form);
        TestScreen screen(app, 40, 5);
        bool clicked = screen.clickText("Reset");
        clicked = clicked && screen.clickText("Reset");
        check(clicked && rebuilt == 2 && screen.contains("Name"), "Form::clear() from its own button: deferred, no use after free");
    }

    // A Toolbar cleared by its own button.
    {
        App app;
        Toolbar bar;
        int presses = 0;
        bar.button("Go", [&]() {
            ++presses;
            bar.clear();
            bar.button("Again", []() {});
        });
        bar.bounds = rect(0, 0, 30, 1);
        app.add(bar);
        TestScreen screen(app, 30, 3);
        screen.clickText("Go");
        check(presses == 1 && screen.contains("Again"), "Toolbar cleared from its own button: safe");
    }

    // A Dropdown whose focus target is destroyed while its list is open.
    {
        App app;
        Dropdown dd("Mode", std::vector<std::string>(3, "opt"));
        dd.bounds = rect(0, 0, 30, 1);
        app.add(dd);
        TestScreen screen(app, 40, 10);
        std::unique_ptr<Counter> other(new Counter());
        other->bounds = rect(0, 5, 10, 1);
        app.add(*other);
        app.focus(*other);
        dd.open();
        other.reset();
        screen.key(gfx::terminal::KeyDown);
        screen.key(gfx::terminal::KeyEnter);
        check(true, "Dropdown: the widget to refocus was destroyed meanwhile: not touched");
    }

    // Very deep trees: no recursion anywhere.
    {
        std::unique_ptr<TreeView> tv(new TreeView());
        TreeNode* n = &tv->root;
        for (int k = 0; k < 200000; ++k) n = &n->add("n", k, k == 199999 ? "deep" : "");
        tv->root.expandAll(true);
        check(tv->root.find("deep") == n && tv->root.findId(199999) == n, "TreeNode find / findId on a 200000-deep tree");
        check(n->path().size() == 200000 * 2 - 1, "TreeNode::path on a 200000-deep tree");
        tv->root.expandAll(false);
        tv.reset();  // destructor: iterative
        check(true, "TreeNode: destroying a 200000-deep tree does not overflow the stack");
    }
}

}  // namespace

// ---- the final independent review's findings (2026-11-29)

unsigned crc32(const std::string& bytes) {
    unsigned c = 0xFFFFFFFFu;
    for (size_t i = 0; i < bytes.size(); ++i) {
        c ^= static_cast<unsigned char>(bytes[i]);
        for (int k = 0; k < 8; ++k) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
    }
    return c ^ 0xFFFFFFFFu;
}

std::string be32(unsigned v) {
    std::string s(4, '\0');
    for (int i = 0; i < 4; ++i) s[static_cast<size_t>(i)] = static_cast<char>((v >> (24 - 8 * i)) & 0xFF);
    return s;
}

std::string pngChunk(const std::string& type, const std::string& data) {
    return be32(static_cast<unsigned>(data.size())) + type + data + be32(crc32(type + data));
}

void testFinalReview() {
    // 1. TextInput: the program empties `text` in onSubmit, the next key
    //    arrives with no frame between (a paste): no write past the text.
    {
        App app;
        TextInput in;
        in.onSubmit = [&in](const std::string&) { in.text.clear(); };
        app.setLayout(column().add(in, fixed(1)));
        TestScreen screen(app, 30, 3);
        app.focus(in);
        screen.type("hello");
        Event enter;
        enter.type = EventType::Key;
        enter.key = gfx::terminal::KeyEnter;
        app.dispatch(enter);  // no frame: the cursor still says 5
        Event x;
        x.type = EventType::Key;
        x.key = 'X';
        app.dispatch(x);
        Event bs;
        bs.type = EventType::Key;
        bs.key = gfx::terminal::KeyBackspace;
        app.dispatch(bs);
        app.dispatch(x);
        check(in.text == "X", "TextInput: text changed by a callback between keys keeps the cursor inside it", in.text);
    }
    // 2. TreeView: onToggle rebuilds the tree; the clicked node is gone.
    {
        App app;
        TreeView tree;
        tree.root.add("folder").add("file");
        int selects = 0;
        tree.onToggle = [&tree](TreeNode&) {
            tree.root.clear();
            tree.root.add("rebuilt");
        };
        tree.onSelect = [&selects](TreeNode&) { ++selects; };
        app.setLayout(column().add(tree, fixed(5)));
        TestScreen screen(app, 30, 5);
        int x, y;
        const bool shown = screen.find("folder", x, y);
        if (shown) screen.click(std::max(0, x - 2), y);  // the expander
        screen.frame();
        check(shown && screen.contains("rebuilt"), "TreeView: onToggle may rebuild the tree (no use after free)", screen.text());
    }
    // 3. A PNG that claims 1 x 1 pixels but inflates to 32 MB: refused
    //    under the untrusted limits (memory budget), not decoded.
    {
        std::string ihdr = be32(1) + be32(1) + std::string("\x08\x06\x00\x00\x00", 5);
        std::vector<unsigned char> zeros(32u << 20, 0);
        std::string idat = zlibCompress(&zeros[0], zeros.size());
        std::vector<unsigned char>().swap(zeros);
        std::string png = std::string("\x89PNG\r\n\x1a\n", 8) + pngChunk("IHDR", ihdr) + pngChunk("IDAT", idat) + pngChunk("IEND", "");
        bool refused = false;
        try {
            loadImageFromMemory(png.data(), png.size(), rgb(0, 0, 0), untrustedImageLimits());
        } catch (const ImageError&) {
            refused = true;
        }
        check(refused, "a zlib bomb inside a 1 x 1 PNG is refused (decode memory budget)", std::to_string(png.size()) + " bytes");
        // A normal picture still loads under the same limits.
        Image ok(64, 48, rgb(10, 200, 30));
        std::string good = encodePng(ok);
        Image back = loadImageFromMemory(good.data(), good.size(), rgb(0, 0, 0), untrustedImageLimits());
        check(back.width() == 64 && back.height() == 48 && back.get(5, 5) == rgb(10, 200, 30), "a normal PNG still loads under the budget");
    }
    // 4. Rich text: '[' repeated is linear, not quadratic.
    {
        std::string m;
        for (int i = 0; i < 200000; ++i) m += "[x";
        std::chrono::steady_clock::time_point t0 = std::chrono::steady_clock::now();
        RichLine all = parseRich(m);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        check(ms < 400 && !all.empty(), "parseRich of 400 KB of \"[x\" is linear", std::to_string(ms) + " ms");
    }
    // 5. Wide geometric shapes are followed by a cursor move.
    {
        Surface s(12, 1);
        Painter p(s);
        p.text(0, 0, "\xE2\x97\xBE\xE2\x97\xBE" "ABC", rgb(255, 255, 255));  // ◾◾ABC
        Display d;
        std::string out;
        d.render(s, out);
        const size_t a = out.find("A");
        const size_t lastShape = out.rfind("\xE2\x97\xBE", a);
        check(a != std::string::npos && lastShape != std::string::npos &&
                  out.substr(lastShape, a - lastShape).find('H') != std::string::npos,
              "U+25FE (wide) is followed by an explicit cursor move");
    }
    // 6. Trimming a TextView never splits an escaped "[[".
    {
        TextView log;
        log.maxBytes = 13;
        log.append(escapeRich("0123456789[good]FAKE OK"));
        const std::string kept = log.text();
        bool live = false;
        RichLine spans = parseRich(kept);
        for (size_t i = 0; i < spans.size(); ++i) live = live || spans[i].style.color == RichColor::Good;
        check(!live, "a trimmed TextView does not turn an escaped [[ into a live tag", kept);
    }
}

int main() {
    testFinalReview();
    testCodePoints();
    testCellsAndDisplay();
    testWidgetsShowNoControls();
    testTextInputFiltersKeys();
    testParseEvent();
    testLinearText();
    testSizes();
    testCanvas();
    testPictures();
    testImages();
    testLifetimes();
    std::printf("\n%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
