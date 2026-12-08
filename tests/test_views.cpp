// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   tests/test_views.cpp
//
//  What this file does
//  -------------------
//  Self-test of the views (views.h: TextView, StripView, RasterView,
//  ScrollView, LevelMeter) and of RichText (richtext.h: parsing, wrapping,
//  drawing, RichLabel).  Everything runs offscreen through TestScreen
//  (testing.h): widgets are drawn, scrolled with the wheel and keys, and
//  the screen is read back as characters and colours.  Prints PASS/FAIL
//  per check, "N checks, M failures" last, and returns nonzero on failure.
//
//  How it fits in
//  --------------
//  `make test` builds and runs it as bin/test-views.
//
//  Contributing
//  ------------
//  One small function per widget; each check names what it expects so a
//  FAIL line says what broke.  Use the App's theme colours, not literals.
// ============================================================================
#include <cstdio>
#include <string>
#include <vector>

#include "graphicx/layout.h"
#include "graphicx/richtext.h"
#include "graphicx/testing.h"
#include "graphicx/views.h"

using namespace gfx;
using namespace gfx::ui;

namespace {

int checks = 0, failures = 0;

void check(bool ok, const std::string& what, const std::string& detail = std::string()) {
    ++checks;
    if (!ok) ++failures;
    std::printf("%s  %s%s%s\n", ok ? "PASS" : "FAIL", what.c_str(), detail.empty() ? "" : "  -- ", detail.c_str());
}

std::string num(int v) {
    char b[32];
    std::snprintf(b, sizeof(b), "%d", v);
    return b;
}

std::string hexOf(Rgb c) {
    char b[16];
    std::snprintf(b, sizeof(b), "#%02x%02x%02x", c.r, c.g, c.b);
    return b;
}

// ---------------------------------------------------------------- RichText --

void testRichText() {
    std::vector<RichSpan> s = parseRich("[good]ok[/] done");
    check(s.size() == 2 && s[0].text == "ok" && s[0].style.color == RichColor::Good && s[1].text == " done" &&
              s[1].style.color == RichColor::Base,
          "rich: [good]..[/] gives a good span then a base span");

    check(stripRich("a [[b] c") == "a [b] c", "rich: [[ is a literal [", stripRich("a [[b] c"));
    check(stripRich("[INFO] 12:00 [x]") == "[INFO] 12:00 [x]", "rich: unknown tags stay as text");
    check(stripRich("a[/b]b") == "ab", "rich: unmatched known close tag is dropped");

    s = parseRich("[b][bad]X[/] Y[/b]Z");
    check(s.size() == 3 && s[0].style.color == RichColor::Bad && (s[0].style.attrs & Bold) && s[1].text == " Y" &&
              s[1].style.color == RichColor::Base && (s[1].style.attrs & Bold) && s[2].style.attrs == Plain,
          "rich: nested styles combine and close in order");

    s = parseRich("[b][good]A[/b]B[/]C");
    check(s.size() == 3 && s[1].text == "B" && s[1].style.color == RichColor::Good && !(s[1].style.attrs & Bold) &&
              s[2].style.color == RichColor::Base,
          "rich: [/name] closes that tag even when not the newest");

    s = parseRich("[#ff8000]o[/#]k");
    check(s.size() == 2 && s[0].style.color == RichColor::Custom && s[0].style.rgb == rgb(255, 128, 0) &&
              s[1].style.color == RichColor::Base,
          "rich: [#rrggbb] colour and [/#] close");
    check(stripRich("[#12]x") == "[#12]x", "rich: bad hex colour stays as text");

    check(richColumns("[b]abc[/b]\nde") == 3, "rich: richColumns is the widest line", num(richColumns("[b]abc[/b]\nde")));

    const std::string raw = "a [b] c [[ d";
    check(stripRich(escapeRich(raw)) == raw, "rich: escapeRich round trip");

    // Wrapping matches ui::wrap for the same plain text.
    const std::string plain = "The quick brown fox jumps over the lazy dog, then a verylongwordthatmustbesplit here.\nSecond  line";
    bool same = true;
    std::string where;
    for (int w = 1; w <= 30 && same; ++w) {
        std::vector<std::string> a = wrap(plain, w);
        std::vector<RichLine> b = wrapRich(escapeRich(plain), w);
        if (a.size() != b.size()) {
            same = false;
            where = "width " + num(w) + ": " + num(static_cast<int>(a.size())) + " vs " + num(static_cast<int>(b.size())) + " lines";
            break;
        }
        for (size_t i = 0; i < a.size(); ++i) {
            std::string line;
            for (size_t k = 0; k < b[i].size(); ++k) line += b[i][k].text;
            if (line != a[i]) {
                same = false;
                where = "width " + num(w) + " line " + num(static_cast<int>(i)) + ": '" + line + "' vs '" + a[i] + "'";
                break;
            }
        }
    }
    check(same, "rich: wrapRich breaks like ui::wrap", where);

    std::vector<RichLine> wl = wrapRich("[bad]red words[/] plain", 9);
    check(wl.size() == 2 && wl[0].size() == 1 && wl[0][0].text == "red words" && wl[0][0].style.color == RichColor::Bad &&
              wl[1][0].text == "plain" && wl[1][0].style.color == RichColor::Base,
          "rich: wrapped words keep their style");

    // Drawing: colours on the screen.
    App app;
    const Theme& t = app.theme();
    RichLabel label("[good]OK[/] [bad]ERR[/] [#0000ff]B[/]");
    app.setLayout(column().add(label, fixed(1)));
    TestScreen screen(app, 30, 3);
    check(screen.row(0) == "OK ERR B", "rich: RichLabel shows the text without tags", screen.row(0));
    check(screen.at(0, 0).fg == t.good, "rich: [good] drawn in theme good", hexOf(screen.at(0, 0).fg));
    check(screen.at(3, 0).fg == t.bad, "rich: [bad] drawn in theme bad", hexOf(screen.at(3, 0).fg));
    check(screen.at(2, 0).fg == t.text, "rich: unstyled text in theme text");
    check(screen.at(7, 0).fg == rgb(0, 0, 255), "rich: [#0000ff] drawn blue");

    RichLabel wrapped("[b]one two three four[/b]");
    wrapped.setWrap();
    Extent e = wrapped.preferredSize(9, 0);
    check(e.height == 3 && e.width == 7, "rich: RichLabel wrap preferredSize", num(e.width) + "x" + num(e.height));
    RichLabel two("ab\n[u]cdef[/u]");
    e = two.preferredSize(0, 0);
    check(e.width == 4 && e.height == 2, "rich: RichLabel lines preferredSize", num(e.width) + "x" + num(e.height));
}

// ---------------------------------------------------------------- TextView --

void testTextView() {
    App app;
    const Theme& t = app.theme();
    TextView log("Log");
    app.setLayout(column().add(log, flex()));
    TestScreen screen(app, 30, 12);  // content: x 2..27, y 1..10 (10 rows)

    check(screen.row(0).find("Log") != std::string::npos && screen.at(0, 0).ch == 0x256D, "text: framed with the title",
          screen.row(0));
    log.setPlaceholder("nothing yet");
    screen.frame();
    check(screen.contains("nothing yet") && screen.at(2, 1).fg == t.dim, "text: placeholder while empty");

    log.append("[good]connected[/]\n");
    screen.frame();
    int fx = -1, fy = -1;
    check(screen.find("connected", fx, fy) && fx == 2 && fy == 1, "text: appended line at the content's top-left", screen.row(1));
    check(screen.at(2, 1).fg == t.good, "text: markup colour [good]", hexOf(screen.at(2, 1).fg));
    check(!screen.contains("[good]"), "text: tags are not shown");

    for (int i = 1; i <= 40; ++i) log.append("line " + num(i) + "\n");
    screen.frame();
    check(screen.contains("line 40") && !screen.contains("line 30 ") && !screen.contains("connected"),
          "text: follows the tail");
    check(log.following(), "text: following() while at the bottom");
    check(screen.row(10).find("line 40") != std::string::npos, "text: newest line on the last row", screen.row(10));
    check(screen.at(28, 10).ch == 0x2588 || screen.at(28, 9).ch == 0x2588, "text: scroll bar thumb at the bottom");

    screen.wheel(10, 5, true);
    check(!log.following() && !screen.contains("line 40"), "text: wheel up stops following");
    std::string before = screen.row(1);
    log.append("line 41\n");
    screen.frame();
    check(screen.row(1) == before && !screen.contains("line 41"), "text: new text does not move a scrolled view");

    app.focus(log);
    screen.key(terminal::KeyEnd);
    check(log.following() && screen.contains("line 41"), "text: End follows again");

    screen.key(terminal::KeyUp);
    check(!log.following() && !screen.contains("line 41") && screen.contains("line 40"), "text: Up scrolls one row");
    screen.key(terminal::KeyDown);
    check(log.following() && screen.contains("line 41"), "text: scrolling back to the bottom follows again");

    screen.key(terminal::KeyHome);
    check(log.scrollTop() == 0 && screen.contains("connected"), "text: Home shows the oldest line");
    screen.key(terminal::KeyPageDown);
    check(log.scrollTop() == 9, "text: PgDn moves a page minus one", num(log.scrollTop()));
    screen.wheel(10, 5, false);
    check(log.scrollTop() == 12, "text: wheel down moves 3 rows", num(log.scrollTop()));

    // Clicking the scroll bar's bottom jumps to the end.
    screen.click(28, 10);
    check(log.following(), "text: click at the scroll bar's bottom follows");

    // Wrapping.
    log.clear();
    log.append("alpha beta gamma delta epsilon zeta eta theta iota\n");
    screen.frame();
    check(screen.row(1) == "\xE2\x94\x82 alpha beta gamma delta     \xE2\x94\x82" || screen.row(1).find("alpha beta gamma delta") == 4,
          "text: long line wraps at the width", screen.row(1));
    check(screen.row(2).find("epsilon") != std::string::npos, "text: wrapped rest on the next row", screen.row(2));
    check(log.rowCount() == 3, "text: three wrapped rows (26 columns)", num(log.rowCount()));

    // Markup off: text as is.
    log.setMarkup(false);
    log.setText("[good]raw[/]");
    screen.frame();
    check(screen.contains("[good]raw[/]"), "text: markup off shows brackets");
    log.setMarkup(true);

    // Limits.
    TextView small;
    small.setMaxLines(3);
    for (int i = 0; i < 10; ++i) small.append("l" + num(i) + "\n");
    check(small.text() == "l7\nl8\nl9\n", "text: maxLines keeps the newest lines");
    TextView bytes;
    bytes.setMaxBytes(100);
    for (int i = 0; i < 100; ++i) bytes.append("0123456789\n");
    check(bytes.text().size() <= 100 && bytes.text().size() >= 75 && bytes.text()[0] == '0', "text: maxBytes trims at a line start",
          num(static_cast<int>(bytes.text().size())));

    TextView pref;
    pref.append("a\nb\nc\n");
    Extent e = pref.preferredSize(40, 0);
    check(e.height == 5 && e.width == 5, "text: preferredSize = lines + frame", num(e.width) + "x" + num(e.height));

    TextView plainView("Notes", Border::None);
    plainView.setPadding(0).setTitle("Notes");
    Rect c = (plainView.bounds = rect(0, 0, 20, 5), plainView.contentRect());
    check(c.x == 0 && c.y == 1 && c.width == 20 && c.height == 4, "text: Border::None puts the title above the content");
}

// --------------------------------------------------------------- StripView --

void testStripView() {
    App app;
    const Theme& t = app.theme();
    StripView strip("Hell");
    app.setLayout(column().add(strip, flex()));
    TestScreen screen(app, 20, 8);  // content x 2..17, y 1..6

    std::vector<float> top(4, 0.f);
    top[0] = top[1] = 1.f;  // top half bright
    std::vector<float> dark(4, 0.f);
    std::vector<float> bright(4, 1.f);
    for (int i = 0; i < 30; ++i) strip.pushColumn(top);
    strip.pushColumn(dark).pushColumn(bright);
    screen.frame();
    // Native height: 4 values = 2 cell rows.
    check(screen.at(17, 1).bg == t.text && screen.at(17, 2).bg == t.text, "strip: newest (bright) column at the right edge",
          hexOf(screen.at(17, 1).bg));
    check(screen.at(16, 1).bg == t.panel && screen.at(16, 2).bg == t.panel, "strip: dark column before it");
    check(screen.at(15, 1).bg == t.text && screen.at(15, 2).bg == t.panel, "strip: top-half column drawn top bright, bottom dark");
    check(screen.at(15, 3).bg == t.panel && screen.at(15, 3).ch == ' ', "strip: nothing below the native height");
    check(strip.preferredSize(20, 0).height == 4, "strip: preferredSize = 2 rows + frame", num(strip.preferredSize(20, 0).height));

    strip.setRows(-1);
    screen.frame();
    check(screen.at(15, 6).bg == t.panel && screen.at(15, 1).bg == t.text, "strip: rows -1 stretches to the full height");

    strip.setMaxColumns(10);
    check(strip.columns().size() == 10, "strip: maxColumns drops the oldest", num(static_cast<int>(strip.columns().size())));

    strip.setColormap(Colormap::Hot).setRows(0);
    screen.frame();
    check(screen.at(17, 1).bg == colormap(Colormap::Hot, 1.0), "strip: colormap option");
}

// -------------------------------------------------------------- RasterView --

void testRasterView() {
    App app;
    const Theme& t = app.theme();
    RasterView fax("FAX");
    app.setLayout(column().add(fax, flex()));
    TestScreen screen(app, 14, 8);  // content x 2..11 (10 wide), y 1..6 (6 rows)

    check(screen.contains("waiting f"), "raster: placeholder while empty", screen.row(1));

    fax.beginPicture(10);
    std::vector<std::uint8_t> red(30, 0), blue(30, 0);
    for (int i = 0; i < 10; ++i) {
        red[static_cast<size_t>(i) * 3] = 255;
        blue[static_cast<size_t>(i) * 3 + 2] = 255;
    }
    for (int i = 0; i < 20; ++i) fax.addRow(red);
    check(fax.addRow(blue) == 20 && fax.rowCount() == 21, "raster: addRow returns the row index");
    screen.frame();
    // 10 px wide in 10 cells: 12 pixel rows fit, the newest at the bottom.
    check(screen.at(5, 6).bg == rgb(0, 0, 255) && screen.at(5, 6).fg == rgb(255, 0, 0), "raster: newest row at the bottom",
          hexOf(screen.at(5, 6).fg) + "/" + hexOf(screen.at(5, 6).bg));
    check(screen.at(5, 1).bg == rgb(255, 0, 0) && screen.at(2, 3).bg == rgb(255, 0, 0), "raster: fills the width");
    Image pic = fax.picture();
    check(pic.width() == 10 && pic.height() == 21 && pic.get(0, 20) == rgb(0, 0, 255), "raster: picture() has every row");

    fax.setRow(25, red);
    check(fax.rowCount() == 26 && fax.picture().get(3, 23) == rgb(0, 0, 0), "raster: setRow past the end grows, gaps black");

    // Known height: the whole picture to scale, rows to come in panel colour.
    fax.beginPicture(4, 4);
    std::vector<Rgb> green(4, rgb(0, 255, 0));
    fax.addRow(green);
    fax.addRow(green);
    screen.frame();
    // 4x4 px in 10x6 cells: fit = min(10/4, 12/4) = 2.5 -> 10 x 5 cells.
    check(screen.at(2, 1).bg == rgb(0, 255, 0) && screen.at(11, 2).bg == rgb(0, 255, 0), "raster: known height keeps the shape");
    check(screen.at(5, 4).bg == t.panel, "raster: rows still to come in the panel colour", hexOf(screen.at(5, 4).bg));
    check(fax.preferredSize(0, 0).height == 2 + 2 && fax.preferredSize(0, 0).width == 4 + 4, "raster: preferredSize",
          num(fax.preferredSize(0, 0).width) + "x" + num(fax.preferredSize(0, 0).height));

    // Any pixel mode: braille dots for the same picture, the same cells.
    fax.mode = PixelMode::Braille;
    screen.frame();
    // (cell row 3 holds the edge between the green rows and those to come)
    check(screen.at(5, 3).ch > 0x2800 && screen.at(5, 3).ch < 0x28FF, "raster: braille mode draws dots", hexOf(screen.at(5, 3).fg));
    fax.mode = PixelMode::Dots;
    screen.frame();
    check(screen.at(5, 1).ch > 0x2800 && screen.at(5, 1).ch <= 0x28FF && screen.at(5, 1).fg == rgb(0, 255, 0),
          "raster: dots mode, lit in the picture's colour", hexOf(screen.at(5, 1).fg));
    fax.mode = PixelMode::HalfBlocks;

    fax.clear();
    screen.frame();
    check(fax.empty() && screen.contains("waiting f"), "raster: clear() shows the placeholder again");
}

// -------------------------------------------------------------- ScrollView --

// A tall widget that writes "row N" on each of its rows and remembers
// where it was clicked.
class Rows : public Widget {
public:
    Rows() : clickedY(-1) {}
    int clickedY;
    Extent preferredSize(int, int) const { return extent(10, 40); }
    void draw(Painter& p, const Theme& t, bool) {
        for (int y = 0; y < p.height(); ++y) p.text(0, y, "row " + num(y), t.text);
    }
    bool handle(const Event& e) {
        if (e.type == terminal::EventType::Mouse && e.action == terminal::MouseAction::Press) clickedY = e.y;
        return true;
    }
};

void testScrollView() {
    App app;
    ScrollView lines("Lines");
    lines.setLines(100, [](Painter& p, int line, const Theme& t) { p.text(0, 0, "line " + num(line), t.text); });
    app.setLayout(column().add(lines, flex()));
    TestScreen screen(app, 20, 12);  // content y 1..10

    check(screen.row(1).find("line 0") != std::string::npos && screen.contains("line 9") && !screen.contains("line 10"),
          "scroll: lines mode shows the first rows");
    screen.wheel(5, 5, false);
    check(lines.scrollTop() == 3 && screen.row(1).find("line 3") != std::string::npos, "scroll: wheel down 3 rows", screen.row(1));
    app.focus(lines);
    screen.key(terminal::KeyEnd);
    check(screen.contains("line 99") && lines.scrollTop() == 90, "scroll: End shows the last line", num(lines.scrollTop()));
    lines.ensureVisible(50);
    screen.frame();
    check(lines.scrollTop() == 50 && screen.row(1).find("line 50") != std::string::npos, "scroll: ensureVisible above scrolls up");
    lines.ensureVisible(70, 2);
    check(lines.scrollTop() == 62, "scroll: ensureVisible below scrolls the least", num(lines.scrollTop()));
    screen.key(terminal::KeyHome);
    check(lines.scrollTop() == 0, "scroll: Home");

    // A child widget with a virtual height.
    Rows rows;
    ScrollView sv("Child");
    sv.setContent(rows);
    app.setLayout(column().add(sv, flex()));
    screen.frame();
    check(sv.totalRows() == 40 && screen.row(1).find("row 0") != std::string::npos, "scroll: child drawn from its top");
    sv.scrollTo(5);
    screen.frame();
    check(screen.row(1).find("row 5") != std::string::npos && screen.row(10).find("row 14") != std::string::npos,
          "scroll: child shifted by the scroll position", screen.row(1));
    screen.click(4, 3);
    check(rows.clickedY == 7, "scroll: clicks reach the child in its own coordinates", num(rows.clickedY));
    check(sv.preferredSize(30, 0).height == 42 && sv.preferredSize(30, 20).height == 20, "scroll: preferredSize capped");
}

// -------------------------------------------------------------- LevelMeter --

void testLevelMeter() {
    App app;
    const Theme& t = app.theme();
    LevelMeter vu;
    vu.setChannels({"L", "R"}).setScaleEvery(20);
    vu.set(0, -6, "-6 dB");
    vu.set(1, -60, "-inf");
    app.setLayout(column().add(vu, fit()));
    TestScreen screen(app, 30, 6);  // bar: x 2 .. 23 (22 cells), value right

    check(vu.preferredSize(30, 0).height == 3, "level: preferredSize = channels + scale");
    check(screen.row(0).find("L ") == 0 && screen.row(1).find("R ") == 0, "level: labels on the left");
    check(screen.row(0).find("-6 dB") != std::string::npos && screen.row(1).find("-inf") != std::string::npos,
          "level: value texts on the right", screen.row(0));
    int lit0 = 0, lit1 = 0;
    for (int x = 2; x < 24; ++x) {
        if (screen.at(x, 0).ch == 0x25AE || screen.at(x, 0).ch == 0x2503) ++lit0;  // lit or the peak marker
        if (screen.at(x, 1).ch == 0x25AE) ++lit1;
    }
    check(lit0 == 20 && lit1 == 0, "level: segments lit by value (-6 of -60..0)", num(lit0) + "/" + num(lit1));
    check(screen.at(2, 0).fg == t.good && screen.at(20, 0).fg == t.warn, "level: zone colours good then warn",
          hexOf(screen.at(20, 0).fg));
    check(screen.row(2).find("-60") == 2 && screen.row(2).find("0") != std::string::npos, "level: scale row", screen.row(2));

    vu.setPeakHold(false);
    vu.set(0, 0);
    screen.frame();
    check(screen.at(23, 0).fg == t.bad && screen.row(0).find("-6 dB") != std::string::npos,
          "level: full scale reaches the bad zone, text kept");
    vu.setPeakHold(true);
    vu.set(0, 0);
    vu.set(0, -30);
    check(vu.channels[0].peak == -0.5 && vu.channels[0].value == -30, "level: peak holds and decays per update");
    screen.frame();
    bool peakShown = false;
    for (int x = 2; x < 24; ++x)
        if (screen.at(x, 0).ch == 0x2503) peakShown = true;
    check(peakShown, "level: peak marker drawn");
    vu.resetPeaks();
    vu.set(3, -10, "x");
    check(vu.channels.size() == 4 && vu.channels[3].peak == -10, "level: set() past the end adds channels");
}

}  // namespace

// [on COLOUR] backgrounds: parsed into RichStyle::background, drawn as the
// cells' background, other cells keep theirs, unknown "on" forms are text.
void testRichBackground() {
    std::vector<RichSpan> s = parseRich("a[on #203060]b[/on]c");
    check(s.size() == 3 && s[1].text == "b" && s[1].style.background == RichColor::Custom && s[1].style.bgRgb == rgb(0x20, 0x30, 0x60) &&
              s[0].style.background == RichColor::Base && s[2].style.background == RichColor::Base,
          "rich bg: [on #rrggbb]..[/on] sets a background span");
    s = parseRich("[on accent][bad]X[/bad]Y[/on]");
    check(s.size() == 2 && s[0].style.background == RichColor::Accent && s[0].style.color == RichColor::Bad &&
              s[1].style.background == RichColor::Accent && s[1].style.color == RichColor::Base,
          "rich bg: a background and a colour nest independently");
    s = parseRich("[#ff0000][on #00ff00]Z[/#]W");
    check(s.size() == 2 && s[0].style.color == RichColor::Custom && s[1].style.color == RichColor::Base &&
              s[1].style.background == RichColor::Custom,
          "rich bg: [/#] closes the colour, not the background");
    check(stripRich("[on]x[on #12]y[on purple]z") == "[on]x[on #12]y[on purple]z", "rich bg: bare or unknown [on ...] stays as text",
          stripRich("[on]x[on #12]y[on purple]z"));
    check(parseRich("[on dim]q").front().style != parseRich("[on good]q").front().style, "rich bg: styles with other backgrounds differ");

    App app;
    Theme t = theme("amber");
    RichLabel label("ab[on #112233][#ffffff]cd[/][/on]ef");
    app.setLayout(column().add(label, fixed(1)));
    TestScreen screen(app, 12, 1);
    check(screen.row(0) == "abcdef", "rich bg: text unchanged", screen.row(0));
    check(screen.at(2, 0).bg == rgb(0x11, 0x22, 0x33) && screen.at(3, 0).bg == rgb(0x11, 0x22, 0x33) && screen.at(2, 0).fg == rgb(255, 255, 255),
          "rich bg: tagged cells get the background", hexOf(screen.at(2, 0).bg));
    check(screen.at(1, 0).bg == screen.at(4, 0).bg && screen.at(1, 0).bg != rgb(0x11, 0x22, 0x33), "rich bg: other cells keep theirs");
    Rgb bg;
    check(richBackground(richStyle(), t, bg) == false, "rich bg: richBackground false without a background");
    RichStyle st = parseRich("[on warn]x").front().style;
    check(richBackground(st, t, bg) && bg == t.warn, "rich bg: a theme role resolves in the theme");
}

int main() {
    testRichText();
    testRichBackground();
    testTextView();
    testStripView();
    testRasterView();
    testScrollView();
    testLevelMeter();
    std::printf("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
