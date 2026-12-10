// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   src/layout.cpp
//
//  What this file does
//  -------------------
//  The layout tree (layout.h): sizes along an axis (fixed, percent, flex,
//  fit, with limits), collapse of hidden parts, stacks, overlays, grids,
//  framed panels and responsive choices.
//
//  How it fits in
//  --------------
//  apply() first clears the bounds of every widget in the subtree, then
//  places the ones on the branches that are shown, so anything not placed
//  ends with empty bounds (not drawn, not clickable).
//
//  Contributing
//  ------------
//  Keep apply() allocation-light: it runs every frame.  Sizes may be huge,
//  negative or NaN (computed from data): clamp them before converting to int
//  and add with 64 bits / Rect::addClamped (no overflow).
// ============================================================================
#include "graphicx/layout.h"

#include <algorithm>

namespace gfx {
namespace ui {

struct Layout::Node {
    Node(Kind k)
        : kind(k), widget(0), panel(0), splitter(0), gap(0), padTop(0), padRight(0), padBottom(0), padLeft(0), columns(1) {}
    Kind kind;
    gfx::ui::Widget* widget;  // Kind::Widget
    Panel* panel;             // Kind::Framed
    Splitter* splitter;       // Kind::Split (after its panes: drawn over them, first under the mouse)
    std::vector<Layout> children;
    std::vector<Size> sizes;
    std::vector<int> minWidths;  // Kind::Responsive (one per child; -1 = otherwise)
    int gap, padTop, padRight, padBottom, padLeft;
    int columns;  // Kind::Grid
    std::function<bool()> showIf;
    std::function<int()> page;
};

namespace {

const int kMaxSpacing = 1 << 16;  // gap / padding limit (cells)
const int kMaxGrid = 4096;        // grid columns limit

int toCells(double v) {
    if (!(v > 0)) return 0;  // also NaN
    return v >= 1e9 ? 1000000000 : static_cast<int>(v);
}

double shareOf(double v) { return v > 0 ? std::min(v, 1e9) : 0.0; }

Rect pad(const Rect& r, const Layout::Node& n) {
    return rect(Rect::addClamped(r.x, n.padLeft), Rect::addClamped(r.y, n.padTop), std::max(0, r.width - n.padLeft - n.padRight),
                std::max(0, r.height - n.padTop - n.padBottom));
}


// Lengths along an axis: fixed / percent / fit first (clamped), then the
// rest shared by flex weights; collapsed children get 0 and no gap.
std::vector<int> lengths(int total, const std::vector<Size>& sizes, const std::vector<int>& fitLen,
                         const std::vector<bool>& collapsed, int gap) {
    const size_t n = sizes.size();
    std::vector<int> len(n, 0);
    int shown = 0;
    for (size_t i = 0; i < n; ++i) shown += collapsed[i] ? 0 : 1;
    if (!shown) return len;
    const int avail = static_cast<int>(std::max(0LL, static_cast<long long>(total) - static_cast<long long>(gap) * (shown - 1)));
    long long used = 0;
    double flexSum = 0;
    for (size_t i = 0; i < n; ++i) {
        if (collapsed[i]) continue;
        const Size& s = sizes[i];
        int v = 0;
        if (s.kind == Size::Fixed) v = toCells(s.value);
        else if (s.kind == Size::Percent) v = toCells(avail * s.value / 100.0);
        else if (s.kind == Size::Fit) v = fitLen[i];
        else {
            flexSum += shareOf(s.value);
            continue;
        }
        if (s.min > 0) v = std::max(v, s.min);
        if (s.max > 0) v = std::min(v, s.max);
        len[i] = std::max(0, v);
        used += len[i];
    }
    // Too much: shrink from the end (the last parts give way first).
    for (size_t i = n; i-- > 0 && used > avail;) {
        if (collapsed[i] || sizes[i].kind == Size::Flex) continue;
        const int cut = static_cast<int>(std::min<long long>(len[i], used - avail));
        len[i] -= cut;
        used -= cut;
    }
    int left = static_cast<int>(std::max(0LL, avail - used));
    if (flexSum > 0 && left > 0) {
        // Share by weight, honouring each flex child's limits; what a
        // limited child cannot take goes to the others.
        std::vector<bool> fixedNow(n, false);
        for (int round = 0; round < 4 && left > 0; ++round) {
            double sum = 0;
            for (size_t i = 0; i < n; ++i)
                if (!collapsed[i] && sizes[i].kind == Size::Flex && !fixedNow[i]) sum += shareOf(sizes[i].value);
            if (sum <= 0) break;
            int given = 0;
            size_t last = n;
            std::vector<int> add(n, 0);
            for (size_t i = 0; i < n; ++i) {
                if (collapsed[i] || sizes[i].kind != Size::Flex || fixedNow[i]) continue;
                add[i] = static_cast<int>(left * shareOf(sizes[i].value) / sum);
                given += add[i];
                last = i;
            }
            if (last < n) add[last] += left - given;
            bool clamped = false;
            int spent = 0;
            for (size_t i = 0; i < n; ++i) {
                if (!add[i]) continue;
                int v = len[i] + add[i];
                if (sizes[i].max > 0 && v > sizes[i].max) {
                    v = sizes[i].max;
                    fixedNow[i] = true;
                    clamped = true;
                }
                spent += v - len[i];
                len[i] = v;
            }
            left -= spent;
            if (!clamped) break;
        }
    }
    // Flex minimums (may overflow: the end is cut, as above).
    for (size_t i = 0; i < n; ++i)
        if (!collapsed[i] && sizes[i].kind == Size::Flex && sizes[i].min > 0) len[i] = std::max(len[i], sizes[i].min);
    return len;
}

}  // namespace

Layout::Layout() : node_(new Node(Kind::Spacer)) {}

Layout::Layout(Kind k) : node_(new Node(k)) {}

Layout::Layout(Widget& w) : node_(new Node(Kind::Widget)) { node_->widget = &w; }

Layout& Layout::add(const Layout& child, Size size) {
    node_->children.push_back(child);
    node_->sizes.push_back(size);
    node_->minWidths.push_back(-1);
    return *this;
}

Layout& Layout::gap(int cells) {
    node_->gap = std::max(0, std::min(cells, kMaxSpacing));
    return *this;
}

Layout& Layout::padding(int cells) { return padding(cells, cells, cells, cells); }

Layout& Layout::padding(int top, int right, int bottom, int left) {
    node_->padTop = std::max(0, std::min(top, kMaxSpacing));
    node_->padRight = std::max(0, std::min(right, kMaxSpacing));
    node_->padBottom = std::max(0, std::min(bottom, kMaxSpacing));
    node_->padLeft = std::max(0, std::min(left, kMaxSpacing));
    return *this;
}

Layout& Layout::showIf(std::function<bool()> condition) {
    node_->showIf = condition;
    return *this;
}

Layout& Layout::page(std::function<int()> index) {
    node_->page = index;
    return *this;
}

Layout& Layout::when(int minWidth, const Layout& node) {
    node_->children.push_back(node);
    node_->sizes.push_back(flex());
    node_->minWidths.push_back(std::max(0, minWidth));
    return *this;
}

Layout& Layout::otherwise(const Layout& node) {
    node_->children.push_back(node);
    node_->sizes.push_back(flex());
    node_->minWidths.push_back(-1);
    return *this;
}

Layout::Kind Layout::kind() const { return node_->kind; }

void Layout::widgets(std::vector<Widget*>& out) const {
    if (node_->widget) out.push_back(node_->widget);
    if (node_->panel) out.push_back(node_->panel);
    for (size_t i = 0; i < node_->children.size(); ++i) node_->children[i].widgets(out);
    if (node_->splitter) out.push_back(node_->splitter);
}

bool Layout::collapsed() const {
    const Node& n = *node_;
    if (n.showIf && !n.showIf()) return true;
    switch (n.kind) {
        case Kind::Spacer: return false;
        case Kind::Widget: return !n.widget->visible;
        case Kind::Framed: return !n.panel->visible;
        case Kind::Stack:
        case Kind::Responsive:
        case Kind::Column:
        case Kind::Row:
        case Kind::Overlay:
        case Kind::Grid:
        case Kind::Split:
            if (n.children.empty()) return false;
            for (size_t i = 0; i < n.children.size(); ++i)
                if (!n.children[i].collapsed()) return false;
            return true;
    }
    return false;
}

Extent Layout::preferredSize(int aw, int ah) const {
    const Node& n = *node_;
    const int padW = n.padLeft + n.padRight, padH = n.padTop + n.padBottom;
    Extent e = extent(0, 0);
    if (collapsed()) return e;
    switch (n.kind) {
        case Kind::Spacer: break;
        case Kind::Widget: e = n.widget->preferredSize(aw - padW, ah - padH); break;
        case Kind::Framed: {
            e = n.children.empty() ? extent(0, 0) : n.children[0].preferredSize(aw - padW - 2, ah - padH - 2);
            e.width += 2;
            e.height += 2;
            break;
        }
        case Kind::Split: {
            const bool side = n.splitter->vertical;
            int shown = 0;
            for (size_t i = 0; i < n.children.size(); ++i) {
                if (n.children[i].collapsed()) continue;
                Extent c = n.children[i].preferredSize(aw - padW, ah - padH);
                if (side) {
                    e.width = Rect::addClamped(e.width, c.width);
                    e.height = std::max(e.height, c.height);
                } else {
                    e.height = Rect::addClamped(e.height, c.height);
                    e.width = std::max(e.width, c.width);
                }
                ++shown;
            }
            if (shown == 2 && !n.splitter->onBorder) (side ? e.width : e.height) = Rect::addClamped(side ? e.width : e.height, 1);
            break;
        }
        case Kind::Column:
        case Kind::Row: {
            const bool col = n.kind == Kind::Column;
            int shown = 0;
            for (size_t i = 0; i < n.children.size(); ++i) {
                if (n.children[i].collapsed()) continue;
                Extent c = n.children[i].preferredSize(aw - padW, ah - padH);
                const Size& s = n.sizes[i];
                int along = col ? c.height : c.width;
                if (s.kind == Size::Fixed) along = toCells(s.value);
                if (s.min > 0) along = std::max(along, s.min);
                if (s.max > 0) along = std::min(along, s.max);
                along = std::max(0, along);
                if (col) {
                    e.height = Rect::addClamped(e.height, along);
                    e.width = std::max(e.width, c.width);
                } else {
                    e.width = Rect::addClamped(e.width, along);
                    e.height = std::max(e.height, c.height);
                }
                ++shown;
            }
            if (shown > 1) {
                int& total = col ? e.height : e.width;
                total = static_cast<int>(std::min(2147483647LL, total + static_cast<long long>(n.gap) * (shown - 1)));
            }
            break;
        }
        case Kind::Stack:
        case Kind::Overlay:
        case Kind::Responsive:
        case Kind::Grid:
            for (size_t i = 0; i < n.children.size(); ++i) {
                Extent c = n.children[i].preferredSize(aw - padW, ah - padH);
                e.width = std::max(e.width, c.width);
                e.height = std::max(e.height, c.height);
            }
            break;
    }
    if (e.width || e.height) {
        e.width = Rect::addClamped(e.width, padW);
        e.height = Rect::addClamped(e.height, padH);
    }
    return e;
}

// Places every widget of the tree inside r: first every bound is cleared
// (one walk, no allocation), then the branches shown are placed, so
// anything not placed ends with empty bounds.
void Layout::apply(const Rect& r) const {
    clearAll();
    place(r);
}

void Layout::clearAll() const {
    const Node& n = *node_;
    if (n.widget) n.widget->bounds = rect(0, 0, 0, 0);
    if (n.panel) n.panel->bounds = rect(0, 0, 0, 0);
    if (n.splitter) n.splitter->bounds = rect(0, 0, 0, 0);
    for (size_t i = 0; i < n.children.size(); ++i) n.children[i].clearAll();
}

void Layout::place(const Rect& r0) const {
    const Node& n = *node_;
    if (collapsed()) return;
    const Rect r = pad(r0, n);
    switch (n.kind) {
        case Kind::Spacer: return;
        case Kind::Widget: n.widget->bounds = r; return;
        case Kind::Framed:
            n.panel->bounds = r;
            if (!n.children.empty()) n.children[0].place(inset(r, 1));
            return;
        case Kind::Overlay:
            for (size_t i = 0; i < n.children.size(); ++i) n.children[i].place(r);
            return;
        case Kind::Stack: {
            if (n.children.empty()) return;
            int p = n.page ? n.page() : 0;
            p = std::max(0, std::min(static_cast<int>(n.children.size()) - 1, p));
            n.children[static_cast<size_t>(p)].place(r);
            return;
        }
        case Kind::Responsive: {
            for (size_t i = 0; i < n.children.size(); ++i) {
                if (n.minWidths[i] < 0 || r.width >= n.minWidths[i]) {
                    n.children[i].place(r);
                    return;
                }
            }
            return;
        }
        case Kind::Grid: {
            std::vector<const Layout*> shown;
            for (size_t i = 0; i < n.children.size(); ++i)
                if (!n.children[i].collapsed()) shown.push_back(&n.children[i]);
            if (shown.empty()) return;
            const int cols = std::max(1, std::min(n.columns, kMaxGrid));
            const int rows = static_cast<int>((shown.size() + cols - 1) / cols);
            std::vector<Size> cs(static_cast<size_t>(cols), flex()), rs(static_cast<size_t>(rows), flex());
            std::vector<Rect> colRects = splitColumns(r, cs, n.gap), rowRects = splitRows(r, rs, n.gap);
            for (size_t i = 0; i < shown.size(); ++i) {
                const Rect& c = colRects[i % static_cast<size_t>(cols)];
                const Rect& w = rowRects[i / static_cast<size_t>(cols)];
                shown[i]->apply(rect(c.x, w.y, c.width, w.height));
            }
            return;
        }
        case Kind::Split: {
            Splitter& s = *n.splitter;
            s.setArea(r);
            const bool c0 = n.children[0].collapsed(), c1 = n.children[1].collapsed();
            if (c0 || c1) {   // one pane: all of it, no bar
                if (!c0) n.children[0].place(r);
                if (!c1) n.children[1].place(r);
                return;
            }
            const bool side = s.vertical;
            const int bar = s.onBorder ? 0 : 1, total = side ? r.width : r.height, room = std::max(0, total - bar);
            const int a = s.firstLength(room), b = room - a;
            const Rect ra = side ? rect(r.x, r.y, a, r.height) : rect(r.x, r.y, r.width, a);
            const Rect rb = side ? rect(r.x + a + bar, r.y, b, r.height) : rect(r.x, r.y + a + bar, r.width, b);
            if (s.onBorder) s.bounds = a > 0 ? (side ? rect(r.x + a - 1, r.y, 1, r.height) : rect(r.x, r.y + a - 1, r.width, 1)) : rect(0, 0, 0, 0);
            else s.bounds = side ? rect(r.x + a, r.y, 1, r.height) : rect(r.x, r.y + a, r.width, 1);
            n.children[0].place(ra);
            n.children[1].place(rb);
            return;
        }
        case Kind::Column:
        case Kind::Row: {
            const bool col = n.kind == Kind::Column;
            const size_t k = n.children.size();
            std::vector<bool> coll(k);
            std::vector<int> fitLen(k, 0);
            for (size_t i = 0; i < k; ++i) {
                coll[i] = n.children[i].collapsed();
                if (!coll[i] && n.sizes[i].kind == Size::Fit) {
                    Extent e = n.children[i].preferredSize(r.width, r.height);
                    fitLen[i] = col ? e.height : e.width;
                }
            }
            std::vector<int> len = lengths(col ? r.height : r.width, n.sizes, fitLen, coll, n.gap);
            int at = col ? r.y : r.x;
            for (size_t i = 0; i < k; ++i) {
                if (coll[i]) continue;
                Rect c = col ? rect(r.x, at, r.width, len[i]) : rect(at, r.y, len[i], r.height);
                // Clip to the container (overflowing parts are cut).
                if (col && c.bottom() > r.bottom()) c.height = std::max(0, r.bottom() - c.y);
                if (!col && c.right() > r.right()) c.width = std::max(0, r.right() - c.x);
                n.children[i].place(c);
                at = Rect::addClamped(at, Rect::addClamped(len[i], n.gap));
            }
            return;
        }
    }
}

Layout column() { return Layout(Layout::Kind::Column); }
Layout row() { return Layout(Layout::Kind::Row); }
Layout stack() { return Layout(Layout::Kind::Stack); }
Layout overlay() { return Layout(Layout::Kind::Overlay); }
Layout responsive() { return Layout(Layout::Kind::Responsive); }

Layout grid(int columns) {
    Layout l(Layout::Kind::Grid);
    l.node_->columns = std::max(1, std::min(columns, kMaxGrid));
    return l;
}

Layout split(Splitter& splitter, const Layout& first, const Layout& second) {
    Layout l(Layout::Kind::Split);
    l.node_->splitter = &splitter;
    l.add(first);
    l.add(second);
    return l;
}

Layout framed(Panel& panel, const Layout& inner) {
    Layout l(Layout::Kind::Framed);
    l.node_->panel = &panel;
    l.add(inner);
    return l;
}

}  // namespace ui
}  // namespace gfx
