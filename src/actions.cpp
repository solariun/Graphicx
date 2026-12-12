// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   src/actions.cpp
//
//  What this file does
//  -------------------
//  Actions, menus filled from actions, and the Toolbar (actions.h).
//
//  How it fits in
//  --------------
//  App::dispatch() calls Actions::handleKey() after the focused widget and
//  the bindKey() bindings declined a key.
//
//  Contributing
//  ------------
//  Keep key matching in one place (matches()).  Run actions and toolbar
//  callbacks as copies of their std::function, and touch no item after the
//  call: an action may replace itself or clear the toolbar while running.
// ============================================================================
#include "graphicx/actions.h"

#include <algorithm>

namespace gfx {
namespace ui {

using terminal::EventType;
using terminal::MouseAction;
using terminal::MouseButton;

namespace {

bool matches(const KeyChord& k, const Event& e) {
    if (e.type != EventType::Key || e.key != k.key || e.ctrl != k.ctrl || e.alt != k.alt) return false;
    const bool special = k.key >= terminal::KeyUp || k.key == terminal::KeyTab || k.key == terminal::KeyEnter;
    if (k.shift) return e.shift;
    return special ? !e.shift : true;
}

std::string chordName(const KeyChord& k) {
    Event e;
    e.type = EventType::Key;
    e.key = k.key;
    e.ctrl = k.ctrl;
    e.alt = k.alt;
    e.shift = k.shift;
    std::string prefix;
    if (k.ctrl) prefix += "Ctrl+";
    if (k.alt) prefix += "Alt+";
    if (k.shift) prefix += "Shift+";
    switch (k.key) {  // arrows read better as arrows
        case terminal::KeyLeft: return prefix + "\xE2\x86\x90";
        case terminal::KeyRight: return prefix + "\xE2\x86\x92";
        case terminal::KeyUp: return prefix + "\xE2\x86\x91";
        case terminal::KeyDown: return prefix + "\xE2\x86\x93";
        default: break;
    }
    e.ctrl = e.alt = e.shift = false;
    if ((k.ctrl || k.alt) && k.key >= 'a' && k.key <= 'z') e.key = k.key - 'a' + 'A';  // Ctrl+S, as menus write it
    return prefix + terminal::keyName(e);
}

KeyChord chord(int key, bool ctrl, bool alt, bool shift) {
    KeyChord c = {key, ctrl, alt, shift};
    return c;
}

}  // namespace

// ------------------------------------------------------------------ Action --

Action::Action() {}

std::string Action::shortcut() const {
    if (!keyText.empty()) return keyText;
    return keys.empty() ? std::string() : chordName(keys[0]);
}

ActionRef& ActionRef::key(int k, const std::string& text) {
    a_->keys.push_back(chord(k, false, false, false));
    if (!text.empty() && a_->keyText.empty()) a_->keyText = text;
    return *this;
}

ActionRef& ActionRef::ctrlKey(int k) {
    a_->keys.push_back(chord(k, true, false, false));
    return *this;
}

ActionRef& ActionRef::altKey(int k) {
    a_->keys.push_back(chord(k, false, true, false));
    return *this;
}

ActionRef& ActionRef::shiftKey(int k) {
    a_->keys.push_back(chord(k, false, false, true));
    return *this;
}

ActionRef& ActionRef::keyText(const std::string& text) {
    a_->keyText = text;
    return *this;
}

ActionRef& ActionRef::label(std::function<std::string()> fn) {
    a_->labelFn = fn;
    return *this;
}

ActionRef& ActionRef::checked(std::function<bool()> fn) {
    a_->checked = fn;
    return *this;
}

ActionRef& ActionRef::enabled(std::function<bool()> fn) {
    a_->enabled = fn;
    return *this;
}

ActionRef& ActionRef::group(const std::string& g) {
    a_->group = g;
    return *this;
}

ActionRef& ActionRef::help(const std::string& text) {
    a_->help = text;
    return *this;
}

// ----------------------------------------------------------------- Actions --

ActionRef Actions::add(const std::string& id, const std::string& label, std::function<void()> run) {
    Action* a = find(id);
    if (!a) {
        list_.push_back(std::unique_ptr<Action>(new Action()));
        a = list_.back().get();
    } else {
        *a = Action();
    }
    a->id = id;
    a->label = label;
    a->run = run;
    return ActionRef(a);
}

Action* Actions::find(const std::string& id) {
    for (size_t i = 0; i < list_.size(); ++i)
        if (list_[i]->id == id) return list_[i].get();
    return 0;
}

const Action* Actions::find(const std::string& id) const {
    for (size_t i = 0; i < list_.size(); ++i)
        if (list_[i]->id == id) return list_[i].get();
    return 0;
}

bool Actions::trigger(const std::string& id) {
    Action* a = find(id);
    if (!a || !a->isEnabled() || !a->run) return false;
    // A copy: the action may replace itself (add() with the same id resets
    // the Action) while it runs.
    std::function<void()> run = a->run;
    run();
    return true;
}

bool Actions::handleKey(const Event& e) {
    if (e.type != EventType::Key) return false;
    for (size_t i = 0; i < list_.size(); ++i) {
        Action& a = *list_[i];
        for (size_t k = 0; k < a.keys.size(); ++k) {
            if (!matches(a.keys[k], e)) continue;
            if (!a.isEnabled() || !a.run) break;  // try later actions on the same key
            std::function<void()> run = a.run;  // a copy (see trigger)
            run();
            return true;
        }
    }
    return false;
}

std::string Actions::helpText(int keyColumn) const {
    std::string out, group;
    bool first = true;
    for (size_t i = 0; i < list_.size(); ++i) {
        const Action& a = *list_[i];
        if (a.keys.empty()) continue;
        if (a.group != group || first) {
            if (!a.group.empty()) out += std::string(first ? "" : "\n") + a.group + "\n";
            group = a.group;
            first = false;
        }
        std::string keys;
        for (size_t k = 0; k < a.keys.size(); ++k) keys += (k ? ", " : "") + chordName(a.keys[k]);
        if (!a.keyText.empty()) keys = a.keyText;
        std::string line = "  " + keys;
        while (columns(line) < keyColumn) line += ' ';
        out += line + " " + (a.help.empty() ? a.currentLabel() : a.help) + "\n";
    }
    return out;
}

void fillMenu(Menu& menu, App& app, const std::vector<std::string>& ids) {
    menu.items.clear();
    for (size_t i = 0; i < ids.size(); ++i) {
        if (ids[i] == "-") {
            menu.addSeparator();
            continue;
        }
        const Action* a = app.actions().find(ids[i]);
        if (!a) {
            menu.addItem("(" + ids[i] + "?)");
            menu.items.back().disabled = true;
            continue;
        }
        menu.addItem(a->currentLabel(), a->shortcut(), a->isChecked());
        menu.items.back().disabled = !a->isEnabled();
    }
    App* ap = &app;
    std::vector<std::string> copy = ids;
    menu.onPick = [ap, copy](int i) {
        if (i >= 0 && i < static_cast<int>(copy.size()) && copy[static_cast<size_t>(i)] != "-")
            ap->trigger(copy[static_cast<size_t>(i)]);
    };
}

// ----------------------------------------------------------------- Toolbar --

Toolbar::Toolbar() : gap(1), bar(false), wrap(true), selected_(-1), pressed_(-1), generation_(0) {}

Toolbar& Toolbar::action(const std::string& id, const std::string& label) {
    std::unique_ptr<Item> it(new Item());
    it->label = label;
    it->actionId = id;
    it->isMenu = false;
    items_.push_back(std::move(it));
    return *this;
}

Toolbar& Toolbar::alert(const std::string& id, const std::string& label) {
    action(id, label);
    items_.back()->alert = true;
    return *this;
}

Toolbar& Toolbar::button(const std::string& label, std::function<void()> run) {
    std::unique_ptr<Item> it(new Item());
    it->label = label;
    it->run = run;
    it->isMenu = false;
    items_.push_back(std::move(it));
    return *this;
}

Toolbar& Toolbar::menu(const std::string& label, const std::vector<std::string>& ids) {
    std::unique_ptr<Item> it(new Item());
    it->label = label;
    it->menuIds = ids;
    it->isMenu = true;
    it->popup.reset(new Menu());
    items_.push_back(std::move(it));
    return *this;
}

Toolbar& Toolbar::menu(const std::string& label, std::function<void(Menu&)> fill) {
    std::unique_ptr<Item> it(new Item());
    it->label = label;
    it->fill = fill;
    it->isMenu = true;
    it->popup.reset(new Menu());
    items_.push_back(std::move(it));
    return *this;
}

void Toolbar::clear() {
    items_.clear();
    selected_ = pressed_ = -1;
    ++generation_;
}

std::string Toolbar::text(const Item& it) const {
    std::string label = it.label;
    if (label.empty() && !it.actionId.empty() && app()) {
        const Action* a = app()->actions().find(it.actionId);
        if (a) label = a->currentLabel();
    }
    if (it.isMenu && label.find("\xE2\x96\xBE") == std::string::npos) label += " \xE2\x96\xBE";  // ▾
    return " " + label + " ";
}

void Toolbar::place(int width) const {
    int x = 0, y = 0;
    for (size_t i = 0; i < items_.size(); ++i) {
        const int w = columns(text(*items_[i]));
        if (x > 0 && x + w > width && wrap) {
            x = 0;
            ++y;
        }
        items_[i]->at = rect(x, y, w, 1);
        x += w + gap;
    }
}

Extent Toolbar::preferredSize(int availableWidth, int) const {
    if (items_.empty()) return extent(0, 0);
    place(std::max(1, availableWidth));
    int rows = 0, width = 0;
    for (size_t i = 0; i < items_.size(); ++i) {
        rows = std::max(rows, items_[i]->at.y + 1);
        width = std::max(width, items_[i]->at.right());
    }
    return extent(width, rows);
}

int Toolbar::itemAt(int x, int y) const {
    for (size_t i = 0; i < items_.size(); ++i)
        if (items_[i]->at.contains(x, y) && items_[i]->at.bottom() <= bounds.height && items_[i]->at.right() <= bounds.width)
            return static_cast<int>(i);
    return -1;
}

void Toolbar::draw(Painter& p, const Theme& t, bool focused) {
    place(p.width());
    const Rgb idle = bar ? lerp(t.panel, t.text, 0.14) : lerp(t.panel, t.text, 0.08);
    if (bar) p.fill(rect(0, 0, p.width(), p.height()), idle);
    for (size_t i = 0; i < items_.size(); ++i) {
        const Item& it = *items_[i];
        if (it.at.bottom() > p.height() || it.at.right() > p.width()) continue;  // no room
        bool on = false, ok = true;
        if (!it.actionId.empty() && app()) {
            const Action* a = app()->actions().find(it.actionId);
            on = a && a->isChecked();
            ok = !a || a->isEnabled();
        }
        const bool sel = focused && static_cast<int>(i) == selected_;
        const bool down = static_cast<int>(i) == pressed_;
        Rgb bg = on || down ? t.accent : (sel ? lerp(t.panel, t.focus, 0.3) : idle);
        Rgb fg = !ok || !enabled ? t.dim : (on || down ? t.accentText : t.text);
        if (it.alert) {  // always the alarm colour; inverted while on
            bg = on || down ? t.text : t.bad;
            fg = on || down ? t.bad : t.background;
        }
        p.fill(it.at, bg);
        p.text(it.at, text(it), fg, Align::Left, sel || on || it.alert ? Bold : Plain);
        if (sel)
            for (int x = it.at.x; x < it.at.right(); ++x)
                if (Cell* c = p.cell(x, it.at.y)) c->attrs |= Underline;
    }
}

void Toolbar::activate(int index) {
    if (index < 0 || index >= static_cast<int>(items_.size())) return;
    Item& it = *items_[static_cast<size_t>(index)];
    App* a = app();
    if (it.isMenu) {
        if (!a) return;
        Menu& m = *it.popup;
        if (it.fill) {
            // A copy; the fill function may clear or rebuild this toolbar.
            const unsigned gen = generation_;
            std::function<void(Menu&)> fill = it.fill;
            fill(m);
            if (gen != generation_) return;  // the item (and its menu) are gone
        } else {
            fillMenu(m, *a, it.menuIds);
        }
        m.place(bounds.x + it.at.x, bounds.y + it.at.y + 1, a->screen());
        a->openPopup(m);
        return;
    }
    // Copies: the callback may clear this toolbar (destroying the item).
    std::function<void()> run = it.run;
    const std::string actionId = it.actionId;
    if (run) run();
    else if (a && !actionId.empty()) a->trigger(actionId);
}

bool Toolbar::handle(const Event& e) {
    if (e.type == EventType::Mouse) {
        if (e.button != MouseButton::Left) return false;
        const int i = itemAt(e.x, e.y);
        if (e.action == MouseAction::Press) {
            pressed_ = i;
            selected_ = i;
            return i >= 0;
        }
        if (e.action == MouseAction::Release) {
            const int was = pressed_;
            pressed_ = -1;
            if (i >= 0 && i == was) activate(i);
            return true;
        }
        return true;
    }
    if (e.type != EventType::Key) return false;
    const int n = static_cast<int>(items_.size());
    if (!n) return false;
    if (e.isKey(terminal::KeyRight)) selected_ = (selected_ + 1) % n;
    else if (e.isKey(terminal::KeyLeft)) selected_ = selected_ <= 0 ? n - 1 : selected_ - 1;
    else if (e.isKey(terminal::KeyEnter) || e.isChar(' ') || e.isKey(terminal::KeyDown)) activate(std::max(0, selected_));
    else return false;
    return true;
}

}  // namespace ui
}  // namespace gfx
