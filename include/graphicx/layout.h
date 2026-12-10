// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   include/graphicx/layout.h
//
//  What this file does
//  -------------------
//  Layouts: where widgets go, described once as a tree, recomputed by the
//  App every frame (window resizes, widgets shown or hidden, a toolbar that
//  wraps onto more rows).  No rectangle arithmetic in the program.
//
//      using namespace gfx::ui;
//      app.setLayout(
//          column()
//              .add(title, fixed(1))              // one row
//              .add(row()                         // the rest, side by side
//                       .add(chart, flex())       //   all that is left
//                       .add(settings, fixed(30)),//   30 columns
//                   flex())
//              .add(status, fixed(1)));
//
//  Nodes
//    widget        a Widget (implicit: pass the widget itself)
//    column()      children top to bottom, each with a Size along the height
//    row()         children left to right, each with a Size along the width
//    stack()       children on top of each other, only one shown: page()
//                  picks it (a function, read every frame)
//    overlay()     every child gets the whole rectangle (layers)
//    grid(n)       n columns, children row by row, equal cells
//    framed(panel, inner)  the Panel gets the rectangle, inner the inside
//    split(s, a, b)  two panes and a Splitter `s` between them that the
//                  mouse drags (s.vertical: side by side, else a above b);
//                  s.fraction is a's share.  A pane that collapses gives
//                  the other the whole area (and hides the bar).
//    responsive()  .when(minWidth, node) ... .otherwise(node): the first
//                  whose minimum width fits (narrow / wide screens)
//    spacer()      empty space (with a Size, or flex)
//
//  Sizes (ui.h): fixed(n), percent(p), flex(share), fit() (the child's
//  Widget::preferredSize), each limitable: fit().atLeast(3).atMost(10).
//
//  Every node can have gap(n) (between children), padding(...) and
//  showIf(fn) (collapsed when fn() is false).  A widget whose `visible` is
//  false collapses (takes no space); a container whose children all
//  collapse collapses too.  Widgets on branches not shown (other stack
//  pages, other responsive choices, collapsed parts) get empty bounds, so
//  they are neither drawn nor reached by the mouse.
//
//  How it fits in
//  --------------
//  App::setLayout(root) keeps the tree and applies it to the screen before
//  each frame (after App::onLayout, which still works for hand placement).
//  Layout::apply(rect) can also be called directly (sub-areas, tests).
//  A Layout is a cheap handle: copies share the same node.
// ============================================================================
#ifndef GRAPHICX_LAYOUT_H
#define GRAPHICX_LAYOUT_H

#include <functional>
#include <memory>
#include <vector>

#include "widgets.h"

namespace gfx {
namespace ui {

class Layout {
public:
    enum class Kind { Spacer, Widget, Column, Row, Stack, Overlay, Grid, Framed, Responsive, Split };

    Layout();                    // an empty spacer
    Layout(Widget& widget);      // a widget (implicit, so add(widget) works)

    // ---- containers: add children (Size along the container's axis for
    // column / row; ignored by the others).
    Layout& add(const Layout& child, Size size = flex());
    // ---- spacing
    Layout& gap(int cells);
    Layout& padding(int cells);
    Layout& padding(int top, int right, int bottom, int left);
    // ---- conditions
    Layout& showIf(std::function<bool()> condition);
    // stack(): the page to show (an index into the children); default 0.
    Layout& page(std::function<int()> index);
    // responsive(): the first `when` whose minimum width fits, else
    // `otherwise`.
    Layout& when(int minWidth, const Layout& node);
    Layout& otherwise(const Layout& node);

    // ---- use
    // Places every widget of the tree inside r.
    void apply(const Rect& r) const;
    // The tree's preferred size (fit() children, framed borders ...).
    Extent preferredSize(int availableWidth, int availableHeight) const;
    // True when nothing in it would take space now.
    bool collapsed() const;
    // Every widget in the tree, in order (drawing order for App::setLayout).
    void widgets(std::vector<Widget*>& out) const;
    Kind kind() const;

    struct Node;  // internal

private:
    explicit Layout(Kind k);
    void place(const Rect& r) const;  // apply() without the clearing
    void clearAll() const;           // every widget's bounds emptied
    friend Layout column();
    friend Layout row();
    friend Layout stack();
    friend Layout overlay();
    friend Layout grid(int columns);
    friend Layout framed(Panel& panel, const Layout& inner);
    friend Layout responsive();
    friend Layout split(Splitter& splitter, const Layout& first, const Layout& second);
    std::shared_ptr<Node> node_;
};

Layout column();
Layout row();
Layout stack();
Layout overlay();
Layout grid(int columns);
Layout framed(Panel& panel, const Layout& inner);
Layout responsive();
Layout split(Splitter& splitter, const Layout& first, const Layout& second);
inline Layout spacer() { return Layout(); }

}  // namespace ui
}  // namespace gfx

#endif
