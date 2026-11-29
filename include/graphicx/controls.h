// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   include/graphicx/controls.h
//
//  What this file does
//  -------------------
//  More controls for settings screens, browsers and inspectors, on top of
//  the basic ones in widgets.h:
//
//    Dropdown   a combo box: "Mode: [ Fast ▾ ]"; a click, Enter or Space
//               opens a list under it (PopupList); ↑/↓ change the value
//               without opening it.
//    PopupList  the scrolling list a Dropdown opens (usable on its own:
//               place() then App::openPopup()).
//    SpinBox    a number with ◀ ▶ arrows: min / max / step / decimals,
//               typing a value, the wheel, a format function.
//    CheckList  a list of items with a check box each (Space / click).
//    TreeView   a tree of TreeNodes with ▸ / ▾ expanders, keyboard and
//               mouse, scrolling; trees are built with node.add("label").
//    KeyValue   an aligned property list ("Key    value"), values wrapped,
//               optional colours or tones (good / warn / bad).
//
//      gfx::ui::Dropdown mode("Mode", {"Slow", "Normal", "Fast"}, 1);
//      mode.onChange = [&](int i) { setMode(i); };
//
//      gfx::ui::SpinBox port("Port", 1, 65535, 8080);
//
//      gfx::ui::CheckList features;
//      features.add("Logging", true).add("Metrics").add("Tracing");
//
//      gfx::ui::TreeView tree;
//      gfx::ui::TreeNode& fruit = tree.root.add("Fruit");
//      fruit.leaf("Apple").leaf("Pear");
//      tree.root.add("Vegetables").add("Leafy").leaf("Kale");
//      tree.onActivate = [&](gfx::ui::TreeNode& n) { open(n.key); };
//
//      gfx::ui::KeyValue info;
//      info.add("Host", "radio.local").add("Status", "online", gfx::ui::Tone::Good);
//
//  How it fits in
//  --------------
//  Every class is a Widget (widgets.h): the program owns it, adds it to the
//  App (or a Layout, or a Form) and sets bounds or lets a layout do it.  All
//  colours come from the App's Theme.  Every widget answers preferredSize()
//  so layout.h's fit() sizes work.  Public fields can be changed at any
//  time; setXxx() setters do the same and return *this for chaining.
//
//  Contributing
//  ------------
//  * Keep keyboard and mouse equivalent (everything clickable has a key).
//  * Mouse coordinates in handle() are local to bounds (as in widgets.h).
//  * Popups are placed in screen cells and opened with App::openPopup; a
//    widget that opens one needs app() (set by App::add, or by a Form).
// ============================================================================
#ifndef GRAPHICX_CONTROLS_H
#define GRAPHICX_CONTROLS_H

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "widgets.h"

namespace gfx {
namespace ui {

// --------------------------------------------------------------- PopupList --

// A framed, scrolling list shown as a popup (App::openPopup).  ↑/↓, PgUp /
// PgDn, Home / End move; a letter jumps to the next item starting with it;
// Enter, Space or a click picks (the list closes itself, then onPick);
// Esc closes it (onCancel).  While open it takes every key.
class PopupList : public Widget {
public:
    PopupList();
    std::vector<std::string> items;  // the choices
    int selected;                    // highlighted item (-1 = none)
    int maxRows;                     // most items shown at once (default 10)
    std::function<void(int)> onPick;  // picked item index (after closing)
    std::function<void()> onCancel;   // closed with Esc (after closing)
    // Sets bounds under `anchor` (screen cells), at least anchor.width wide
    // and wide enough for the items; above the anchor when there is no room
    // under it; always inside `screen`.
    void place(const Rect& anchor, const Rect& screen);
    // Item at a local row (-1 = none: border, empty).
    int itemAt(int y) const;
    // Scrolls so `selected` is shown.
    void ensureVisible();
    Extent preferredSize(int availableWidth, int availableHeight) const;
    bool focusable() const { return true; }
    void draw(Painter& p, const Theme& t, bool focused);
    bool handle(const Event& e);

private:
    void pick(int index);
    int top_;  // first item shown
};

// ---------------------------------------------------------------- Dropdown --

// A combo box: "Label: [ value ▾ ]".  Mouse: a click opens the list (a
// click outside closes it); the wheel changes the value.  Keys: Enter,
// Space, Alt+↓ or F4 open the list; ↑/↓/←/→ choose the previous / next
// option without opening it; Home / End the first / last.
class Dropdown : public Widget {
public:
    explicit Dropdown(const std::string& label = std::string(),
                      const std::vector<std::string>& options = std::vector<std::string>(), int selected = 0);
    std::string label;                 // shown before the box with ": " (empty = no label)
    std::vector<std::string> options;  // the choices
    int selected;                      // chosen option (-1 = none: placeholder shown)
    std::string placeholder;           // shown when nothing is chosen (default "-")
    // Columns before the box (0 = automatic: the label and ": "); a Form
    // sets it to line boxes up.
    int labelWidth;
    PopupList popup;                   // the list it opens (maxRows etc. can be changed)
    std::function<void(int)> onChange;  // the chosen option changed (index)

    Dropdown& setLabel(const std::string& s) { label = s; return *this; }
    Dropdown& setOptions(const std::vector<std::string>& o);
    Dropdown& setSelected(int index) { selected = index; return *this; }  // no onChange
    Dropdown& setPlaceholder(const std::string& s) { placeholder = s; return *this; }
    Dropdown& setLabelWidth(int columns) { labelWidth = columns; return *this; }
    Dropdown& setOnChange(std::function<void(int)> f) { onChange = f; return *this; }

    // Text of the chosen option ("" when none).
    std::string value() const;
    // Chooses `index` (ignored when out of range); onChange when it changed.
    void select(int index);
    // Opens / closes the list (needs app()).
    void open();
    void close();
    bool isOpen() const;
    // Width: label, the longest option and the frame "[  ▾ ]"; height 1.
    Extent preferredSize(int availableWidth, int availableHeight) const;
    bool focusable() const { return enabled; }
    void draw(Painter& p, const Theme& t, bool focused);
    bool handle(const Event& e);

private:
    int labelColumns() const;
    Widget* returnFocus_;  // focused widget when the list opened (gets the focus back)
};

// ----------------------------------------------------------------- SpinBox --

// A number between min and max: "Label: ◀ 42 ▶".  Mouse: click ◀ / ▶,
// the wheel.  Keys: ←/↓ and →/↑ step (Shift or PgUp/PgDn: 10 steps),
// Home / End min / max; typing a digit, '-' or '.' starts editing (Enter
// or leaving the field takes it, Esc cancels, Backspace erases).
class SpinBox : public Widget {
public:
    SpinBox(const std::string& label = std::string(), double min = 0, double max = 100, double value = 0, double step = 1);
    std::string label;  // shown before the arrows with ": " (empty = none)
    double min, max;    // limits (inclusive)
    double value;       // the number
    double step;        // change per arrow / key / wheel notch (default 1)
    int decimals;       // digits after the point: values are rounded to it (default 0)
    bool wrap;          // stepping past max goes to min and back (default false)
    int labelWidth;     // columns before the arrows (0 = label + ": ")
    // Text of a value (optional; default: `decimals` digits, e.g. "42").
    std::function<std::string(double)> format;
    std::function<void(double)> onChange;  // value changed

    SpinBox& setRange(double lo, double hi) { min = lo; max = hi; return *this; }
    SpinBox& setValue(double v) { value = v; return *this; }  // as is, no onChange
    SpinBox& setStep(double s) { step = s; return *this; }
    SpinBox& setDecimals(int d) { decimals = d; return *this; }
    SpinBox& setWrap(bool on = true) { wrap = on; return *this; }
    SpinBox& setLabelWidth(int columns) { labelWidth = columns; return *this; }
    SpinBox& setFormat(std::function<std::string(double)> f) { format = f; return *this; }
    SpinBox& setOnChange(std::function<void(double)> f) { onChange = f; return *this; }

    // Sets the value limited to min..max and rounded to `decimals`;
    // onChange when it changed.
    void set(double v);
    // value + steps * step (wrapping when `wrap`).
    void stepBy(double steps);
    // The value as shown.
    std::string text() const;
    // True while a typed value is being edited; editText() is what was typed.
    bool editing() const { return editing_; }
    const std::string& editText() const { return edit_; }
    // Takes the typed value (if any) / forgets it.
    void commit();
    void cancelEdit() { editing_ = false; edit_.clear(); }
    // Width: label, the arrows and the widest of min / max; height 1.
    Extent preferredSize(int availableWidth, int availableHeight) const;
    bool focusable() const { return enabled; }
    void draw(Painter& p, const Theme& t, bool focused);
    bool handle(const Event& e);

private:
    int labelColumns() const;
    bool editing_;
    std::string edit_;
};

// --------------------------------------------------------------- CheckList --

// A list of items with a check box each: "[✔] Logging".  ↑/↓, PgUp/PgDn,
// Home/End move; Space or Enter toggles; a click toggles the item clicked;
// the wheel scrolls.  A scroll bar shows when the items do not fit.
class CheckList : public Widget {
public:
    CheckList();
    struct Item {
        std::string text;
        bool checked;
        bool disabled;  // drawn dim, cannot be toggled
    };
    std::vector<Item> items;
    int selected;        // highlighted item (-1 = none)
    bool border;         // rounded frame with the title (default false)
    std::string title;   // shown in the frame
    std::function<void(int index, bool checked)> onChange;  // an item was toggled
    std::function<void(int)> onSelect;                      // highlight moved

    // Appends an item (chainable: list.add("A").add("B", true)).
    CheckList& add(const std::string& text, bool checked = false);
    // Replaces the items (all unchecked).
    CheckList& setItems(const std::vector<std::string>& texts);
    CheckList& setBorder(bool on = true, const std::string& frameTitle = std::string()) {
        border = on;
        title = frameTitle;
        return *this;
    }
    CheckList& setOnChange(std::function<void(int, bool)> f) { onChange = f; return *this; }
    // Sets an item (ignored when out of range); onChange when it changed.
    void setChecked(int index, bool checked);
    bool isChecked(int index) const;
    // Toggles an item (unless disabled), with onChange.
    void toggle(int index);
    // Every (enabled) item checked / unchecked, with onChange for each change.
    void checkAll(bool checked = true);
    // Indices of the checked items, in order.
    std::vector<int> checkedIndices() const;
    void ensureVisible();
    // Width: the longest text + box (+ frame); height: every item (+ frame).
    Extent preferredSize(int availableWidth, int availableHeight) const;
    bool focusable() const { return enabled; }
    void draw(Painter& p, const Theme& t, bool focused);
    bool handle(const Event& e);

private:
    Rect listArea() const;  // local
    int top_;
};

// ---------------------------------------------------------------- TreeView --

// One node of a tree.  Build trees with add(), which returns the new child
// (so calls chain downwards), or leaf(), which returns this node (so calls
// chain across siblings):
//     TreeNode& src = tree.root.add("src");
//     src.leaf("main.cpp").leaf("app.cpp");
//     tree.root.add("docs").add("api").leaf("index.md");
class TreeNode {
public:
    explicit TreeNode(const std::string& label = std::string(), int id = 0, const std::string& key = std::string());
    // Frees the subtree without recursion (any depth is safe).
    ~TreeNode();
    std::string label;   // text shown
    int id;              // program data (optional; default 0)
    std::string key;     // program data (optional: a path, a database key ...)
    bool expanded;       // children shown (default false)
    bool useColor;       // label in `color` instead of the theme's text color
    Rgb color;
    TreeNode* parent;    // nullptr for a root
    std::vector<std::unique_ptr<TreeNode> > children;

    // Appends a child and returns it.
    TreeNode& add(const std::string& label, int id = 0, const std::string& key = std::string());
    // Appends a child and returns this node (siblings: n.leaf("a").leaf("b")).
    TreeNode& leaf(const std::string& label, int id = 0, const std::string& key = std::string());
    TreeNode& setExpanded(bool on = true) { expanded = on; return *this; }
    TreeNode& setColor(Rgb c) { useColor = true; color = c; return *this; }
    // This node and (all = true) every node below expanded / collapsed.
    void expandAll(bool on = true);
    bool hasChildren() const { return !children.empty(); }
    size_t count() const { return children.size(); }
    TreeNode& child(size_t index) { return *children[index]; }
    // Removes every child.
    void clear() { children.clear(); }
    // Removes child `index` (ignored when out of range).
    void remove(size_t index);
    // Levels above this node (a root's children: 1).
    int depth() const;
    // Labels from the top (without the root's) joined with `separator`.
    std::string path(const std::string& separator = "/") const;
    // First node (this one or below) with this key / id; nullptr if none.
    TreeNode* find(const std::string& key);
    TreeNode* findId(int id);

private:
    TreeNode(const TreeNode&);             // not copyable (children point to it)
    TreeNode& operator=(const TreeNode&);
};

// A scrolling tree.  Keys: ↑/↓, PgUp/PgDn, Home/End move; → expands (or
// goes to the first child), ← collapses (or goes to the parent); Space or
// +/- expand / collapse; '*' expands everything under the selection; Enter
// activates.  Mouse: a click on ▸/▾ expands / collapses, on a label selects,
// on the selected label activates; the wheel scrolls.
class TreeView : public Widget {
public:
    TreeView();
    TreeNode root;     // its children are the top level (the root itself is hidden unless showRoot)
    bool showRoot;     // draw the root as the only top-level row (default false)
    bool border;       // rounded frame with the title (default false)
    std::string title;
    int indent;        // columns per level (default 2)
    std::function<void(TreeNode&)> onSelect;    // selection moved
    std::function<void(TreeNode&)> onActivate;  // Enter / click on the selected node
    std::function<void(TreeNode&)> onToggle;    // a node expanded or collapsed

    TreeView& setBorder(bool on = true, const std::string& frameTitle = std::string()) {
        border = on;
        title = frameTitle;
        return *this;
    }
    // The selected node (nullptr = none).  After removing nodes, call
    // select(nullptr) if the selected one may be gone.
    TreeNode* selectedNode() const { return selected_; }
    // Selects a node (its parents are expanded so it shows); onSelect.
    void select(TreeNode* node);
    // Expands / collapses a node; onToggle when it changed.
    void setExpanded(TreeNode& node, bool on);
    // The rows shown now, top to bottom (expanded parts only).
    std::vector<TreeNode*> visibleNodes() const;
    void ensureVisible();
    // Width: the widest shown row (+ frame); height: the rows shown (+ frame).
    Extent preferredSize(int availableWidth, int availableHeight) const;
    bool focusable() const { return enabled; }
    void draw(Painter& p, const Theme& t, bool focused);
    bool handle(const Event& e);

private:
    Rect listArea() const;
    int depthOf(const TreeNode* n) const;  // shown level (0 = top)
    void validateSelection(const std::vector<TreeNode*>& rows);
    TreeNode* selected_;
    int top_;
};

// ---------------------------------------------------------------- KeyValue --

// An aligned property list:
//     Host      radio.local
//     Status    online            (in the theme's "good" colour)
//     Notes     long values wrap under
//               their own column
// Keys take the width of the longest key (or keyWidth); values wrap.
// heading("Network") adds a section title.  The wheel scrolls when the
// entries do not fit.  Not focusable (a display).
class KeyValue : public Widget {
public:
    KeyValue();
    struct Entry {
        std::string key, value;
        Tone tone;       // Normal (theme text), Good, Warn, Bad
        bool useColor;   // value in `color` instead of the tone's colour
        Rgb color;
        bool heading;    // a section title (key only, accent, bold)
    };
    std::vector<Entry> entries;
    int keyWidth;        // key column width (0 = the longest key)
    int gap;             // columns between keys and values (default 2)
    Align keyAlign;      // keys Left (default) or Right in their column
    bool wrapValues;     // long values wrap (default true; false: cut with …)
    bool border;         // rounded frame with the title (default false)
    std::string title;

    KeyValue& add(const std::string& key, const std::string& value, Tone tone = Tone::Normal);
    KeyValue& add(const std::string& key, const std::string& value, Rgb color);
    // Changes the value of `key` (the first with it), or adds it.
    KeyValue& set(const std::string& key, const std::string& value, Tone tone = Tone::Normal);
    KeyValue& heading(const std::string& title);
    KeyValue& setKeyWidth(int columns) { keyWidth = columns; return *this; }
    KeyValue& setKeyAlign(Align a) { keyAlign = a; return *this; }
    KeyValue& setBorder(bool on = true, const std::string& frameTitle = std::string()) {
        border = on;
        title = frameTitle;
        return *this;
    }
    void clear() { entries.clear(); }
    // Value of `key` ("" when absent).
    std::string value(const std::string& key) const;
    // Column where values start (local to bounds, frame and padding included).
    int valueColumn() const;
    // Width: keys + gap + the longest value (+ frame), at most
    // availableWidth when given; height: every line after wrapping.
    Extent preferredSize(int availableWidth, int availableHeight) const;
    void draw(Painter& p, const Theme& t, bool focused);
    bool handle(const Event& e);

private:
    int keyColumns() const;
    int top_;  // first line shown
};

}  // namespace ui
}  // namespace gfx

#endif
