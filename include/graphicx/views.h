// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   include/graphicx/views.h
//
//  What this file does
//  -------------------
//  Views for things that keep arriving: logs, decoded text, scrolling
//  rasters, pictures received row by row, tall content, and audio levels.
//
//    gfx::ui::TextView    a scrolling text log: append() text (with
//                         RichText markup), word wrap, follows the newest
//                         line unless the user scrolled up, scroll bar
//    gfx::ui::StripView   a horizontal strip of columns pushed in at the
//                         right (Feld-Hellschreiber, any scrolling raster)
//    gfx::ui::RasterView  a picture built row by row (fax, SSTV, scanners)
//    gfx::ui::ScrollView  a window on content taller than the screen: a
//                         child widget or a line-drawing function
//    gfx::ui::LevelMeter  several level meters stacked (L / R audio ...)
//                         with labels, zones, values and peak hold
//
//  TextView, StripView, RasterView and ScrollView come in a frame with an
//  optional title (FramedView: setTitle, setBorder(Border::None) ...).
//
//  Example
//  -------
//      gfx::ui::App app;
//      gfx::ui::TextView log("Log");
//      log.append("[good]connected[/]\n");
//      log.append("waiting for data...");
//      gfx::ui::LevelMeter levels;
//      levels.setChannels({"L", "R"});
//      levels.set(0, -12.5, "-12.5 dB");
//      app.setLayout(gfx::ui::column().add(log, gfx::ui::flex()).add(levels, gfx::ui::fit()));
//      app.run();
//
//  How it fits in
//  --------------
//  Every view is a plain Widget (widgets.h): add it to an App or a layout
//  (layout.h).  TextView uses RichText (richtext.h) for its markup.  The
//  views keep their data themselves, so a program only pushes new data in
//  (from its own thread: lock around the calls, the views are not
//  thread-safe) and the App draws the newest state every frame.
//
//  Contributing
//  ------------
//  * Draw only inside the Painter, colours from the Theme.
//  * Every interaction must work with the keyboard (when focused) and the
//    mouse (wheel, clicks on the scroll bar).
//  * Keep append()/push*() cheap: they may be called many times a frame;
//    expensive work (wrapping, scaling) happens in draw() and is cached.
//  * Add a check to tests/test_views.cpp for every new behaviour.
// ============================================================================
#ifndef GRAPHICX_VIEWS_H
#define GRAPHICX_VIEWS_H

#include <cstdint>
#include <deque>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "richtext.h"
#include "widgets.h"

namespace gfx {
namespace ui {

// ------------------------------------------------------------ FrameBase --

// The frame shared by the views: a border (Rounded by default) with an
// optional title on its top edge, the theme's panel colour inside, and a
// column of padding left and right of the content.  With Border::None
// there is no frame; a title is then drawn as a heading row above the
// content.  The frame is drawn in the theme's focus colour while a
// focusable view has the keyboard focus.
class FrameBase : public Widget {
public:
    std::string title;   // shown on the frame (" Title "), empty = none
    Border border;       // frame style (default Border::Rounded); None = no frame
    bool filled;         // paint Theme::panel behind the content (default true)
    int padding;         // empty columns left and right of the content; -1 (default) = 1 with a frame, 0 without
    // Called when the title row (the top edge) is clicked (optional; a
    // program can open a menu there, e.g. to choose a decoder).
    std::function<void()> onTitleClick;

    // Where the content goes, in widget-local cells (inside the frame,
    // below a heading, minus the padding).  Uses `bounds`' size.
    Rect contentRect() const;
    // Cells the frame takes around the content: width (left + right) and
    // height (top + bottom), for preferredSize().
    Extent frameSize() const;

protected:
    FrameBase(const std::string& title, Border border);
    // Paints the background and the frame; returns contentRect() for the
    // painter's size.
    Rect drawFrame(Painter& p, const Theme& t, bool focused) const;
    // Handles a click on the title row; true when it was one (and
    // onTitleClick is set).
    bool handleTitleClick(const Event& e);
    // contentRect() for a widget of width x height cells.
    Rect contentRectFor(int width, int height) const;
};

// FrameBase with chainable setters that return the concrete view
// (log.setTitle("Log").setBorder(Border::Double) keeps a TextView&).
template <class Derived>
class FramedView : public FrameBase {
public:
    Derived& setTitle(const std::string& s) { title = s; return self(); }
    Derived& setBorder(Border b) { border = b; return self(); }
    Derived& setFilled(bool on = true) { filled = on; return self(); }
    Derived& setPadding(int columns) { padding = columns; return self(); }
    Derived& setOnTitleClick(std::function<void()> f) { onTitleClick = f; return self(); }

protected:
    FramedView(const std::string& t, Border b) : FrameBase(t, b) {}
    Derived& self() { return static_cast<Derived&>(*this); }
};

// ------------------------------------------------------------- TextView --

// A scrolling text log.  append() adds text (it may contain '\n' and, with
// `markup` on, RichText tags); the oldest text is dropped beyond maxBytes
// / maxLines.  Lines are word-wrapped to the width.  The view follows the
// newest line until the user scrolls up (wheel, or Up / Down / PgUp / PgDn
// / Home while focused); End, or scrolling back to the bottom, follows
// again.  A scroll bar on the right shows the position (click or drag it).
//
//     gfx::ui::TextView log("Log");
//     log.append("[good]connected[/]\n");
//     log.append("plain text, [[brackets]] doubled\n");
//     log.appendLine(fromTheAir, theme.good);   // a colour, never parsed
class TextView : public FramedView<TextView> {
public:
    explicit TextView(const std::string& title = std::string(), Border border = Border::Rounded);

    bool markup;              // interpret RichText tags (default true); false = text shown as is
    bool wrap;                // word-wrap long lines (default true); false = cut at the width
    bool scrollBar;           // show a scroll bar when there is more than fits (default true)
    size_t maxBytes;          // keep at most this many bytes, oldest dropped (default 16384; 0 = no limit)
    size_t maxLines;          // keep at most this many lines, oldest dropped (default 0 = no limit)
    int maxPreferredRows;     // preferredSize() asks for at most this many text rows (default 20)
    bool useColor;            // unstyled text in `color` instead of Theme::text (default false)
    Rgb color;                // base text colour when useColor
    std::string placeholder;  // shown dimmed while there is no text (default empty)

    TextView& setMarkup(bool on = true) { markup = on; dirty_ = true; return *this; }
    TextView& setWrap(bool on = true) { wrap = on; dirty_ = true; return *this; }
    TextView& setScrollBar(bool on = true) { scrollBar = on; return *this; }
    TextView& setMaxBytes(size_t bytes) { maxBytes = bytes; trim(); return *this; }
    TextView& setMaxLines(size_t lines) { maxLines = lines; trim(); return *this; }
    TextView& setColor(Rgb c) { useColor = true; color = c; return *this; }
    TextView& setPlaceholder(const std::string& s) { placeholder = s; return *this; }

    // Adds text at the end (no newline is added).
    TextView& append(const std::string& text);
    // Adds text and a '\n'.
    TextView& appendLine(const std::string& line) { return append(line + "\n"); }
    // The same in a colour of its own.  This text is never markup, even
    // when `markup` is on: it is shown exactly as given ("[bad]" stays
    // "[bad]"), so text from outside can be coloured safely.
    TextView& append(const std::string& text, Rgb color);
    TextView& appendLine(const std::string& line, Rgb color) { return append(line + "\n", color); }
    // Replaces everything (and follows the end again).
    TextView& setText(const std::string& text);
    // Removes everything (and follows the end again).
    void clear();
    // Everything kept (markup included).
    const std::string& text() const { return text_; }

    // ---- scrolling, in wrapped screen rows (as of the last draw)
    // Whether the view follows the newest line.
    bool following() const { return follow_; }
    // Scrolls to the end and follows new text again.
    void follow();
    // First row shown (0 = the oldest kept line).
    int scrollTop() const { return top_; }
    // Shows from row `row` on (stops following unless that is the end).
    void scrollTo(int row);
    // Moves by `rows` (negative = up, towards older text).
    void scrollBy(int rows);
    // Wrapped rows at the last draw's width, and rows the view shows.
    int rowCount() const { return static_cast<int>(rows_.size()); }
    int visibleRows() const { return view_; }

    // The rows needed for the text at that width (plus the frame), at most
    // maxPreferredRows (and availableHeight when > 0); width: the widest
    // line plus the frame, at most availableWidth.
    Extent preferredSize(int availableWidth, int availableHeight) const;
    bool focusable() const { return enabled; }
    void draw(Painter& p, const Theme& t, bool focused);
    bool handle(const Event& e);

private:
    struct ColorRun {           // text_[begin, end) in `color`, never markup
        size_t begin, end;
        Rgb color;
    };
    void trim();
    void rewrap(int width);
    std::vector<RichSpan> spans() const;  // text_ as styled spans
    std::string text_;
    std::vector<ColorRun> colors_;  // in order, not overlapping
    std::vector<RichLine> rows_;  // wrapped rows (cache)
    int wrapWidth_;               // width rows_ was made for
    bool dirty_;                  // rows_ needs remaking
    bool follow_;
    int top_, view_;
    bool dragging_;
};

// ------------------------------------------------------------ StripView --

// A horizontal strip of columns pushed in at the right edge, older ones
// moving left: Feld-Hellschreiber text, any scrolling raster.  Each column
// is a list of values 0..1 from top to bottom; it is drawn one cell wide
// with half blocks (2 values per cell row), coloured from Theme::panel
// (0) to Theme::text (1), or through a Colormap.
//
//     gfx::ui::StripView hell("Hell");
//     hell.pushColumn(std::vector<float>(14, 0.f));   // 14 dots, all dark
class StripView : public FramedView<StripView> {
public:
    explicit StripView(const std::string& title = std::string(), Border border = Border::Rounded);

    size_t maxColumns;   // columns kept (default 2000); older ones dropped
    // Height of the strip in cells: 0 (default) = the column height / 2
    // (one value per pixel), -1 = all the height there is, n = n cells
    // (values are stretched or averaged to fit).
    int rows;
    bool useColormap;    // colour through `map` instead of panel -> text (default false)
    Colormap map;        // the colormap when useColormap (default Grey)

    StripView& setMaxColumns(size_t n) { maxColumns = n; trim(); return *this; }
    StripView& setRows(int cells) { rows = cells; return *this; }
    StripView& setColormap(Colormap m) { useColormap = true; map = m; return *this; }

    // Adds one column at the right.  Values outside 0..1 are clamped.
    StripView& pushColumn(const std::vector<float>& values);
    // Adds several columns, oldest first.
    StripView& pushColumns(const std::vector<std::vector<float> >& columns);
    void clear() { columns_.clear(); }
    // The kept columns, oldest first.
    const std::deque<std::vector<float> >& columns() const { return columns_; }
    // The longest kept column (values).
    int columnHeight() const;

    // Height: the strip's rows plus the frame (0 when rows == -1); width:
    // no preference.
    Extent preferredSize(int availableWidth, int availableHeight) const;
    void draw(Painter& p, const Theme& t, bool focused);
    bool handle(const Event& e);

private:
    void trim();
    std::deque<std::vector<float> > columns_;
};

// ----------------------------------------------------------- RasterView --

// A picture that arrives row by row: fax, SSTV, scanners.  Start with
// beginPicture(width), then give rows with addRow() (the next row) or
// setRow(index) (any row; the picture grows to it, missing rows black).
// Rows are RGB bytes (3 per pixel, ffmpeg "rgb24") or Rgb pixels; longer
// rows are cut, shorter ones padded with black.
//
// Drawing (half blocks, square pixels):
//   * height unknown (beginPicture(width), fax): the picture fills the
//     width and the newest rows that fit are shown;
//   * height known (beginPicture(width, height), SSTV): the whole picture
//     keeps its shape, scaled to fit and centred; rows still to come are
//     the panel colour.
// With no rows yet, `placeholder` is shown.
// Memory is bounded by maxPixels (default 16 M pixels): a width above it is
// cut, setRow() past it is ignored, and addRow() on a picture of unknown
// height drops the oldest rows (a fax that never ends keeps scrolling).
//
//     gfx::ui::RasterView fax("FAX");
//     fax.beginPicture(1809);
//     fax.addRow(rgbBytes);                // each time a line is decoded
//     std::string error;  gfx::savePng("fax.png", fax.picture(), error);
class RasterView : public FramedView<RasterView> {
public:
    explicit RasterView(const std::string& title = std::string(), Border border = Border::Rounded);

    std::string placeholder;  // shown dimmed while empty (default "waiting for a picture...")
    size_t maxPixels;         // most pixels kept (default 1 << 24); width x rows never exceeds it
    Filter filter;            // scaling filter (default Filter::Box: smooth reduction)
    PixelMode mode;           // how pixels become cells (default HalfBlocks; any PixelMode)
    DotOptions dots;          // for PixelMode::Dots

    RasterView& setPlaceholder(const std::string& s) { placeholder = s; return *this; }
    RasterView& setFilter(Filter f) { filter = f; return *this; }
    RasterView& setMode(PixelMode m) { mode = m; return *this; }

    // Starts a new, empty picture `width` pixels wide; `height` > 0 when the
    // final height is known (the whole picture is then drawn to scale).
    RasterView& beginPicture(int width, int height = 0);
    // Sets row `row` (0 = top) from RGB bytes (3 per pixel).  Without
    // beginPicture() the first row sets the width.
    RasterView& setRow(int row, const std::vector<std::uint8_t>& rgbBytes);
    // Sets row `row` from pixels.
    RasterView& setRow(int row, const std::vector<Rgb>& pixels);
    // Adds the next row (after the last one set); returns its index.
    int addRow(const std::vector<std::uint8_t>& rgbBytes);
    int addRow(const std::vector<Rgb>& pixels);
    // Shows a finished picture at once (as if all rows arrived, height known).
    RasterView& setPicture(const Image& image);
    // Removes the picture (the placeholder shows again).
    void clear();

    // What has arrived, as an Image (pictureWidth() x rowCount()).
    Image picture() const;
    int pictureWidth() const { return width_; }
    // Rows received so far (the highest row set + 1).
    int rowCount() const { return width_ > 0 ? static_cast<int>(pixels_.size() / static_cast<size_t>(width_)) : 0; }
    // The final height given to beginPicture() (0 = unknown).
    int expectedHeight() const { return expected_; }
    bool empty() const { return rowCount() == 0; }

    // The picture's size in cells at availableWidth (plus the frame);
    // 0 x 0 when empty.
    Extent preferredSize(int availableWidth, int availableHeight) const;
    void draw(Painter& p, const Theme& t, bool focused);
    bool handle(const Event& e);

private:
    Rgb* rowPixels(int row);  // grows the picture to `row`
    int width_, expected_;
    std::vector<Rgb> pixels_;  // rowCount() rows of width_ pixels
};

// ----------------------------------------------------------- ScrollView --

// A window on content taller than the space: either a child widget given
// a virtual height (contentHeight rows; drawn through a painter shifted by
// the scroll position, so it draws as if it had all that height), or a
// function that draws one line at a time (lineCount lines).  Wheel, Up /
// Down / PgUp / PgDn / Home / End while focused, and the scroll bar scroll
// it.  Keys go to the child first; mouse events inside reach the child in
// its own (scrolled) coordinates.
//
//     gfx::ui::ScrollView sv("Settings");
//     sv.setContent(form, 60);                  // form is 60 rows tall
//     // or: lines drawn on demand
//     sv.setLines(1000, [](gfx::ui::Painter& p, int line, const gfx::Theme& t) {
//         p.text(0, 0, "line " + std::to_string(line), t.text);
//     });
//
// The child must not also be added to the App or a layout: the ScrollView
// draws it and sets its bounds (the full virtual rectangle, partly off the
// view).
class ScrollView : public FramedView<ScrollView> {
public:
    explicit ScrollView(const std::string& title = std::string(), Border border = Border::Rounded);

    Widget* content;      // the child (not owned), or null
    int contentHeight;    // the child's height in rows; 0 = its preferredSize() height at the view's width
    // Draws line `line` (0-based) into `p`, a painter one row high and as
    // wide as the view.  Used when there is no child.
    std::function<void(Painter& p, int line, const Theme& t)> drawLine;
    int lineCount;        // lines drawLine can draw
    bool scrollBar;       // show a scroll bar when the content is taller (default true)
    int wheelStep;        // rows per wheel notch (default 3)

    ScrollView& setContent(Widget& child, int height = 0) { content = &child; contentHeight = height; return *this; }
    ScrollView& setLines(int count, std::function<void(Painter&, int, const Theme&)> f) {
        content = 0;
        lineCount = count;
        drawLine = f;
        return *this;
    }
    ScrollView& setScrollBar(bool on = true) { scrollBar = on; return *this; }

    // Rows of content (the child's height or lineCount).
    int totalRows() const;
    // Rows the view shows (from the bounds).
    int visibleRows() const;
    int scrollTop() const { return top_; }
    // First content row shown, clamped to the content.
    void scrollTo(int row);
    void scrollBy(int rows) { scrollTo(top_ + rows); }
    // Scrolls the least needed to show content rows y .. y + height - 1.
    void ensureVisible(int y, int height = 1);

    // The content's height plus the frame (at most availableHeight when
    // > 0); width: the child's preferred width plus the frame.
    Extent preferredSize(int availableWidth, int availableHeight) const;
    bool focusable() const { return enabled; }
    void draw(Painter& p, const Theme& t, bool focused);
    bool handle(const Event& e);

private:
    int textWidth() const;  // content width (scroll bar excluded)
    int top_;
    bool dragging_;   // the scroll bar is being dragged
    bool childDrag_;  // a press went to the child: its drags follow
};

// ----------------------------------------------------------- LevelMeter --

// Several level meters stacked, one row per channel (L / R audio, the
// channels of a multi-channel signal), with a shared range, colour zones,
// peak hold that falls back slowly, a label left and a value text right
// of each bar, and an optional scale row below.  Values are in any unit,
// by default dB from -60 to 0 (warn from -12, bad from -3).
//
//     gfx::ui::LevelMeter vu;
//     vu.setChannels({"L", "R"});
//     vu.set(0, -6.0, "-6 dB");                // every audio block
//     vu.set(1, -9.5, "-9.5 dB");
class LevelMeter : public Widget {
public:
    struct Channel {
        std::string label;      // left of the bar ("L")
        double value;           // current level
        double peak;            // peak hold marker (NaN = none)
        std::string valueText;  // right of the bar ("-6 dB"), empty = none
    };
    LevelMeter();

    std::vector<Channel> channels;  // one row each, top to bottom
    double min, max;                // value range of the bars (default -60 .. 0)
    double warnAt, badAt;           // zone starts (values); NaN = no zone (default -12, -3)
    bool segmented;                 // ▮▮▮ segments (default true) or a smooth bar
    bool peakHold;                  // keep and draw peak markers (default true)
    double peakDecay;               // how far a peak falls per set() call, in value units (default 0.5)
    // Scale marks drawn on a row below the bars (empty = no scale row).
    std::vector<std::pair<double, std::string> > scale;
    int labelWidth;                 // columns for the labels (0 = the widest label)
    int valueWidth;                 // columns for the value texts (0 = the widest text)

    // Replaces the channels (labels; values start at min, no peaks).
    LevelMeter& setChannels(const std::vector<std::string>& labels);
    LevelMeter& setRange(double lo, double hi) { min = lo; max = hi; return *this; }
    LevelMeter& setZones(double warn, double bad) { warnAt = warn; badAt = bad; return *this; }
    LevelMeter& setSegmented(bool on = true) { segmented = on; return *this; }
    LevelMeter& setPeakHold(bool on = true, double decay = 0.5) { peakHold = on; peakDecay = decay; return *this; }
    LevelMeter& setScale(const std::vector<std::pair<double, std::string> >& marks) { scale = marks; return *this; }
    // Scale marks every `step` from min to max, labelled with the number.
    LevelMeter& setScaleEvery(double step);

    // Sets channel `index`'s level and value text (the channel is added if
    // index is past the end); updates its peak.
    LevelMeter& set(size_t index, double value, const std::string& text);
    // Sets the level, keeping the value text.
    LevelMeter& set(size_t index, double value);
    // Forgets the peaks.
    void resetPeaks();

    // One row per channel (+1 with a scale); width: no preference.
    Extent preferredSize(int availableWidth, int availableHeight) const;
    void draw(Painter& p, const Theme& t, bool focused);
};

}  // namespace ui
}  // namespace gfx

#endif
