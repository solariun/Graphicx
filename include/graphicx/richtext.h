// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   include/graphicx/richtext.h
//
//  What this file does
//  -------------------
//  RichText: a tiny markup for coloured, styled text in the terminal, and
//  the Painter helpers and RichLabel widget that draw it.
//
//      [b]bold[/b]  [i]italic[/i]  [u]underlined[/u]  [s]struck[/s]
//      [r]reverse[/r]
//      [text] [dim] [accent] [good] [warn] [bad]   theme colours
//      [#ff8800]any colour[/]                       24-bit colour
//      [on #203060]..[/on]  [on accent]..[/on]      a background (any of the
//                                                   colours above)
//      [/]       closes the most recent open tag
//      [/name]   closes the most recent tag of that name ([/#] any colour)
//      [[        a literal "["
//  Anything else in brackets ("[INFO]", "[12:00]") is ordinary text, so
//  log lines stay readable.  Styles nest: "[b][good]OK[/] done[/b]".
//  Theme colours are looked up when the text is drawn, so the same text
//  follows a theme change.
//
//      gfx::ui::drawRich(p, 1, 0, "[good]connected[/] to [accent]host[/]", theme);
//      gfx::ui::RichLabel status("[b]Ready[/b] - [dim]press F1 for help[/]");
//      status.setWrap();
//
//  How it fits in
//  --------------
//  Builds on ui.h (Painter, columns, appendUtf8) and widgets.h (Widget,
//  Theme).  TextView (views.h) uses it for its markup mode; any widget can
//  call drawRich / drawRichParagraph for coloured text.
//
//  Contributing
//  ------------
//  * Keep the markup tiny and forgiving: an unknown tag is literal text,
//    an unmatched close tag is ignored, never an error.
//  * New tag names go in parseRich() (src/richtext.cpp) and in the list
//    above; keep them short and lower case.
//  * wrapRich() must break lines exactly like ui::wrap() does for the same
//    plain text, so plain and rich text line up.
// ============================================================================
#ifndef GRAPHICX_RICHTEXT_H
#define GRAPHICX_RICHTEXT_H

#include <cstdint>
#include <string>
#include <vector>

#include "widgets.h"

namespace gfx {
namespace ui {

// The colour of a piece of rich text, by role.  Roles are resolved against
// the Theme when drawn (richColor()); Base means "the colour the caller
// asked for" (usually the theme's text colour).
enum class RichColor {
    Base,    // the drawing call's base colour (no colour tag open)
    Text,    // [text]   Theme::text
    Dim,     // [dim]    Theme::dim
    Accent,  // [accent] Theme::accent
    Good,    // [good]   Theme::good
    Warn,    // [warn]   Theme::warn
    Bad,     // [bad]    Theme::bad
    Custom   // [#rrggbb] RichStyle::rgb
};

// How a piece of rich text looks: a colour role (plus the exact colour
// for Custom), a background role ([on ...] tags; Base keeps the
// background already there) and text attributes (ui::Attr values combined
// with |).
struct RichStyle {
    RichColor color;       // colour role (default Base)
    Rgb rgb;               // the colour when color == RichColor::Custom
    std::uint8_t attrs;    // Bold, Italic, Underline, Strike, Reverse ... (default Plain)
    RichColor background;  // background role (default Base: the cells keep theirs)
    Rgb bgRgb;             // the background when background == RichColor::Custom
};
// A RichStyle in one call: richStyle(RichColor::Good, Bold).
RichStyle richStyle(RichColor color = RichColor::Base, std::uint8_t attrs = Plain);
// A RichStyle with an exact colour (RichColor::Custom).
RichStyle richStyle(Rgb color, std::uint8_t attrs = Plain);
bool operator==(const RichStyle& a, const RichStyle& b);
inline bool operator!=(const RichStyle& a, const RichStyle& b) { return !(a == b); }

// A run of text in one style.  `text` is UTF-8 and may contain '\n'
// (parseRich keeps line breaks inside spans; wrapRich removes them).
struct RichSpan {
    std::string text;
    RichStyle style;
};
// One screen line of rich text (the result of wrapRich): spans in order,
// no '\n' inside.
typedef std::vector<RichSpan> RichLine;

// ------------------------------------------------------------- parsing --

// Splits markup into styled spans (tags removed, "[[" turned into "[",
// unknown tags kept as text).  Adjacent text in the same style is merged
// into one span.  Styles carry over line breaks.
std::vector<RichSpan> parseRich(const std::string& markup);
// The visible text of markup: tags removed, "[[" -> "[".
std::string stripRich(const std::string& markup);
// Makes any text safe to show as markup: every "[" becomes "[[" (use it
// on text from outside, e.g. a received message, before mixing it with
// tags).
std::string escapeRich(const std::string& text);
// Visible width in columns of markup: the widest of its lines ('\n'
// separates lines).  Tags take no space.
int richColumns(const std::string& markup);
// Visible width in columns of one line (sum of its spans).
int richColumns(const RichLine& line);
// The colour a style has in `theme`; `base` is used for RichColor::Base.
Rgb richColor(const RichStyle& style, const Theme& theme, Rgb base);
// The background a style sets in `theme` ([on ...]); false when it sets
// none (RichColor::Base: the cells keep the background they have).
bool richBackground(const RichStyle& style, const Theme& theme, Rgb& background);

// ------------------------------------------------------------ wrapping --

// Word-wraps spans into lines of at most `width` columns, keeping each
// word's style.  '\n' starts a new line; words longer than the line are
// split.  Breaks exactly where ui::wrap() breaks the same plain text.
// width <= 0 gives no lines.
std::vector<RichLine> wrapRich(const std::vector<RichSpan>& spans, int width);
// The same from markup (parseRich, then wrap).
std::vector<RichLine> wrapRich(const std::string& markup, int width);
// Splits spans at '\n' only, no wrapping: one RichLine per text line.
std::vector<RichLine> splitRichLines(const std::vector<RichSpan>& spans);

// ------------------------------------------------------------- drawing --

// Draws one line of spans at (x, y) in painter coordinates; `base` and
// `baseAttrs` are the colour / attributes of unstyled text (the style's
// attributes are added to baseAttrs).  The background already there is
// kept, except under text in an [on ...] tag.  Returns the column after
// the last character.
int drawRichLine(Painter& p, int x, int y, const RichLine& line, const Theme& theme, Rgb base, std::uint8_t baseAttrs = Plain);
// Draws markup on one row starting at (x, y), unstyled text in theme.text.
// Stops at the first '\n'.  Clipped by the painter.  Returns the column
// after the last character.
int drawRich(Painter& p, int x, int y, const std::string& markup, const Theme& theme);
// The same with an explicit base colour and attributes for unstyled text.
int drawRich(Painter& p, int x, int y, const std::string& markup, const Theme& theme, Rgb base,
             std::uint8_t baseAttrs = Plain);
// Draws the first line of markup inside r (vertically centred, aligned
// left / centre / right), cut with "…" when longer than r is wide.
void drawRich(Painter& p, const Rect& r, const std::string& markup, const Theme& theme, Align align, Rgb base,
              std::uint8_t baseAttrs = Plain);
// Word-wraps markup into r (unstyled text in theme.text) and draws as many
// lines as fit.  Returns the number of lines drawn.
int drawRichParagraph(Painter& p, const Rect& r, const std::string& markup, const Theme& theme);
// The same with an explicit base colour and attributes.
int drawRichParagraph(Painter& p, const Rect& r, const std::string& markup, const Theme& theme, Rgb base,
                      std::uint8_t baseAttrs = Plain);

// ----------------------------------------------------------- RichLabel --

// A Label whose text is RichText markup.  One line per '\n' (each cut with
// "…" when too long), or word-wrapped over the rows with setWrap().
//
//     gfx::ui::RichLabel hint("[dim]Press[/] [accent]F1[/] [dim]for help[/]");
class RichLabel : public Widget {
public:
    explicit RichLabel(const std::string& markup = std::string(), Align align = Align::Left);
    std::string text;     // the markup shown
    Align align;          // per line: Left (default), Center or Right
    bool wrap;            // word-wrap over several rows (default false)
    bool useColor;        // unstyled text in `color` instead of the theme's text colour (default false)
    Rgb color;            // base colour when useColor
    std::uint8_t attrs;   // attributes added to every character (default Plain)

    RichLabel& setText(const std::string& markup) { text = markup; return *this; }
    RichLabel& setAlign(Align a) { align = a; return *this; }
    RichLabel& setWrap(bool on = true) { wrap = on; return *this; }
    RichLabel& setColor(Rgb c) { useColor = true; color = c; return *this; }
    RichLabel& setAttrs(std::uint8_t a) { attrs = a; return *this; }

    // Not wrapped: widest line x number of lines.  Wrapped: the lines at
    // availableWidth (widest wrapped line x line count).
    Extent preferredSize(int availableWidth, int availableHeight) const;
    void draw(Painter& p, const Theme& t, bool focused);
};

}  // namespace ui
}  // namespace gfx

#endif
