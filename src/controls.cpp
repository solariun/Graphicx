// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   src/controls.cpp
//
//  What this file does
//  -------------------
//  Implementation of controls.h: PopupList, Dropdown, SpinBox, CheckList,
//  TreeNode / TreeView and KeyValue.
//
//      gfx::ui::Dropdown d("Mode", {"A", "B"});
//      app.add(d);                    // click it: the PopupList opens under it
//
//  How it fits in
//  --------------
//  Built on widgets.h (Widget, App popups and focus) and ui.h (Painter).
//  The look follows the controls in widgets.cpp: field backgrounds like
//  TextInput, selection bars like ListBox, check boxes like Toggle.
//
//  Contributing
//  ------------
//  * Draw only inside the given Painter, colours from the Theme.
//  * Mouse events arrive local to bounds; popups are placed in screen
//    cells (bounds are screen cells).
//  * Keep keyboard and mouse equivalent.
//  * Trees may be deep (built from data): walk them with explicit stacks,
//    never recursion.  Popup callbacks run as copies (a callback may reopen
//    or reconfigure the popup that calls it).
// ============================================================================
#include "graphicx/controls.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace gfx {
namespace ui {

using terminal::EventType;
using terminal::MouseAction;
using terminal::MouseButton;

namespace {

bool isPress(const Event& e) { return e.type == EventType::Mouse && e.action == MouseAction::Press && e.button == MouseButton::Left; }
bool isWheel(const Event& e, int& direction) {
    if (e.type != EventType::Mouse || e.action != MouseAction::Press) return false;
    if (e.button == MouseButton::WheelUp) direction = 1;
    else if (e.button == MouseButton::WheelDown) direction = -1;
    else return false;
    return true;
}
bool isActivate(const Event& e) { return e.isKey(terminal::KeyEnter) || e.isChar(' '); }

// Background of an input field (as TextInput).
Rgb fieldBackground(const Theme& t, bool focused) { return focused ? lerp(t.panel, t.focus, 0.18) : lerp(t.panel, t.text, 0.06); }
// Background of a selected row (as ListBox).
Rgb selectionBackground(const Theme& t, bool focused) { return focused ? t.focus : lerp(t.panel, t.accent, 0.5); }

// Vertical scroll bar in column x of rows [y, y + h) for n items from top.
void scrollBar(Painter& p, int x, int y, int h, int n, int top, const Theme& t) {
    if (n <= h || h <= 0) return;
    int thumb = std::max(1, h * h / n);
    int pos = (h - thumb) * top / std::max(1, n - h);
    for (int i = 0; i < h; ++i) p.put(x, y + i, i >= pos && i < pos + thumb ? 0x2588 : 0x2502, t.border);
}

// Moves `selected` for the list keys (↑ ↓ PgUp PgDn Home End); false if the
// key is not one of them.
bool listKey(const Event& e, int& selected, int n, int page) {
    page = std::max(1, page - 1);
    if (e.isKey(terminal::KeyUp)) selected = std::max(0, selected - 1);
    else if (e.isKey(terminal::KeyDown)) selected = std::min(n - 1, selected + 1);
    else if (e.isKey(terminal::KeyPageUp)) selected = std::max(0, selected - page);
    else if (e.isKey(terminal::KeyPageDown)) selected = std::min(n - 1, selected + page);
    else if (e.isKey(terminal::KeyHome)) selected = n > 0 ? 0 : -1;
    else if (e.isKey(terminal::KeyEnd)) selected = n - 1;
    else return false;
    if (n > 0 && selected < 0) selected = 0;
    return true;
}

int lowerAscii(int c) { return c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c; }

}  // namespace

// --------------------------------------------------------------- PopupList --

PopupList::PopupList() : selected(-1), maxRows(10), top_(0) {}

Extent PopupList::preferredSize(int, int) const {
    int w = 0;
    for (size_t i = 0; i < items.size(); ++i) w = std::max(w, columns(items[i]));
    int rows = std::min(static_cast<int>(items.size()), std::max(1, maxRows));
    return extent(w + 4 + (static_cast<int>(items.size()) > rows ? 1 : 0), std::max(1, rows) + 2);
}

void PopupList::place(const Rect& anchor, const Rect& screen) {
    Extent e = preferredSize(0, 0);
    int w = std::min(std::max(e.width, anchor.width), screen.width);
    int h = e.height;
    int below = screen.bottom() - anchor.bottom(), above = anchor.y - screen.y;
    int y;
    if (h <= below || below >= above) {
        h = std::min(h, below);
        y = anchor.bottom();
    } else {
        h = std::min(h, above);
        y = anchor.y - h;
    }
    if (h < 3) {  // no room at all: over the anchor, as large as the screen allows
        h = std::min(e.height, screen.height);
        y = std::max(screen.y, std::min(anchor.y, screen.bottom() - h));
    }
    int x = std::max(screen.x, std::min(anchor.x, screen.right() - w));
    bounds = rect(x, y, w, h);
    if (selected >= static_cast<int>(items.size())) selected = static_cast<int>(items.size()) - 1;
    top_ = 0;
    ensureVisible();
}

void PopupList::ensureVisible() {
    int h = bounds.height - 2;
    if (h <= 0 || selected < 0) return;
    if (selected < top_) top_ = selected;
    if (selected >= top_ + h) top_ = selected - h + 1;
}

int PopupList::itemAt(int y) const {
    int i = top_ + y - 1;
    if (y < 1 || y >= bounds.height - 1 || i < 0 || i >= static_cast<int>(items.size())) return -1;
    return i;
}

void PopupList::pick(int index) {
    App* a = app();
    std::function<void(int)> f = onPick;  // a copy: Dropdown::open() replaces onPick
    if (a) a->closePopup(*this);
    if (f) f(index);
}

void PopupList::draw(Painter& p, const Theme& t, bool) {
    p.panel(p.bounds(), t.focus, t.panel, Border::Rounded);
    int h = p.height() - 2, n = static_cast<int>(items.size());
    top_ = std::max(0, std::min(top_, std::max(0, n - h)));
    bool bar = n > h;
    int textW = p.width() - 4 - (bar ? 1 : 0);
    for (int r = 0; r < h && top_ + r < n; ++r) {
        int i = top_ + r;
        bool sel = i == selected;
        if (sel) p.fill(rect(1, 1 + r, p.width() - 2 - (bar ? 1 : 0), 1), t.accent);
        p.text(rect(2, 1 + r, std::max(0, textW), 1), items[static_cast<size_t>(i)], sel ? t.accentText : t.text, Align::Left,
               sel ? Bold : Plain);
    }
    if (bar) scrollBar(p, p.width() - 2, 1, h, n, top_, t);
}

bool PopupList::handle(const Event& e) {
    int n = static_cast<int>(items.size());
    int h = bounds.height - 2;
    if (e.type == EventType::Mouse) {
        int dir;
        if (isWheel(e, dir)) {
            top_ = std::max(0, std::min(top_ - dir * 3, std::max(0, n - h)));
            return true;
        }
        int i = itemAt(e.y);
        if (i >= 0 && (e.action == MouseAction::Move || e.action == MouseAction::Drag || e.action == MouseAction::Press)) selected = i;
        if (i >= 0 && e.action == MouseAction::Release && e.button == MouseButton::Left) pick(i);
        return true;
    }
    if (e.type != EventType::Key) return false;
    if (listKey(e, selected, n, h)) {
        ensureVisible();
    } else if (isActivate(e)) {
        if (selected >= 0 && selected < n) pick(selected);
    } else if (e.isKey(terminal::KeyEscape)) {
        App* a = app();
        std::function<void()> f = onCancel;  // a copy (see pick)
        if (a) a->closePopup(*this);
        if (f) f();
    } else if (!e.ctrl && !e.alt && e.key > 32 && e.key < terminal::KeyUp && n > 0) {
        // Jump to the next item starting with the letter typed.
        for (int k = 1; k <= n; ++k) {
            int i = (std::max(0, selected) + k) % n;
            const std::string& s = items[static_cast<size_t>(i)];
            if (!s.empty() && lowerAscii(static_cast<unsigned char>(s[0])) == lowerAscii(e.key)) {
                selected = i;
                ensureVisible();
                break;
            }
        }
    }
    return true;  // a popup list takes every key while open
}

// ---------------------------------------------------------------- Dropdown --

Dropdown::Dropdown(const std::string& l, const std::vector<std::string>& o, int s)
    : label(l), options(o), selected(s), placeholder("-"), labelWidth(0), returnFocus_(0) {}

Dropdown& Dropdown::setOptions(const std::vector<std::string>& o) {
    options = o;
    if (selected >= static_cast<int>(options.size())) selected = options.empty() ? -1 : 0;
    return *this;
}

int Dropdown::labelColumns() const {
    if (labelWidth > 0) return labelWidth;
    return label.empty() ? 0 : columns(label) + 2;
}

std::string Dropdown::value() const {
    if (selected < 0 || selected >= static_cast<int>(options.size())) return std::string();
    return options[static_cast<size_t>(selected)];
}

void Dropdown::select(int index) {
    if (index < 0 || index >= static_cast<int>(options.size()) || index == selected) return;
    selected = index;
    if (onChange) onChange(selected);
}

Extent Dropdown::preferredSize(int, int) const {
    int w = columns(placeholder);
    for (size_t i = 0; i < options.size(); ++i) w = std::max(w, columns(options[i]));
    return extent(labelColumns() + w + 6, 1);  // "[ " value " ▾ ]"
}

bool Dropdown::isOpen() const {
    App* a = popup.app();
    return a && a->popupOpen() && a->focused() == &popup;
}

void Dropdown::open() {
    App* a = app();
    if (!a || options.empty()) return;
    popup.items = options;
    popup.selected = selected >= 0 && selected < static_cast<int>(options.size()) ? selected : 0;
    int lw = labelColumns();
    popup.place(rect(bounds.x + lw, bounds.y, std::max(1, bounds.width - lw), 1), a->screen());
    returnFocus_ = a->focused();
    Dropdown* self = this;
    // returnFocus_ may have been destroyed while the list was open: only
    // focus it while the App still knows it (attached() compares pointers).
    popup.onPick = [self](int i) {
        App* ap = self->app();
        if (ap && ap->attached(self->returnFocus_)) ap->focus(*self->returnFocus_);
        self->select(i);
    };
    popup.onCancel = [self]() {
        App* ap = self->app();
        if (ap && ap->attached(self->returnFocus_)) ap->focus(*self->returnFocus_);
    };
    a->openPopup(popup);
}

void Dropdown::close() {
    App* a = popup.app();
    if (!isOpen() || !a) return;
    a->closePopup(popup);
    if (a->attached(returnFocus_)) a->focus(*returnFocus_);
}

void Dropdown::draw(Painter& p, const Theme& t, bool focused) {
    int lw = labelColumns();
    Rgb labelColor = !enabled ? t.dim : (focused ? t.focus : t.text);
    if (!label.empty()) p.text(rect(0, 0, std::max(0, lw), 1), label + ":", labelColor, Align::Left, focused ? Bold : Plain);
    int w = p.width() - lw;
    if (w <= 0) return;
    Rgb bg = fieldBackground(t, focused || isOpen());
    Rgb frame = focused ? t.focus : t.border;
    p.fill(rect(lw, 0, w, 1), bg);
    p.text(lw, 0, "[", frame, bg);
    p.text(p.width() - 1, 0, "]", frame, bg);
    bool none = selected < 0 || selected >= static_cast<int>(options.size());
    std::string v = none ? placeholder : options[static_cast<size_t>(selected)];
    p.text(rect(lw + 2, 0, std::max(0, w - 6), 1), v, none ? t.dim : (enabled ? t.text : t.dim), Align::Left,
           focused && !none ? Bold : Plain);
    p.put(p.width() - 3, 0, 0x25BE, enabled ? t.accent : t.dim, bg);  // ▾
}

bool Dropdown::handle(const Event& e) {
    int n = static_cast<int>(options.size());
    if (e.type == EventType::Mouse) {
        int dir;
        if (isWheel(e, dir)) {
            select(std::max(0, std::min(n - 1, selected - dir)));
            return true;
        }
        if (isPress(e)) {
            if (isOpen()) close();
            else open();
            return true;
        }
        return e.action == MouseAction::Release;
    }
    if (e.type != EventType::Key) return false;
    if (isActivate(e) || e.isKey(terminal::KeyF4) || (e.alt && e.isKey(terminal::KeyDown))) {
        open();
        return true;
    }
    if (n == 0) return false;
    int i = selected;
    if (e.isKey(terminal::KeyUp) || e.isKey(terminal::KeyLeft)) i = std::max(0, selected - 1);
    else if (e.isKey(terminal::KeyDown) || e.isKey(terminal::KeyRight)) i = std::min(n - 1, selected + 1);
    else if (e.isKey(terminal::KeyHome)) i = 0;
    else if (e.isKey(terminal::KeyEnd)) i = n - 1;
    else return false;
    select(i);
    return true;
}

// ----------------------------------------------------------------- SpinBox --

SpinBox::SpinBox(const std::string& l, double mn, double mx, double v, double s)
    : label(l), min(mn), max(mx), value(v), step(s), decimals(0), wrap(false), labelWidth(0), editing_(false) {}

int SpinBox::labelColumns() const {
    if (labelWidth > 0) return labelWidth;
    return label.empty() ? 0 : columns(label) + 2;
}

namespace {

std::string fixedText(double v, int decimals) {
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.*f", std::max(0, std::min(12, decimals)), v);
    std::string s = buf;
    if (s == "-0" || s.compare(0, 3, "-0.") == 0) {  // no "-0"
        bool zero = s.find_first_not_of("-0.") == std::string::npos;
        if (zero) s = s.substr(1);
    }
    return s;
}

}  // namespace

std::string SpinBox::text() const { return format ? format(value) : fixedText(value, decimals); }

void SpinBox::set(double v) {
    if (std::isnan(v)) return;
    double lo = std::min(min, max), hi = std::max(min, max);
    v = std::max(lo, std::min(hi, v));
    if (decimals >= 0 && decimals <= 12) {
        double f = std::pow(10.0, decimals);
        v = std::floor(v * f + 0.5) / f;
        v = std::max(lo, std::min(hi, v));
    }
    if (v == value) return;
    value = v;
    if (onChange) onChange(value);
}

void SpinBox::stepBy(double steps) {
    double v = value + steps * (step > 0 ? step : 1);
    double lo = std::min(min, max), hi = std::max(min, max);
    if (wrap) {
        if (v > hi + 1e-9) v = value >= hi ? lo : hi;
        else if (v < lo - 1e-9) v = value <= lo ? hi : lo;
    }
    set(v);
}

void SpinBox::commit() {
    if (!editing_) return;
    editing_ = false;
    std::string s = edit_;
    edit_.clear();
    for (size_t i = 0; i < s.size(); ++i)
        if (s[i] == ',') s[i] = '.';
    const char* begin = s.c_str();
    char* end = 0;
    double v = std::strtod(begin, &end);
    if (end == begin) return;  // nothing usable typed: keep the value
    set(v);
}

Extent SpinBox::preferredSize(int, int) const {
    int w = std::max(columns(format ? format(min) : fixedText(min, decimals)), columns(format ? format(max) : fixedText(max, decimals)));
    w = std::max(w, columns(text()));
    return extent(labelColumns() + w + 4, 1);  // ◀ space value space ▶
}

void SpinBox::draw(Painter& p, const Theme& t, bool focused) {
    if (!focused && editing_) commit();  // left the field: take what was typed
    int lw = labelColumns();
    Rgb labelColor = !enabled ? t.dim : (focused ? t.focus : t.text);
    if (!label.empty()) p.text(rect(0, 0, std::max(0, lw), 1), label + ":", labelColor, Align::Left, focused ? Bold : Plain);
    int w = p.width() - lw;
    if (w < 3) return;
    Rgb bg = fieldBackground(t, focused);
    p.fill(rect(lw, 0, w, 1), bg);
    double lo = std::min(min, max), hi = std::max(min, max);
    Rgb arrow = enabled ? t.accent : t.dim;
    p.put(lw, 0, 0x25C0, value <= lo && !wrap ? t.dim : arrow, bg);              // ◀
    p.put(p.width() - 1, 0, 0x25B6, value >= hi && !wrap ? t.dim : arrow, bg);   // ▶
    Rect field = rect(lw + 2, 0, std::max(0, w - 4), 1);
    if (editing_) {
        p.text(field, edit_, t.text, Align::Left, Bold);
        if (focused && app()) app()->setCursor(p.area().x + field.x + std::min(columns(edit_), std::max(0, field.width - 1)), p.area().y);
    } else {
        p.text(field, text(), enabled ? t.text : t.dim, Align::Center, focused ? Bold : Plain);
    }
}

bool SpinBox::handle(const Event& e) {
    if (e.type == EventType::Mouse) {
        int dir;
        if (isWheel(e, dir)) {
            commit();
            stepBy(dir);
            return true;
        }
        if (isPress(e)) {
            int lw = labelColumns();
            if (e.x == lw || e.x == lw + 1) {
                commit();
                stepBy(-1);
            } else if (e.x == bounds.width - 1 || e.x == bounds.width - 2) {
                commit();
                stepBy(1);
            }
            return true;
        }
        return e.action == MouseAction::Release;
    }
    if (e.type != EventType::Key) return false;
    double lo = std::min(min, max), hi = std::max(min, max);
    if (editing_) {
        if (e.isKey(terminal::KeyEnter)) {
            commit();
            return true;
        }
        if (e.isKey(terminal::KeyEscape)) {
            cancelEdit();
            return true;
        }
        if (e.isKey(terminal::KeyBackspace)) {
            if (!edit_.empty()) edit_.erase(edit_.size() - 1);
            return true;
        }
        if (e.isKey(terminal::KeyTab) || e.isKey(terminal::KeyBackTab)) {
            commit();
            return false;  // the focus moves on
        }
    }
    if (!e.ctrl && !e.alt && ((e.key >= '0' && e.key <= '9') || e.key == '-' || e.key == '.' || e.key == ',' || e.key == '+')) {
        if (!editing_) {
            editing_ = true;
            edit_.clear();
        }
        if (edit_.size() < 32) edit_ += static_cast<char>(e.key);
        return true;
    }
    double steps = e.shift ? 10 : 1;
    if (e.isKey(terminal::KeyLeft) || e.isKey(terminal::KeyDown)) {
        commit();
        stepBy(-steps);
    } else if (e.isKey(terminal::KeyRight) || e.isKey(terminal::KeyUp)) {
        commit();
        stepBy(steps);
    } else if (e.isKey(terminal::KeyPageDown)) {
        commit();
        stepBy(-10);
    } else if (e.isKey(terminal::KeyPageUp)) {
        commit();
        stepBy(10);
    } else if (e.isKey(terminal::KeyHome)) {
        cancelEdit();
        set(lo);
    } else if (e.isKey(terminal::KeyEnd)) {
        cancelEdit();
        set(hi);
    } else {
        return false;
    }
    return true;
}

// --------------------------------------------------------------- CheckList --

CheckList::CheckList() : selected(-1), border(false), top_(0) {}

CheckList& CheckList::add(const std::string& text, bool checked) {
    Item it = {text, checked, false};
    items.push_back(it);
    if (selected < 0) selected = 0;
    return *this;
}

CheckList& CheckList::setItems(const std::vector<std::string>& texts) {
    items.clear();
    for (size_t i = 0; i < texts.size(); ++i) add(texts[i]);
    selected = items.empty() ? -1 : std::min(std::max(0, selected), static_cast<int>(items.size()) - 1);
    return *this;
}

void CheckList::setChecked(int index, bool on) {
    if (index < 0 || index >= static_cast<int>(items.size())) return;
    Item& it = items[static_cast<size_t>(index)];
    if (it.checked == on) return;
    it.checked = on;
    if (onChange) onChange(index, on);
}

bool CheckList::isChecked(int index) const {
    return index >= 0 && index < static_cast<int>(items.size()) && items[static_cast<size_t>(index)].checked;
}

void CheckList::toggle(int index) {
    if (index < 0 || index >= static_cast<int>(items.size()) || items[static_cast<size_t>(index)].disabled) return;
    setChecked(index, !items[static_cast<size_t>(index)].checked);
}

void CheckList::checkAll(bool on) {
    for (size_t i = 0; i < items.size(); ++i)
        if (!items[i].disabled) setChecked(static_cast<int>(i), on);
}

std::vector<int> CheckList::checkedIndices() const {
    std::vector<int> out;
    for (size_t i = 0; i < items.size(); ++i)
        if (items[i].checked) out.push_back(static_cast<int>(i));
    return out;
}

Rect CheckList::listArea() const {
    Rect r = rect(0, 0, bounds.width, bounds.height);
    return border ? inset(r, 1) : r;
}

void CheckList::ensureVisible() {
    int h = listArea().height;
    if (h <= 0 || selected < 0) return;
    if (selected < top_) top_ = selected;
    if (selected >= top_ + h) top_ = selected - h + 1;
}

Extent CheckList::preferredSize(int, int) const {
    int w = 0;
    for (size_t i = 0; i < items.size(); ++i) w = std::max(w, columns(items[i].text));
    w += 6;  // " [✔] " + a column for the scroll bar
    int h = static_cast<int>(items.size());
    if (border) {
        w = std::max(w + 2, columns(title) + 6);
        h += 2;
    }
    return extent(w, h);
}

void CheckList::draw(Painter& p, const Theme& t, bool focused) {
    if (border) p.box(p.bounds(), focused ? t.focus : t.border, Border::Rounded, title.empty() ? title : " " + title + " ");
    Rect a = listArea();
    int n = static_cast<int>(items.size());
    top_ = std::max(0, std::min(top_, std::max(0, n - a.height)));
    bool bar = n > a.height && a.height > 0;
    int right = a.right() - (bar ? 1 : 0);
    for (int r = 0; r < a.height && top_ + r < n; ++r) {
        const Item& it = items[static_cast<size_t>(top_ + r)];
        bool sel = top_ + r == selected;
        int y = a.y + r;
        Rgb bg = sel ? selectionBackground(t, focused) : (border ? t.panel : t.background);
        Rgb fg = sel ? t.accentText : ((it.disabled || !enabled) ? t.dim : t.text);
        p.fill(rect(a.x, y, right - a.x, 1), bg);
        Rgb box = sel ? t.accentText : (focused ? t.focus : t.border);
        p.text(a.x + 1, y, "[", box, bg);
        p.put(a.x + 2, y, it.checked ? 0x2714 : ' ', sel ? t.accentText : (it.disabled ? t.dim : t.accent), bg, Bold);  // ✔
        p.text(a.x + 3, y, "]", box, bg);
        p.text(rect(a.x + 5, y, std::max(0, right - a.x - 5), 1), it.text, fg, Align::Left, sel ? Bold : Plain);
    }
    if (bar) scrollBar(p, a.right() - 1, a.y, a.height, n, top_, t);
}

bool CheckList::handle(const Event& e) {
    int n = static_cast<int>(items.size()), old = selected;
    Rect a = listArea();
    if (e.type == EventType::Mouse) {
        int dir;
        if (isWheel(e, dir)) {
            top_ = std::max(0, std::min(top_ - dir * 3, std::max(0, n - a.height)));
            return true;
        }
        if (isPress(e) && e.y >= a.y && e.y < a.bottom()) {
            int i = top_ + e.y - a.y;
            if (i >= 0 && i < n) {
                selected = i;
                if (selected != old && onSelect) onSelect(selected);
                toggle(i);
            }
        }
        return true;
    }
    if (e.type != EventType::Key) return false;
    if (selected < 0 && n > 0) selected = 0;  // the keys start on the first item
    if (isActivate(e)) {
        if (selected >= 0) toggle(selected);
        return true;
    }
    if (!listKey(e, selected, n, a.height)) return false;
    ensureVisible();
    if (selected != old && onSelect) onSelect(selected);
    return true;
}

// ---------------------------------------------------------------- TreeNode --

TreeNode::TreeNode(const std::string& l, int i, const std::string& k)
    : label(l), id(i), key(k), expanded(false), useColor(false), color(rgb(255, 255, 255)), parent(0) {}

TreeNode::~TreeNode() {
    // Move every descendant into one flat list before freeing: deleting a
    // deep chain through unique_ptr destructors would recurse once per level.
    std::vector<std::unique_ptr<TreeNode> > all;
    for (size_t i = 0; i < children.size(); ++i) all.push_back(std::move(children[i]));
    children.clear();
    for (size_t i = 0; i < all.size(); ++i) {
        std::vector<std::unique_ptr<TreeNode> >& c = all[i]->children;
        for (size_t k = 0; k < c.size(); ++k) all.push_back(std::move(c[k]));
        c.clear();
    }
}  // `all` frees leaves only: no recursion

TreeNode& TreeNode::add(const std::string& l, int i, const std::string& k) {
    std::unique_ptr<TreeNode> n(new TreeNode(l, i, k));
    n->parent = this;
    children.push_back(std::move(n));
    return *children.back();
}

TreeNode& TreeNode::leaf(const std::string& l, int i, const std::string& k) {
    add(l, i, k);
    return *this;
}

void TreeNode::expandAll(bool on) {
    std::vector<TreeNode*> todo(1, this);
    while (!todo.empty()) {
        TreeNode* n = todo.back();
        todo.pop_back();
        n->expanded = on;
        for (size_t i = 0; i < n->children.size(); ++i) todo.push_back(n->children[i].get());
    }
}

void TreeNode::remove(size_t index) {
    if (index < children.size()) children.erase(children.begin() + static_cast<long>(index));
}

int TreeNode::depth() const {
    int d = 0;
    for (const TreeNode* n = parent; n; n = n->parent) ++d;
    return d;
}

std::string TreeNode::path(const std::string& separator) const {
    std::vector<const TreeNode*> chain;  // this node up to (not with) the root
    for (const TreeNode* n = this; n && n->parent; n = n->parent) chain.push_back(n);
    std::string out;
    for (size_t i = chain.size(); i-- > 0;) {
        if (i + 1 < chain.size()) out += separator;
        out += chain[i]->label;
    }
    return out;
}

namespace {

// Depth-first, pre-order (the order the recursive version had), iterative.
template <class Match>
TreeNode* findNode(TreeNode* top, Match match) {
    std::vector<TreeNode*> todo(1, top);
    while (!todo.empty()) {
        TreeNode* n = todo.back();
        todo.pop_back();
        if (match(*n)) return n;
        for (size_t i = n->children.size(); i-- > 0;) todo.push_back(n->children[i].get());
    }
    return 0;
}

}  // namespace

TreeNode* TreeNode::find(const std::string& k) {
    return findNode(this, [&k](const TreeNode& n) { return n.key == k; });
}

TreeNode* TreeNode::findId(int i) {
    return findNode(this, [i](const TreeNode& n) { return n.id == i; });
}

// ---------------------------------------------------------------- TreeView --

TreeView::TreeView() : showRoot(false), border(false), indent(2), selected_(0), top_(0) {}

namespace {

// Rows shown under n (n first, then its expanded children), pre-order,
// iterative.
void collect(TreeNode* top, std::vector<TreeNode*>& out) {
    std::vector<TreeNode*> todo(1, top);
    while (!todo.empty()) {
        TreeNode* n = todo.back();
        todo.pop_back();
        out.push_back(n);
        if (!n->expanded) continue;
        for (size_t i = n->children.size(); i-- > 0;) todo.push_back(n->children[i].get());
    }
}

// Whether n is in the tree under top, walking down from top (pointer
// comparisons only: a node that was removed, even freed, is never
// dereferenced).
bool contains(const TreeNode* top, const TreeNode* n) {
    std::vector<const TreeNode*> todo(1, top);
    while (!todo.empty()) {
        const TreeNode* t = todo.back();
        todo.pop_back();
        if (t == n) return true;
        for (size_t i = 0; i < t->children.size(); ++i) todo.push_back(t->children[i].get());
    }
    return false;
}

}  // namespace

std::vector<TreeNode*> TreeView::visibleNodes() const {
    std::vector<TreeNode*> out;
    TreeNode* r = const_cast<TreeNode*>(&root);
    if (showRoot) {
        collect(r, out);
    } else {
        for (size_t i = 0; i < r->children.size(); ++i) collect(r->children[i].get(), out);
    }
    return out;
}

int TreeView::depthOf(const TreeNode* n) const { return n->depth() - (showRoot ? 0 : 1); }

Rect TreeView::listArea() const {
    Rect r = rect(0, 0, bounds.width, bounds.height);
    return border ? inset(r, 1) : r;
}

void TreeView::validateSelection(const std::vector<TreeNode*>& rows) {
    if (!selected_) return;
    if (std::find(rows.begin(), rows.end(), selected_) != rows.end()) return;
    if (!contains(&root, selected_)) {  // removed from the tree
        selected_ = 0;
        return;
    }
    // Hidden under a collapsed parent: the nearest shown ancestor.
    TreeNode* n = selected_;
    while (n && std::find(rows.begin(), rows.end(), n) == rows.end()) n = n->parent;
    selected_ = n;
}

void TreeView::select(TreeNode* node) {
    if (node && node != &root)
        for (TreeNode* p = node->parent; p; p = p->parent) p->expanded = true;
    if (node == &root && !showRoot) node = 0;
    bool changed = node != selected_;
    selected_ = node;
    ensureVisible();
    if (changed && node && onSelect) onSelect(*node);
}

void TreeView::setExpanded(TreeNode& node, bool on) {
    if (node.expanded == on) return;
    node.expanded = on;
    if (onToggle) onToggle(node);
}

void TreeView::ensureVisible() {
    std::vector<TreeNode*> rows = visibleNodes();
    int h = listArea().height;
    long i = std::find(rows.begin(), rows.end(), selected_) - rows.begin();
    if (h <= 0 || i >= static_cast<long>(rows.size())) return;
    if (i < top_) top_ = static_cast<int>(i);
    if (i >= top_ + h) top_ = static_cast<int>(i) - h + 1;
}

Extent TreeView::preferredSize(int, int) const {
    std::vector<TreeNode*> rows = visibleNodes();
    int w = 0;
    for (size_t i = 0; i < rows.size(); ++i) w = std::max(w, depthOf(rows[i]) * indent + 3 + columns(rows[i]->label) + 1);
    int h = static_cast<int>(rows.size());
    if (border) {
        w = std::max(w + 2, columns(title) + 6);
        h += 2;
    }
    return extent(w + 1, h);  // + a column for the scroll bar
}

void TreeView::draw(Painter& p, const Theme& t, bool focused) {
    if (border) p.box(p.bounds(), focused ? t.focus : t.border, Border::Rounded, title.empty() ? title : " " + title + " ");
    Rect a = listArea();
    std::vector<TreeNode*> rows = visibleNodes();
    validateSelection(rows);
    int n = static_cast<int>(rows.size());
    top_ = std::max(0, std::min(top_, std::max(0, n - a.height)));
    bool bar = n > a.height && a.height > 0;
    int right = a.right() - (bar ? 1 : 0);
    for (int r = 0; r < a.height && top_ + r < n; ++r) {
        TreeNode* node = rows[static_cast<size_t>(top_ + r)];
        bool sel = node == selected_;
        int y = a.y + r;
        Rgb bg = sel ? selectionBackground(t, focused) : (border ? t.panel : t.background);
        p.fill(rect(a.x, y, right - a.x, 1), bg);
        int x = a.x + depthOf(node) * indent;
        if (node->hasChildren()) p.put(x + 1, y, node->expanded ? 0x25BE : 0x25B8, sel ? t.accentText : t.accent, bg);  // ▾ ▸
        Rgb fg = sel ? t.accentText : (!enabled ? t.dim : (node->useColor ? node->color : t.text));
        p.text(rect(x + 3, y, std::max(0, right - x - 3), 1), node->label, fg, Align::Left, sel || node->hasChildren() ? Bold : Plain);
    }
    if (bar) scrollBar(p, a.right() - 1, a.y, a.height, n, top_, t);
}

bool TreeView::handle(const Event& e) {
    std::vector<TreeNode*> rows = visibleNodes();
    validateSelection(rows);
    int n = static_cast<int>(rows.size());
    Rect a = listArea();
    TreeNode* old = selected_;
    if (e.type == EventType::Mouse) {
        int dir;
        if (isWheel(e, dir)) {
            top_ = std::max(0, std::min(top_ - dir * 3, std::max(0, n - a.height)));
            return true;
        }
        if (isPress(e) && e.y >= a.y && e.y < a.bottom()) {
            int i = top_ + e.y - a.y;
            if (i < 0 || i >= n) return true;
            TreeNode* node = rows[static_cast<size_t>(i)];
            int x = a.x + depthOf(node) * indent;
            if (node->hasChildren() && e.x >= x && e.x <= x + 2) {
                selected_ = node;
                if (selected_ != old && onSelect) onSelect(*selected_);
                // Last: onToggle may rebuild the tree (node may be gone after).
                if (contains(&root, node)) setExpanded(*node, !node->expanded);
                return true;
            } else if (node == selected_) {
                if (onActivate) onActivate(*node);
                return true;
            } else {
                selected_ = node;
            }
            if (selected_ != old && onSelect) onSelect(*selected_);
        }
        return true;
    }
    if (e.type != EventType::Key) return false;
    int i = static_cast<int>(std::find(rows.begin(), rows.end(), selected_) - rows.begin());
    if (i >= n) i = -1;
    TreeNode* cur = selected_;
    if (listKey(e, i, n, a.height)) {
        selected_ = i >= 0 && i < n ? rows[static_cast<size_t>(i)] : 0;
    } else if (!cur) {
        return false;
    } else if (e.isKey(terminal::KeyRight)) {
        if (cur->hasChildren() && !cur->expanded) setExpanded(*cur, true);
        else if (cur->hasChildren()) selected_ = cur->children[0].get();
    } else if (e.isKey(terminal::KeyLeft)) {
        if (cur->hasChildren() && cur->expanded) setExpanded(*cur, false);
        else if (cur->parent && (cur->parent != &root || showRoot)) selected_ = cur->parent;
    } else if (e.isChar(' ')) {
        if (cur->hasChildren()) setExpanded(*cur, !cur->expanded);
    } else if (e.isChar('+')) {
        if (cur->hasChildren()) setExpanded(*cur, true);
    } else if (e.isChar('-')) {
        if (cur->hasChildren()) setExpanded(*cur, false);
    } else if (e.isChar('*')) {
        cur->expandAll(true);
        if (onToggle) onToggle(*cur);
    } else if (e.isKey(terminal::KeyEnter)) {
        if (onActivate) onActivate(*cur);
    } else {
        return false;
    }
    ensureVisible();
    if (selected_ != old && selected_ && onSelect) onSelect(*selected_);
    return true;
}

// ---------------------------------------------------------------- KeyValue --

KeyValue::KeyValue() : keyWidth(0), gap(2), keyAlign(Align::Left), wrapValues(true), border(false), top_(0) {}

KeyValue& KeyValue::add(const std::string& k, const std::string& v, Tone tone) {
    Entry e = {k, v, tone, false, rgb(255, 255, 255), false};
    entries.push_back(e);
    return *this;
}

KeyValue& KeyValue::add(const std::string& k, const std::string& v, Rgb color) {
    Entry e = {k, v, Tone::Normal, true, color, false};
    entries.push_back(e);
    return *this;
}

KeyValue& KeyValue::set(const std::string& k, const std::string& v, Tone tone) {
    for (size_t i = 0; i < entries.size(); ++i) {
        if (!entries[i].heading && entries[i].key == k) {
            entries[i].value = v;
            entries[i].tone = tone;
            return *this;
        }
    }
    return add(k, v, tone);
}

KeyValue& KeyValue::heading(const std::string& t) {
    Entry e = {t, std::string(), Tone::Normal, false, rgb(255, 255, 255), true};
    entries.push_back(e);
    return *this;
}

std::string KeyValue::value(const std::string& k) const {
    for (size_t i = 0; i < entries.size(); ++i)
        if (!entries[i].heading && entries[i].key == k) return entries[i].value;
    return std::string();
}

int KeyValue::keyColumns() const {
    if (keyWidth > 0) return keyWidth;
    int w = 0;
    for (size_t i = 0; i < entries.size(); ++i)
        if (!entries[i].heading) w = std::max(w, columns(entries[i].key));
    return w;
}

int KeyValue::valueColumn() const { return (border ? 2 : 0) + keyColumns() + gap; }

namespace {

// Lines of one entry for a value column of width w.
std::vector<std::string> valueLines(const KeyValue::Entry& e, int w, bool wrapValues) {
    if (e.heading) return std::vector<std::string>(1, std::string());
    if (!wrapValues || w <= 0) return std::vector<std::string>(1, e.value);
    std::vector<std::string> lines = wrap(e.value, w);
    if (lines.empty()) lines.push_back(std::string());
    return lines;
}

}  // namespace

Extent KeyValue::preferredSize(int availableWidth, int) const {
    int kw = keyColumns();
    int w = kw + gap;
    int longest = 0;
    for (size_t i = 0; i < entries.size(); ++i)
        longest = std::max(longest, entries[i].heading ? columns(entries[i].key) - kw - gap : columns(entries[i].value));
    w += std::max(0, longest);
    const int frameW = border ? 4 : 0, frameH = border ? 2 : 0;  // frame + a column of padding inside
    if (availableWidth > 0) w = std::min(w, availableWidth - frameW);
    int vw = w - kw - gap;
    int h = 0;
    for (size_t i = 0; i < entries.size(); ++i) h += static_cast<int>(valueLines(entries[i], vw, wrapValues).size());
    return extent(w + frameW, h + frameH);
}

void KeyValue::draw(Painter& p, const Theme& t, bool) {
    Rect a = p.bounds();
    if (border) {
        p.box(a, t.border, Border::Rounded, title.empty() ? title : " " + title + " ");
        a = inset(a, 1);
        a = rect(a.x + 1, a.y, a.width - 2, a.height);  // a column of padding on both sides
    }
    if (a.empty()) return;
    int kw = keyColumns();
    int vx = a.x + kw + gap, vw = a.right() - vx;
    // Every line first (for scrolling), then the shown ones.
    int total = 0;
    for (size_t i = 0; i < entries.size(); ++i) total += static_cast<int>(valueLines(entries[i], vw, wrapValues).size());
    top_ = std::max(0, std::min(top_, std::max(0, total - a.height)));
    int line = 0;
    for (size_t i = 0; i < entries.size(); ++i) {
        const Entry& e = entries[i];
        std::vector<std::string> lines = valueLines(e, vw, wrapValues);
        for (size_t l = 0; l < lines.size(); ++l, ++line) {
            int y = a.y + line - top_;
            if (y < a.y || y >= a.bottom()) continue;
            if (e.heading) {
                p.text(rect(a.x, y, a.width, 1), e.key, t.accent, Align::Left, Bold);
                continue;
            }
            if (l == 0) p.text(rect(a.x, y, kw, 1), e.key, t.dim, keyAlign);
            Rgb c = e.useColor ? e.color
                               : (e.tone == Tone::Good ? t.good : e.tone == Tone::Warn ? t.warn : e.tone == Tone::Bad ? t.bad : t.text);
            if (!enabled) c = t.dim;
            if (vw > 0) p.text(rect(vx, y, vw, 1), lines[l], c, Align::Left, e.tone == Tone::Normal || e.useColor ? Plain : Bold);
        }
    }
    if (total > a.height) scrollBar(p, a.right() - 1, a.y, a.height, total, top_, t);
}

bool KeyValue::handle(const Event& e) {
    int dir;
    if (!isWheel(e, dir)) return false;
    top_ = std::max(0, top_ - dir * 3);  // limited when drawn
    return true;
}

}  // namespace ui
}  // namespace gfx
