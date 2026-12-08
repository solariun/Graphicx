// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   src/richtext.cpp
//
//  What this file does
//  -------------------
//  The RichText markup (richtext.h): parsing tags into styled spans,
//  word wrapping spans the same way ui::wrap() wraps plain text, drawing
//  spans with a Painter, and the RichLabel widget.
//
//      std::vector<gfx::ui::RichSpan> s = gfx::ui::parseRich("[bad]error[/] at line 3");
//      // s[0] = {"error", Bad}, s[1] = {" at line 3", Base}
//
//  How it fits in
//  --------------
//  Parsing keeps a stack of open tags; the style of the text is the
//  combination of every open tag (attributes add up, the newest colour
//  wins).  Wrapping works on a list of (code point, style) glyphs so a
//  style can change in the middle of a word.
//
//  Contributing
//  ------------
//  * Never throw or fail on odd markup: unknown tags are text, unmatched
//    closes are dropped.
//  * Markup may hold untrusted text (escape it with escapeRich, but don't
//    rely on it): parsing and wrapping must stay linear in the input.  At
//    most kMaxOpenTags tags are open at once (more opening tags are
//    dropped), and wrapping never re-copies the rest of a long word.
//  * If ui::wrap() (src/ui.cpp) changes its rules, change wrapParagraph()
//    here to match, and keep the test in tests/test_views.cpp passing.
// ============================================================================
#include "graphicx/richtext.h"

#include <algorithm>

namespace gfx {
namespace ui {

// ------------------------------------------------------------------ styles --

RichStyle richStyle(RichColor color, std::uint8_t attrs) {
    RichStyle s;
    s.color = color;
    s.rgb = rgb(255, 255, 255);
    s.attrs = attrs;
    s.background = RichColor::Base;
    s.bgRgb = rgb(0, 0, 0);
    return s;
}

RichStyle richStyle(Rgb color, std::uint8_t attrs) {
    RichStyle s = richStyle(RichColor::Custom, attrs);
    s.rgb = color;
    return s;
}

bool operator==(const RichStyle& a, const RichStyle& b) {
    if (a.color != b.color || a.attrs != b.attrs || a.background != b.background) return false;
    if (a.background == RichColor::Custom && a.bgRgb != b.bgRgb) return false;
    return a.color != RichColor::Custom || a.rgb == b.rgb;
}

Rgb richColor(const RichStyle& style, const Theme& t, Rgb base) {
    switch (style.color) {
        case RichColor::Text: return t.text;
        case RichColor::Dim: return t.dim;
        case RichColor::Accent: return t.accent;
        case RichColor::Good: return t.good;
        case RichColor::Warn: return t.warn;
        case RichColor::Bad: return t.bad;
        case RichColor::Custom: return style.rgb;
        case RichColor::Base: break;
    }
    return base;
}

bool richBackground(const RichStyle& style, const Theme& t, Rgb& background) {
    if (style.background == RichColor::Base) return false;
    RichStyle fg = style;
    fg.color = style.background;
    fg.rgb = style.bgRgb;
    background = richColor(fg, t, t.background);
    return true;
}

// ----------------------------------------------------------------- parsing --

namespace {

// One open tag: its canonical name and what it does.
struct OpenTag {
    std::string name;    // "b", "i", ..., "good", "#" (any 24-bit colour), "on" (a background)
    std::uint8_t attr;   // attribute it adds (0 = none)
    bool hasColor;       // whether it sets the colour
    bool background;     // the colour is a background ([on ...])
    RichStyle color;     // the colour it sets
};

int hexDigit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

std::string canonical(const std::string& n);

// Canonical name of a tag name, or "" when it is not a tag we know.
// "on X" (a background) is "on" when X is a colour tag ("on #203060",
// "on accent"); a bare "on" is only valid in a close tag ([/on]).
std::string canonical(const std::string& n) {
    if (n == "on") return "on";
    if (n.size() > 3 && n.compare(0, 3, "on ") == 0) {
        const std::string c = canonical(n.substr(3));
        if (c == "#" && n.size() == 10) return "on";
        if (c == "text" || c == "dim" || c == "accent" || c == "good" || c == "warn" || c == "bad") return "on";
        return std::string();
    }
    if (n == "b" || n == "bold") return "b";
    if (n == "i" || n == "italic") return "i";
    if (n == "u" || n == "underline") return "u";
    if (n == "s" || n == "strike") return "s";
    if (n == "r" || n == "reverse") return "r";
    if (n == "text" || n == "dim" || n == "accent" || n == "good" || n == "warn" || n == "bad") return n;
    if (!n.empty() && n[0] == '#') {
        if (n.size() == 1) return "#";  // only valid in a close tag: [/#]
        if (n.size() != 7) return std::string();
        for (size_t i = 1; i < 7; ++i)
            if (hexDigit(n[i]) < 0) return std::string();
        return "#";
    }
    return std::string();
}

// Builds the tag for an opening name (already known to be valid).
OpenTag makeTag(const std::string& name) {
    if (canonical(name) == "on") {  // a background: the colour of the tag after "on "
        OpenTag t = makeTag(name.substr(3));
        t.name = "on";
        t.background = true;
        return t;
    }
    OpenTag t;
    t.name = canonical(name);
    t.attr = 0;
    t.hasColor = false;
    t.background = false;
    t.color = richStyle();
    const std::string& c = t.name;
    if (c == "b") t.attr = Bold;
    else if (c == "i") t.attr = Italic;
    else if (c == "u") t.attr = Underline;
    else if (c == "s") t.attr = Strike;
    else if (c == "r") t.attr = Reverse;
    else {
        t.hasColor = true;
        if (c == "text") t.color = richStyle(RichColor::Text);
        else if (c == "dim") t.color = richStyle(RichColor::Dim);
        else if (c == "accent") t.color = richStyle(RichColor::Accent);
        else if (c == "good") t.color = richStyle(RichColor::Good);
        else if (c == "warn") t.color = richStyle(RichColor::Warn);
        else if (c == "bad") t.color = richStyle(RichColor::Bad);
        else {
            int v[6];
            for (int i = 0; i < 6; ++i) v[i] = hexDigit(name[static_cast<size_t>(i) + 1]);
            t.color = richStyle(rgb(static_cast<std::uint8_t>(v[0] * 16 + v[1]), static_cast<std::uint8_t>(v[2] * 16 + v[3]),
                                    static_cast<std::uint8_t>(v[4] * 16 + v[5])));
        }
    }
    return t;
}

RichStyle styleOf(const std::vector<OpenTag>& stack) {
    RichStyle s = richStyle();
    for (size_t i = 0; i < stack.size(); ++i) {
        s.attrs = static_cast<std::uint8_t>(s.attrs | stack[i].attr);
        if (stack[i].hasColor && stack[i].background) {
            s.background = stack[i].color.color;
            s.bgRgb = stack[i].color.rgb;
        } else if (stack[i].hasColor) {
            s.color = stack[i].color.color;
            s.rgb = stack[i].color.rgb;
        }
    }
    return s;
}

void emit(std::vector<RichSpan>& out, const std::string& text, const RichStyle& style) {
    if (text.empty()) return;
    if (!out.empty() && out.back().style == style) {
        out.back().text += text;
        return;
    }
    RichSpan s;
    s.text = text;
    s.style = style;
    out.push_back(s);
}

}  // namespace

// Open tags kept at once; deeper opening tags are dropped (styleOf() walks
// the stack, so an unbounded stack would make hostile markup quadratic).
const size_t kMaxOpenTags = 32;

std::vector<RichSpan> parseRich(const std::string& m) {
    std::vector<RichSpan> out;
    std::vector<OpenTag> stack;
    RichStyle style = richStyle();
    std::string pending;  // text in the current style, not emitted yet
    size_t i = 0;
    while (i < m.size()) {
        char c = m[i];
        if (c != '[') {
            size_t next = m.find('[', i);
            if (next == std::string::npos) next = m.size();
            pending.append(m, i, next - i);
            i = next;
            continue;
        }
        if (i + 1 < m.size() && m[i + 1] == '[') {  // "[[" = "["
            pending += '[';
            i += 2;
            continue;
        }
        // A tag is at most 24 characters: look no further (linear time).
        const size_t end = std::min(m.size(), i + 26);
        size_t close = std::string::npos, nextOpen = std::string::npos;
        for (size_t k = i + 1; k < end; ++k) {
            if (m[k] == ']') {
                close = k;
                break;
            }
            if (m[k] == '[') {
                nextOpen = k;
                break;
            }
        }
        if (close == std::string::npos || (nextOpen != std::string::npos && nextOpen < close) || close - i > 24) {
            pending += '[';  // not a tag
            ++i;
            continue;
        }
        std::string name = m.substr(i + 1, close - i - 1);
        bool closing = !name.empty() && name[0] == '/';
        if (closing) name.erase(0, 1);
        std::string canon = name.empty() ? std::string() : canonical(name);
        if (closing && name.empty()) {
            // [/]: closes the newest tag (nothing open: dropped).
            emit(out, pending, style);
            pending.clear();
            if (!stack.empty()) stack.pop_back();
        } else if (canon.empty() || (!closing && canon == "#" && name.size() != 7) || (!closing && name == "on")) {
            pending += '[';  // unknown: literal text
            ++i;
            continue;
        } else if (closing) {
            emit(out, pending, style);
            pending.clear();
            for (size_t k = stack.size(); k-- > 0;) {
                if (stack[k].name == canon) {
                    stack.erase(stack.begin() + static_cast<long>(k));
                    break;
                }
            }
        } else {
            emit(out, pending, style);
            pending.clear();
            if (stack.size() < kMaxOpenTags) stack.push_back(makeTag(name));
        }
        style = styleOf(stack);
        i = close + 1;
    }
    emit(out, pending, style);
    return out;
}

std::string stripRich(const std::string& markup) {
    std::vector<RichSpan> spans = parseRich(markup);
    std::string out;
    for (size_t i = 0; i < spans.size(); ++i) out += spans[i].text;
    return out;
}

std::string escapeRich(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '[') out += "[[";
        else out += text[i];
    }
    return out;
}

int richColumns(const RichLine& line) {
    int n = 0;
    for (size_t i = 0; i < line.size(); ++i) n += columns(line[i].text);
    return n;
}

int richColumns(const std::string& markup) {
    std::vector<RichLine> lines = splitRichLines(parseRich(markup));
    int w = 0;
    for (size_t i = 0; i < lines.size(); ++i) w = std::max(w, richColumns(lines[i]));
    return w;
}

// ---------------------------------------------------------------- wrapping --

namespace {

struct Glyph {
    std::uint32_t cp;
    size_t style;  // index into the span list
};
typedef std::vector<Glyph> Glyphs;

RichLine toLine(const Glyphs& g, const std::vector<RichSpan>& spans) {
    RichLine line;
    for (size_t i = 0; i < g.size(); ++i) {
        const RichStyle& st = spans[g[i].style].style;
        if (line.empty() || line.back().style != st) {
            RichSpan s;
            s.style = st;
            line.push_back(s);
        }
        appendUtf8(line.back().text, g[i].cp);
    }
    return line;
}

// Paragraphs: the glyphs between '\n's.
std::vector<Glyphs> paragraphs(const std::vector<RichSpan>& spans) {
    std::vector<Glyphs> paras(1);
    for (size_t s = 0; s < spans.size(); ++s) {
        const std::string& t = spans[s].text;
        size_t pos = 0;
        while (pos < t.size()) {
            std::uint32_t cp = nextCodePoint(t, pos);
            if (cp == '\n') {
                paras.push_back(Glyphs());
                continue;
            }
            Glyph g = {cp, s};
            paras.back().push_back(g);
        }
    }
    return paras;
}

// Greedy word wrap of one paragraph, the same rules as ui::wrap().
void wrapParagraph(const Glyphs& para, int width, const std::vector<RichSpan>& spans, std::vector<RichLine>& out) {
    const size_t w = static_cast<size_t>(width);
    Glyphs line;
    size_t i = 0;
    while (i < para.size()) {
        size_t sp = i;
        while (sp < para.size() && para[sp].cp != ' ') ++sp;
        Glyphs word(para.begin() + static_cast<long>(i), para.begin() + static_cast<long>(sp));
        bool hasSpaceBefore = i > 0;
        Glyph space = hasSpaceBefore ? para[i - 1] : Glyph();
        i = sp >= para.size() ? para.size() : sp + 1;
        if (word.size() > w) {  // longer than a line: hard split (one erase, not one per piece)
            if (!line.empty()) {
                out.push_back(toLine(line, spans));
                line.clear();
            }
            size_t at = 0;
            for (; word.size() - at > w; at += w)
                out.push_back(toLine(Glyphs(word.begin() + static_cast<long>(at), word.begin() + static_cast<long>(at + w)), spans));
            word.erase(word.begin(), word.begin() + static_cast<long>(at));
        }
        if (line.empty()) {
            line = word;
        } else if (line.size() + 1 + word.size() <= w) {
            if (!hasSpaceBefore) {
                space.cp = ' ';
                space.style = line.back().style;
            }
            line.push_back(space);
            line.insert(line.end(), word.begin(), word.end());
        } else {
            out.push_back(toLine(line, spans));
            line = word;
        }
    }
    out.push_back(toLine(line, spans));
}

}  // namespace

std::vector<RichLine> wrapRich(const std::vector<RichSpan>& spans, int width) {
    std::vector<RichLine> out;
    if (width <= 0) return out;
    std::vector<Glyphs> paras = paragraphs(spans);
    for (size_t p = 0; p < paras.size(); ++p) wrapParagraph(paras[p], width, spans, out);
    return out;
}

std::vector<RichLine> wrapRich(const std::string& markup, int width) { return wrapRich(parseRich(markup), width); }

std::vector<RichLine> splitRichLines(const std::vector<RichSpan>& spans) {
    std::vector<RichLine> out(1);
    for (size_t s = 0; s < spans.size(); ++s) {
        const std::string& t = spans[s].text;
        size_t start = 0;
        while (start <= t.size()) {
            size_t nl = t.find('\n', start);
            std::string piece = t.substr(start, nl == std::string::npos ? std::string::npos : nl - start);
            if (!piece.empty()) {
                RichSpan sp;
                sp.text = piece;
                sp.style = spans[s].style;
                out.back().push_back(sp);
            }
            if (nl == std::string::npos) break;
            out.push_back(RichLine());
            start = nl + 1;
        }
    }
    return out;
}

// ----------------------------------------------------------------- drawing --

int drawRichLine(Painter& p, int x, int y, const RichLine& line, const Theme& t, Rgb base, std::uint8_t baseAttrs) {
    for (size_t i = 0; i < line.size(); ++i) {
        const RichSpan& s = line[i];
        Rgb bg;
        if (richBackground(s.style, t, bg))
            x = p.text(x, y, s.text, richColor(s.style, t, base), bg, static_cast<std::uint8_t>(baseAttrs | s.style.attrs));
        else
            x = p.text(x, y, s.text, richColor(s.style, t, base), static_cast<std::uint8_t>(baseAttrs | s.style.attrs));
    }
    return x;
}

int drawRich(Painter& p, int x, int y, const std::string& markup, const Theme& t) { return drawRich(p, x, y, markup, t, t.text); }

int drawRich(Painter& p, int x, int y, const std::string& markup, const Theme& t, Rgb base, std::uint8_t baseAttrs) {
    std::vector<RichLine> lines = splitRichLines(parseRich(markup));
    return drawRichLine(p, x, y, lines.front(), t, base, baseAttrs);
}

namespace {

// The first `width` columns of a line, with "…" in the last column when
// something was cut (width > 1).
RichLine cutLine(const RichLine& line, int width) {
    if (richColumns(line) <= width) return line;
    RichLine out;
    int keep = width > 1 ? width - 1 : width;
    for (size_t i = 0; i < line.size() && keep > 0; ++i) {
        RichSpan s;
        s.style = line[i].style;
        size_t pos = 0;
        while (pos < line[i].text.size() && keep > 0) {
            appendUtf8(s.text, nextCodePoint(line[i].text, pos));
            --keep;
        }
        out.push_back(s);
    }
    if (width > 1 && !out.empty()) out.back().text += "\xE2\x80\xA6";  // …
    return out;
}

void drawAligned(Painter& p, const Rect& r, const RichLine& line, const Theme& t, Align align, Rgb base, std::uint8_t attrs) {
    if (r.width <= 0 || r.height <= 0) return;
    RichLine l = cutLine(line, r.width);
    int w = richColumns(l);
    int x = r.x;
    if (align == Align::Center) x += (r.width - w) / 2;
    else if (align == Align::Right) x += r.width - w;
    drawRichLine(p, x, r.y + (r.height - 1) / 2, l, t, base, attrs);
}

}  // namespace

void drawRich(Painter& p, const Rect& r, const std::string& markup, const Theme& t, Align align, Rgb base, std::uint8_t baseAttrs) {
    std::vector<RichLine> lines = splitRichLines(parseRich(markup));
    drawAligned(p, r, lines.front(), t, align, base, baseAttrs);
}

int drawRichParagraph(Painter& p, const Rect& r, const std::string& markup, const Theme& t) {
    return drawRichParagraph(p, r, markup, t, t.text);
}

int drawRichParagraph(Painter& p, const Rect& r, const std::string& markup, const Theme& t, Rgb base, std::uint8_t baseAttrs) {
    std::vector<RichLine> lines = wrapRich(markup, r.width);
    int n = std::min(static_cast<int>(lines.size()), std::max(0, r.height));
    for (int i = 0; i < n; ++i) drawRichLine(p, r.x, r.y + i, lines[static_cast<size_t>(i)], t, base, baseAttrs);
    return n;
}

// --------------------------------------------------------------- RichLabel --

RichLabel::RichLabel(const std::string& markup, Align a)
    : text(markup), align(a), wrap(false), useColor(false), color(rgb(255, 255, 255)), attrs(Plain) {}

Extent RichLabel::preferredSize(int availableWidth, int) const {
    std::vector<RichLine> lines = wrap ? wrapRich(text, std::max(1, availableWidth)) : splitRichLines(parseRich(text));
    int w = 0;
    for (size_t i = 0; i < lines.size(); ++i) w = std::max(w, richColumns(lines[i]));
    return extent(w, std::max(1, static_cast<int>(lines.size())));
}

void RichLabel::draw(Painter& p, const Theme& t, bool) {
    Rgb base = !enabled ? t.dim : (useColor ? color : t.text);
    std::vector<RichLine> lines = wrap ? wrapRich(text, p.width()) : splitRichLines(parseRich(text));
    for (int y = 0; y < p.height() && y < static_cast<int>(lines.size()); ++y)
        drawAligned(p, rect(0, y, p.width(), 1), lines[static_cast<size_t>(y)], t, align, base, attrs);
}

}  // namespace ui
}  // namespace gfx
