// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   src/views.cpp
//
//  What this file does
//  -------------------
//  Implementation of views.h: the shared frame (FrameBase), TextView,
//  StripView, RasterView, ScrollView and LevelMeter.
//
//      gfx::ui::TextView log("Log");
//      log.append("[good]connected[/]\n");     // drawn by the App each frame
//
//  How it fits in
//  --------------
//  The views keep their data (text, columns, picture rows) and turn it
//  into cells in draw(): TextView wraps with wrapRich() (richtext.h) and
//  caches the rows until the text or the width changes; StripView and
//  RasterView build a small gfx::Image of what is visible and draw it with
//  Painter::image (half blocks).  The scroll bar code is shared below.
//
//  Contributing
//  ------------
//  * Mouse coordinates in handle() are widget-local (the App subtracts
//    bounds.x / bounds.y).
//  * Scroll positions are clamped in draw(), where the real size is known;
//    scroll methods called between frames clamp with the last known size.
//  * Data reaching these views may come from a decoder fed by the air:
//    keep memory bounded (TextView maxBytes, StripView maxColumns,
//    RasterView maxPixels) and per-frame work bounded by the cells shown.
// ============================================================================
#include "graphicx/views.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>

namespace gfx {
namespace ui {

using terminal::EventType;
using terminal::MouseAction;
using terminal::MouseButton;

namespace {

bool isLeftPress(const Event& e) {
    return e.type == EventType::Mouse && e.action == MouseAction::Press && e.button == MouseButton::Left;
}

// +1 wheel up, -1 wheel down, 0 not the wheel.
int wheelDirection(const Event& e) {
    if (e.type != EventType::Mouse) return 0;
    if (e.button == MouseButton::WheelUp) return 1;
    if (e.button == MouseButton::WheelDown) return -1;
    return 0;
}

int clampInt(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

// A vertical scroll bar at column x, rows y .. y + height - 1, for `total`
// rows of which `view` are shown from `top`.
void drawScrollBar(Painter& p, int x, int y, int height, int top, int total, int view, const Theme& t, bool focused) {
    if (height <= 0 || total <= view) return;
    int thumb = std::max(1, height * view / std::max(1, total));
    int pos = (height - thumb) * top / std::max(1, total - view);
    for (int i = 0; i < height; ++i) {
        bool on = i >= pos && i < pos + thumb;
        p.put(x, y + i, on ? 0x2588 : 0x2502, on ? (focused ? t.focus : t.accent) : t.border);  // █ │
    }
}

// The first row to show when the scroll bar is clicked at row `at`
// (0 .. height - 1).
int scrollBarTop(int at, int height, int total, int view) {
    if (height <= 1) return 0;
    return clampInt(at, 0, height - 1) * std::max(0, total - view) / (height - 1);
}

double nan() { return std::numeric_limits<double>::quiet_NaN(); }

}  // namespace

// --------------------------------------------------------------- FrameBase --

FrameBase::FrameBase(const std::string& t, Border b) : title(t), border(b), filled(true), padding(-1) {}

Rect FrameBase::contentRectFor(int width, int height) const {
    Rect r = rect(0, 0, width, height);
    if (border != Border::None) {
        r = inset(r, 1);
    } else if (!title.empty()) {
        r.y += 1;
        r.height -= 1;
    }
    int pad = padding < 0 ? (border != Border::None ? 1 : 0) : padding;
    r.x += pad;
    r.width -= 2 * pad;
    r.width = std::max(0, r.width);
    r.height = std::max(0, r.height);
    return r;
}

Rect FrameBase::contentRect() const { return contentRectFor(bounds.width, bounds.height); }

Extent FrameBase::frameSize() const {
    const int big = 1000;
    Rect r = contentRectFor(big, big);
    return extent(big - r.width, big - r.height);
}

Rect FrameBase::drawFrame(Painter& p, const Theme& t, bool focused) const {
    if (filled) p.fill(t.panel);
    if (border != Border::None) {
        p.box(p.bounds(), focused && focusable() ? t.focus : t.border, border);
        if (!title.empty() && p.width() > 4) p.text(rect(2, 0, p.width() - 4, 1), " " + title + " ", t.accent, Align::Left, Bold);
    } else if (!title.empty()) {
        p.text(rect(0, 0, p.width(), 1), title, t.accent, Align::Left, Bold);
    }
    return contentRectFor(p.width(), p.height());
}

bool FrameBase::handleTitleClick(const Event& e) {
    if (!onTitleClick || !isLeftPress(e) || e.y != 0) return false;
    if (border == Border::None && title.empty()) return false;
    onTitleClick();
    return true;
}

// ---------------------------------------------------------------- TextView --

namespace {

// The first `cut` bytes of the text were dropped: the colour runs follow.
template <class Run>
void dropFront(std::vector<Run>& runs, size_t cut) {
    size_t keep = 0;
    for (size_t i = 0; i < runs.size(); ++i) {
        if (runs[i].end <= cut) continue;
        Run r = runs[i];
        r.begin = r.begin > cut ? r.begin - cut : 0;
        r.end -= cut;
        runs[keep++] = r;
    }
    runs.resize(keep);
}

}  // namespace

TextView::TextView(const std::string& t, Border b)
    : FramedView<TextView>(t, b),
      markup(true),
      wrap(true),
      scrollBar(true),
      maxBytes(16384),
      maxLines(0),
      maxPreferredRows(20),
      useColor(false),
      color(rgb(255, 255, 255)),
      wrapWidth_(-1),
      dirty_(true),
      follow_(true),
      top_(0),
      view_(0),
      dragging_(false) {}

TextView& TextView::append(const std::string& s) {
    if (s.empty()) return *this;
    text_ += s;
    trim();
    dirty_ = true;
    return *this;
}

TextView& TextView::append(const std::string& s, Rgb color) {
    if (s.empty()) return *this;
    ColorRun r = {text_.size(), text_.size() + s.size(), color};
    text_ += s;
    colors_.push_back(r);
    trim();
    dirty_ = true;
    return *this;
}

TextView& TextView::setText(const std::string& s) {
    text_ = s;
    colors_.clear();
    trim();
    dirty_ = true;
    follow();
    return *this;
}

void TextView::clear() {
    text_.clear();
    colors_.clear();
    rows_.clear();
    dirty_ = true;
    follow_ = true;
    top_ = 0;
}

void TextView::trim() {
    dirty_ = true;
    if (maxLines > 0) {
        size_t lines = static_cast<size_t>(std::count(text_.begin(), text_.end(), '\n'));
        if (!text_.empty() && text_[text_.size() - 1] != '\n') ++lines;
        if (lines > maxLines) {
            size_t drop = lines - maxLines, cut = 0;
            for (size_t i = 0; i < drop; ++i) {
                size_t nl = text_.find('\n', cut);
                if (nl == std::string::npos) break;
                cut = nl + 1;
            }
            text_.erase(0, cut);
            dropFront(colors_, cut);
        }
    }
    if (maxBytes > 0 && text_.size() > maxBytes) {
        size_t cut = text_.size() - maxBytes;
        size_t nl = text_.find('\n', cut);
        if (nl != std::string::npos && nl - cut <= maxBytes / 4) {
            cut = nl + 1;  // drop whole lines when a line break is near
        } else {
            while (cut < text_.size() && (static_cast<unsigned char>(text_[cut]) & 0xC0) == 0x80) ++cut;  // UTF-8 boundary
            // Never split an escaped "[[" (it would become a live tag): if an
            // odd run of '[' ends at the cut, take one more.
            size_t run = 0;
            while (run < cut && text_[cut - 1 - run] == '[') ++run;
            if (run % 2 == 1 && cut < text_.size() && text_[cut] == '[') ++cut;
        }
        text_.erase(0, cut);
        dropFront(colors_, cut);
    }
}

// The text as spans: coloured runs as they are (never parsed), the rest
// parsed as markup when `markup` is on.  (A tag left open before a coloured
// run does not continue after it.)
std::vector<RichSpan> TextView::spans() const {
    std::vector<RichSpan> out;
    const bool rich = markup;
    auto plain = [&out, rich](const std::string& piece) {
        if (piece.empty()) return;
        if (rich) {
            std::vector<RichSpan> p = parseRich(piece);
            out.insert(out.end(), p.begin(), p.end());
            return;
        }
        RichSpan s;
        s.text = piece;
        s.style = richStyle();
        out.push_back(s);
    };
    size_t at = 0;
    for (size_t i = 0; i < colors_.size(); ++i) {
        const ColorRun& r = colors_[i];
        if (r.begin > at) plain(text_.substr(at, r.begin - at));
        RichSpan s;
        s.text = text_.substr(r.begin, r.end - r.begin);
        s.style = richStyle(r.color);
        out.push_back(s);
        at = r.end;
    }
    if (at < text_.size()) plain(text_.substr(at));
    return out;
}

void TextView::rewrap(int width) {
    std::vector<RichSpan> spans = this->spans();
    rows_ = text_.empty() ? std::vector<RichLine>() : (wrap ? wrapRich(spans, std::max(1, width)) : splitRichLines(spans));
    // Text ending with '\n': no empty row for the line still to come.
    if (!rows_.empty() && richColumns(rows_.back()) == 0 && text_[text_.size() - 1] == '\n') rows_.pop_back();
    wrapWidth_ = width;
    dirty_ = false;
}

void TextView::follow() {
    follow_ = true;
    top_ = std::max(0, rowCount() - view_);
}

void TextView::scrollTo(int row) {
    if (dirty_ && wrapWidth_ > 0) rewrap(wrapWidth_);
    int maxTop = std::max(0, rowCount() - view_);
    top_ = clampInt(row, 0, maxTop);
    follow_ = top_ >= maxTop;
}

void TextView::scrollBy(int rows) {
    if (dirty_ && wrapWidth_ > 0) rewrap(wrapWidth_);
    int base = follow_ ? std::max(0, rowCount() - view_) : top_;
    scrollTo(base + rows);
}

Extent TextView::preferredSize(int availableWidth, int availableHeight) const {
    Extent fs = frameSize();
    std::vector<RichSpan> spans = this->spans();
    std::vector<RichLine> lines = splitRichLines(spans);
    int widest = 0;
    for (size_t i = 0; i < lines.size(); ++i) widest = std::max(widest, richColumns(lines[i]));
    int width = widest + fs.width;
    if (availableWidth > 0) width = std::min(width, availableWidth);
    int count = static_cast<int>(lines.size());
    if (wrap && availableWidth > 0) count = static_cast<int>(wrapRich(spans, std::max(1, availableWidth - fs.width)).size());
    if (!text_.empty() && text_[text_.size() - 1] == '\n') --count;
    if (text_.empty()) count = 1;
    int height = std::max(1, std::min(count, maxPreferredRows)) + fs.height;
    if (availableHeight > 0) height = std::min(height, availableHeight);
    return extent(width, height);
}

void TextView::draw(Painter& p, const Theme& t, bool focused) {
    Rect c = drawFrame(p, t, focused);
    if (c.empty()) return;
    // The scroll bar goes in the right padding column when there is one,
    // else it takes the content's last column.
    int pad = padding < 0 ? (border != Border::None ? 1 : 0) : padding;
    int width = c.width;
    if (dirty_ || wrapWidth_ != width) rewrap(width);
    bool bar = scrollBar && rowCount() > c.height;
    if (bar && pad == 0 && width > 1) {
        width = c.width - 1;
        if (wrapWidth_ != width) rewrap(width);
    }
    view_ = c.height;
    int n = rowCount();
    int maxTop = std::max(0, n - view_);
    if (follow_) top_ = maxTop;
    top_ = clampInt(top_, 0, maxTop);
    if (top_ >= maxTop) follow_ = true;

    Rgb base = !enabled ? t.dim : (useColor ? color : t.text);
    if (n == 0) {
        if (!placeholder.empty()) p.text(rect(c.x, c.y, c.width, 1), placeholder, t.dim, Align::Left);
        return;
    }
    Painter tp = p.sub(rect(c.x, c.y, width, c.height));
    for (int i = 0; i < view_ && top_ + i < n; ++i) drawRichLine(tp, 0, i, rows_[static_cast<size_t>(top_ + i)], t, base);
    if (bar) drawScrollBar(p, pad > 0 ? c.right() : c.right() - 1, c.y, c.height, top_, n, view_, t, focused);
}

bool TextView::handle(const Event& e) {
    if (handleTitleClick(e)) return true;
    Rect c = contentRect();
    int pad = padding < 0 ? (border != Border::None ? 1 : 0) : padding;
    int barX = pad > 0 ? c.right() : c.right() - 1;
    if (e.type == EventType::Mouse) {
        int dir = wheelDirection(e);
        if (dir != 0) {
            scrollBy(-dir * 3);
            return true;
        }
        bool onBar = scrollBar && e.x == barX && e.y >= c.y && e.y < c.bottom() && rowCount() > view_;
        if (isLeftPress(e) && onBar) dragging_ = true;
        if (dragging_ && (e.action == MouseAction::Press || e.action == MouseAction::Drag))
            scrollTo(scrollBarTop(e.y - c.y, c.height, rowCount(), view_));
        if (e.action == MouseAction::Release) dragging_ = false;
        return true;
    }
    if (e.type != EventType::Key || e.ctrl || e.alt) return false;
    int page = std::max(1, view_ - 1);
    if (e.key == terminal::KeyUp) scrollBy(-1);
    else if (e.key == terminal::KeyDown) scrollBy(1);
    else if (e.key == terminal::KeyPageUp) scrollBy(-page);
    else if (e.key == terminal::KeyPageDown) scrollBy(page);
    else if (e.key == terminal::KeyHome) scrollTo(0);
    else if (e.key == terminal::KeyEnd) follow();
    else return false;
    return true;
}

// --------------------------------------------------------------- StripView --

StripView::StripView(const std::string& t, Border b)
    : FramedView<StripView>(t, b), maxColumns(2000), rows(0), useColormap(false), map(Colormap::Grey) {}

void StripView::trim() {
    while (columns_.size() > maxColumns) columns_.pop_front();
}

StripView& StripView::pushColumn(const std::vector<float>& values) {
    columns_.push_back(values);
    trim();
    return *this;
}

StripView& StripView::pushColumns(const std::vector<std::vector<float> >& cols) {
    for (size_t i = 0; i < cols.size(); ++i) columns_.push_back(cols[i]);
    trim();
    return *this;
}

int StripView::columnHeight() const {
    size_t h = 0;
    for (size_t i = 0; i < columns_.size(); ++i) h = std::max(h, columns_[i].size());
    return static_cast<int>(h);
}

Extent StripView::preferredSize(int, int availableHeight) const {
    Extent fs = frameSize();
    if (rows < 0) return extent(0, 0);
    int cells = rows > 0 ? rows : (columnHeight() + 1) / 2;
    if (cells <= 0) cells = 1;
    int h = cells + fs.height;
    if (availableHeight > 0) h = std::min(h, availableHeight);
    return extent(0, h);
}

void StripView::draw(Painter& p, const Theme& t, bool focused) {
    Rect c = drawFrame(p, t, focused);
    if (c.empty()) return;
    int n = std::min(static_cast<int>(columns_.size()), c.width);
    int h = columnHeight();
    if (n <= 0 || h <= 0) return;
    int cells = rows < 0 ? c.height : (rows > 0 ? rows : (h + 1) / 2);
    cells = std::min(cells, c.height);
    if (cells <= 0) return;
    // At most 16 picture rows per pixel shown: a column with millions of
    // values is averaged down instead of becoming a huge picture each frame.
    const int ih = std::min(h, cells * 2 * 16);
    Image img(n, ih, t.panel);
    size_t first = columns_.size() - static_cast<size_t>(n);
    for (int x = 0; x < n; ++x) {
        const std::vector<float>& col = columns_[first + static_cast<size_t>(x)];
        for (int y = 0; y < ih; ++y) {
            // Source values [y0, y1) for picture row y (one each when ih == h).
            const size_t y0 = static_cast<size_t>(static_cast<long long>(y) * h / ih);
            const size_t y1 = std::min(col.size(), std::max(y0 + 1, static_cast<size_t>(static_cast<long long>(y + 1) * h / ih)));
            if (y0 >= col.size()) break;
            double sum = 0;
            for (size_t k = y0; k < y1; ++k) {
                double v = col[k];
                sum += v > 0 ? (v < 1 ? v : 1) : 0;  // also turns NaN into 0
            }
            const double v = sum / static_cast<double>(y1 - y0);
            img.set(x, y, useColormap ? colormap(map, v) : lerp(t.panel, t.text, v));
        }
    }
    Painter area = p.sub(rect(c.right() - n, c.y, n, cells));
    area.image(area.bounds(), img, PixelMode::HalfBlocks, Filter::Box);
}

bool StripView::handle(const Event& e) { return handleTitleClick(e); }

// -------------------------------------------------------------- RasterView --

RasterView::RasterView(const std::string& t, Border b)
    : FramedView<RasterView>(t, b),
      placeholder("waiting for a picture..."),
      maxPixels(static_cast<size_t>(1) << 24),
      filter(Filter::Box),
      mode(PixelMode::HalfBlocks),
      width_(0),
      expected_(0) {}

RasterView& RasterView::beginPicture(int width, int height) {
    const size_t cap = std::max<size_t>(1, maxPixels);
    width_ = static_cast<int>(std::min<size_t>(static_cast<size_t>(std::max(0, width)), std::min<size_t>(cap, 1 << 30)));
    // A height announced by a decoder header may be anything: at most what
    // maxPixels allows at this width.
    expected_ = width_ > 0 ? static_cast<int>(std::min<size_t>(static_cast<size_t>(std::max(0, height)), cap / static_cast<size_t>(width_)))
                           : std::max(0, std::min(height, 1 << 30));
    pixels_.clear();
    return *this;
}

void RasterView::clear() {
    width_ = 0;
    expected_ = 0;
    pixels_.clear();
}

Rgb* RasterView::rowPixels(int row) {
    if (row < 0 || width_ <= 0) return 0;
    const size_t need = (static_cast<size_t>(row) + 1) * static_cast<size_t>(width_);
    if (need > std::max<size_t>(1, maxPixels)) return 0;  // past the memory limit
    if (pixels_.size() < need) pixels_.resize(need, rgb(0, 0, 0));
    return &pixels_[static_cast<size_t>(row) * static_cast<size_t>(width_)];
}

namespace {

// A first row's width, limited like beginPicture's.
int widthFor(size_t pixels, size_t maxPixels) {
    return static_cast<int>(std::min(pixels, std::min<size_t>(std::max<size_t>(1, maxPixels), 1 << 30)));
}

}  // namespace

RasterView& RasterView::setRow(int row, const std::vector<std::uint8_t>& bytes) {
    if (width_ <= 0 && pixels_.empty()) width_ = widthFor(bytes.size() / 3, maxPixels);
    if (row < 0 || width_ <= 0) return *this;
    Rgb* px = rowPixels(row);
    if (!px) return *this;
    for (int x = 0; x < width_; ++x) {
        size_t i = static_cast<size_t>(x) * 3;
        px[x] = i + 2 < bytes.size() ? rgb(bytes[i], bytes[i + 1], bytes[i + 2]) : rgb(0, 0, 0);
    }
    return *this;
}

RasterView& RasterView::setRow(int row, const std::vector<Rgb>& pixels) {
    if (width_ <= 0 && pixels_.empty()) width_ = widthFor(pixels.size(), maxPixels);
    if (row < 0 || width_ <= 0) return *this;
    Rgb* px = rowPixels(row);
    if (!px) return *this;
    for (int x = 0; x < width_; ++x) px[x] = static_cast<size_t>(x) < pixels.size() ? pixels[static_cast<size_t>(x)] : rgb(0, 0, 0);
    return *this;
}

namespace {

// Unknown height and full: drop the oldest quarter of the rows (cheaper than
// one row at a time), so a stream that never ends keeps scrolling.
void makeRoom(std::vector<Rgb>& pixels, int width, int expected, size_t maxPixels) {
    if (expected > 0 || width <= 0) return;
    const size_t w = static_cast<size_t>(width);
    if (pixels.size() + w <= std::max<size_t>(1, maxPixels)) return;
    const size_t rows = pixels.size() / w;
    const size_t drop = std::max<size_t>(1, rows / 4);
    pixels.erase(pixels.begin(), pixels.begin() + static_cast<long>(std::min(rows, drop) * w));
}

}  // namespace

int RasterView::addRow(const std::vector<std::uint8_t>& bytes) {
    if (width_ <= 0 && pixels_.empty()) width_ = widthFor(bytes.size() / 3, maxPixels);
    makeRoom(pixels_, width_, expected_, maxPixels);
    int row = rowCount();
    setRow(row, bytes);
    return rowCount() > row ? row : -1;
}

int RasterView::addRow(const std::vector<Rgb>& pixels) {
    if (width_ <= 0 && pixels_.empty()) width_ = widthFor(pixels.size(), maxPixels);
    makeRoom(pixels_, width_, expected_, maxPixels);
    int row = rowCount();
    setRow(row, pixels);
    return rowCount() > row ? row : -1;
}

RasterView& RasterView::setPicture(const Image& image) {
    beginPicture(image.width(), image.height());
    for (int y = 0; y < image.height(); ++y) {
        Rgb* px = rowPixels(y);
        if (!px) break;  // beyond maxPixels
        for (int x = 0; x < width_ && x < image.width(); ++x) px[x] = image.get(x, y);
    }
    return *this;
}

Image RasterView::picture() const {
    int h = rowCount();
    Image img(width_, h);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < width_; ++x) img.set(x, y, pixels_[static_cast<size_t>(y) * static_cast<size_t>(width_) + static_cast<size_t>(x)]);
    return img;
}

Extent RasterView::preferredSize(int availableWidth, int availableHeight) const {
    if (empty()) return extent(0, 0);
    Extent fs = frameSize();
    int ph = expected_ > 0 ? std::max(expected_, rowCount()) : rowCount();
    int w = availableWidth > 0 ? std::max(1, std::min(width_, availableWidth - fs.width)) : width_;
    int h = std::max(1, static_cast<int>(std::ceil(static_cast<double>(ph) * w / width_ / 2)));
    Extent e = extent(w + fs.width, h + fs.height);
    if (availableHeight > 0) e.height = std::min(e.height, availableHeight);
    return e;
}

void RasterView::draw(Painter& p, const Theme& t, bool focused) {
    Rect c = drawFrame(p, t, focused);
    if (c.empty()) return;
    int have = rowCount();
    if (have == 0 || width_ <= 0) {
        p.text(rect(c.x, c.y, c.width, 1), placeholder, t.dim, Align::Left);
        return;
    }
    if (expected_ > 0) {
        // Known height: the whole picture to scale, rows to come in the
        // panel colour, centred across.
        int ph = std::max(expected_, have);
        double fit = std::min(static_cast<double>(c.width) / width_, c.height * 2.0 / ph);
        int w = clampInt(static_cast<int>(width_ * fit + 0.5), 1, c.width);
        int h = clampInt(static_cast<int>(ph * fit / 2 + 0.5), 1, c.height);
        Image img(width_, ph, t.panel);
        for (int y = 0; y < have; ++y)
            for (int x = 0; x < width_; ++x) img.set(x, y, pixels_[static_cast<size_t>(y) * static_cast<size_t>(width_) + static_cast<size_t>(x)]);
        Painter area = p.sub(rect(c.x + (c.width - w) / 2, c.y, w, h));
        area.image(area.bounds(), img, mode, filter, dots);
        return;
    }
    // Unknown height: fill the width, the newest rows that fit.
    double scale = static_cast<double>(c.width) / width_;  // cells per pixel across
    int show = std::min(have, std::max(1, static_cast<int>(c.height * 2 / scale)));
    int h = clampInt(static_cast<int>(show * scale / 2 + 0.5), 1, c.height);
    Image img(width_, show);
    for (int y = 0; y < show; ++y) {
        size_t src = static_cast<size_t>(have - show + y) * static_cast<size_t>(width_);
        for (int x = 0; x < width_; ++x) img.set(x, y, pixels_[src + static_cast<size_t>(x)]);
    }
    Painter area = p.sub(rect(c.x, c.y, c.width, h));
    area.image(area.bounds(), img, mode, filter, dots);
}

bool RasterView::handle(const Event& e) { return handleTitleClick(e); }

// -------------------------------------------------------------- ScrollView --

ScrollView::ScrollView(const std::string& t, Border b)
    : FramedView<ScrollView>(t, b),
      content(0),
      contentHeight(0),
      lineCount(0),
      scrollBar(true),
      wheelStep(3),
      top_(0),
      dragging_(false),
      childDrag_(false) {}

int ScrollView::totalRows() const {
    if (content) return contentHeight > 0 ? contentHeight : std::max(0, content->preferredSize(contentRect().width, 0).height);
    return drawLine ? std::max(0, lineCount) : 0;
}

int ScrollView::visibleRows() const { return contentRect().height; }

int ScrollView::textWidth() const {
    Rect c = contentRect();
    int pad = padding < 0 ? (border != Border::None ? 1 : 0) : padding;
    if (pad == 0 && scrollBar && totalRows() > c.height && c.width > 1) return c.width - 1;
    return c.width;
}

void ScrollView::scrollTo(int row) { top_ = clampInt(row, 0, std::max(0, totalRows() - visibleRows())); }

void ScrollView::ensureVisible(int y, int height) {
    int view = visibleRows();
    height = std::max(1, height);
    if (y < top_) scrollTo(y);
    else if (y + height > top_ + view) scrollTo(std::min(y, y + height - view));
}

Extent ScrollView::preferredSize(int availableWidth, int availableHeight) const {
    Extent fs = frameSize();
    int w = 0, h = 0;
    if (content) {
        Extent ce = content->preferredSize(availableWidth > 0 ? availableWidth - fs.width : 0, 0);
        w = ce.width > 0 ? ce.width + fs.width : 0;
        h = contentHeight > 0 ? contentHeight : ce.height;
    } else {
        h = drawLine ? lineCount : 0;
    }
    h += fs.height;
    if (availableHeight > 0) h = std::min(h, availableHeight);
    if (availableWidth > 0) w = std::min(w, availableWidth);
    return extent(w, h);
}

void ScrollView::draw(Painter& p, const Theme& t, bool focused) {
    if (content && app() && content->app() != app()) app()->adopt(*content);  // focus, popups, cursor
    Rect c = drawFrame(p, t, focused);
    if (c.empty()) return;
    int total = totalRows();
    top_ = clampInt(top_, 0, std::max(0, total - c.height));
    int tw = textWidth();
    if (content) {
        Painter view = p.sub(rect(c.x, c.y, tw, c.height));
        Painter cp = view.sub(rect(0, -top_, tw, total));
        content->bounds = rect(bounds.x + c.x, bounds.y + c.y - top_, tw, total);
        content->draw(cp, t, focused);
    } else if (drawLine) {
        for (int i = 0; i < c.height && top_ + i < total; ++i) {
            Painter lp = p.sub(rect(c.x, c.y + i, tw, 1));
            drawLine(lp, top_ + i, t);
        }
    }
    if (scrollBar && total > c.height) {
        int pad = padding < 0 ? (border != Border::None ? 1 : 0) : padding;
        drawScrollBar(p, pad > 0 ? c.right() : c.right() - 1, c.y, c.height, top_, total, c.height, t, focused);
    }
}

bool ScrollView::handle(const Event& e) {
    if (content && app() && content->app() != app()) app()->adopt(*content);
    if (handleTitleClick(e)) return true;
    Rect c = contentRect();
    int total = totalRows();
    if (e.type == EventType::Mouse) {
        int dir = wheelDirection(e);
        if (dir != 0) {
            scrollBy(-dir * std::max(1, wheelStep));
            return true;
        }
        int pad = padding < 0 ? (border != Border::None ? 1 : 0) : padding;
        int barX = pad > 0 ? c.right() : c.right() - 1;
        bool onBar = scrollBar && total > c.height && e.x == barX && e.y >= c.y && e.y < c.bottom();
        if (isLeftPress(e) && onBar) dragging_ = true;
        if (dragging_) {
            if (e.action == MouseAction::Press || e.action == MouseAction::Drag) scrollTo(scrollBarTop(e.y - c.y, c.height, total, c.height));
            if (e.action == MouseAction::Release) dragging_ = false;
            return true;
        }
        bool inside = e.x >= c.x && e.x < c.x + textWidth() && e.y >= c.y && e.y < c.bottom();
        if (e.action == MouseAction::Press) childDrag_ = content && inside;
        if (content && (inside || childDrag_)) {
            Event local = e;
            local.x -= c.x;
            local.y = e.y - c.y + top_;
            if (e.action == MouseAction::Release) childDrag_ = false;
            content->handle(local);
        }
        return true;
    }
    if (e.type != EventType::Key) return false;
    if (content && content->enabled && content->handle(e)) return true;
    if (e.ctrl || e.alt) return false;
    int page = std::max(1, c.height - 1);
    if (e.key == terminal::KeyUp) scrollBy(-1);
    else if (e.key == terminal::KeyDown) scrollBy(1);
    else if (e.key == terminal::KeyPageUp) scrollBy(-page);
    else if (e.key == terminal::KeyPageDown) scrollBy(page);
    else if (e.key == terminal::KeyHome) scrollTo(0);
    else if (e.key == terminal::KeyEnd) scrollTo(total);
    else return false;
    return true;
}

// -------------------------------------------------------------- LevelMeter --

LevelMeter::LevelMeter()
    : min(-60), max(0), warnAt(-12), badAt(-3), segmented(true), peakHold(true), peakDecay(0.5), labelWidth(0), valueWidth(0) {}

LevelMeter& LevelMeter::setChannels(const std::vector<std::string>& labels) {
    channels.clear();
    for (size_t i = 0; i < labels.size(); ++i) {
        Channel ch = {labels[i], min, nan(), std::string()};
        channels.push_back(ch);
    }
    return *this;
}

LevelMeter& LevelMeter::setScaleEvery(double step) {
    scale.clear();
    if (!(step > 0) || !(max > min)) return *this;
    // At most 1000 marks: a tiny step (or one lost in rounding: v + step ==
    // v) must not loop forever or fill memory.
    if ((max - min) / step > 1000) return *this;
    for (double v = min; v <= max + step * 1e-6 && scale.size() <= 1000; v += step) {
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%g", std::fabs(v) < step * 1e-6 ? 0.0 : v);
        scale.push_back(std::make_pair(v, std::string(buf)));
    }
    return *this;
}

LevelMeter& LevelMeter::set(size_t index, double value) {
    while (channels.size() <= index) {
        Channel ch = {std::string(), min, nan(), std::string()};
        channels.push_back(ch);
    }
    Channel& ch = channels[index];
    ch.value = value;
    if (peakHold) {
        if (std::isnan(ch.peak) || value > ch.peak) ch.peak = value;
        else ch.peak = std::max(value, ch.peak - peakDecay);
    }
    return *this;
}

LevelMeter& LevelMeter::set(size_t index, double value, const std::string& text) {
    set(index, value);
    channels[index].valueText = text;
    return *this;
}

void LevelMeter::resetPeaks() {
    for (size_t i = 0; i < channels.size(); ++i) channels[i].peak = nan();
}

Extent LevelMeter::preferredSize(int, int) const {
    return extent(0, static_cast<int>(channels.size()) + (scale.empty() ? 0 : 1));
}

void LevelMeter::draw(Painter& p, const Theme& t, bool) {
    int lw = labelWidth, vw = valueWidth;
    for (size_t i = 0; i < channels.size(); ++i) {
        if (labelWidth <= 0) lw = std::max(lw, columns(channels[i].label));
        if (valueWidth <= 0) vw = std::max(vw, columns(channels[i].valueText));
    }
    int x = lw > 0 ? lw + 1 : 0;
    int w = p.width() - x - (vw > 0 ? vw + 1 : 0);
    if (w <= 0) return;
    double range = max - min;
    if (!(range > 0)) range = 1;
    Rgb empty = gfx::scale(t.panel, 1.6);
    Rgb labelColor = enabled ? t.dim : gfx::scale(t.dim, 0.7);
    int rows = std::min(static_cast<int>(channels.size()), p.height());
    for (int row = 0; row < rows; ++row) {
        const Channel& ch = channels[static_cast<size_t>(row)];
        if (lw > 0) p.text(rect(0, row, lw, 1), ch.label, labelColor, Align::Left, Bold);
        double f = (ch.value - min) / range;
        if (!(f > 0)) f = 0;
        f = std::min(1.0, f);
        for (int i = 0; i < w; ++i) {
            double cellValue = min + range * (i + 0.5) / w;
            Rgb c = t.good;
            if (!std::isnan(badAt) && cellValue >= badAt) c = t.bad;
            else if (!std::isnan(warnAt) && cellValue >= warnAt) c = t.warn;
            double fill = f * w - i;
            if (segmented) {
                p.put(x + i, row, fill >= 0.5 ? 0x25AE : 0x25AF, fill >= 0.5 ? c : empty);  // ▮ / ▯
            } else {
                int k = fill >= 1 ? 8 : (fill <= 0 ? 0 : static_cast<int>(fill * 8 + 0.5));
                p.put(x + i, row, k == 0 ? ' ' : (k == 8 ? 0x2588 : 0x2590 - static_cast<std::uint32_t>(k)), c, empty);
            }
        }
        if (peakHold && !std::isnan(ch.peak) && ch.peak > min) {
            double pf = (ch.peak - min) / range;
            int px = static_cast<int>(std::max(0.0, std::min(1.0, pf)) * w - 0.5);
            if (px >= 0 && px < w) p.put(x + px, row, 0x2503, t.text);  // ┃
        }
        if (vw > 0) p.text(rect(p.width() - vw, row, vw, 1), ch.valueText, t.accent, Align::Right, Bold);
    }
    if (!scale.empty() && rows < p.height()) {
        int y = rows;
        int used = -1;  // last column taken by a label: skip overlapping labels
        for (size_t i = 0; i < scale.size(); ++i) {
            double sf = (scale[i].first - min) / range;
            int sx = x + static_cast<int>(std::max(0.0, std::min(1.0, sf)) * (w - 1) + 0.5);
            int lwid = columns(scale[i].second);
            int lx = std::min(std::max(x, sx - lwid / 2), x + w - lwid);
            if (lx <= used) continue;
            p.text(lx, y, scale[i].second, t.dim);
            used = lx + lwid;
        }
    }
}

}  // namespace ui
}  // namespace gfx
