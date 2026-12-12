// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   include/graphicx/actions.h
//
//  What this file does
//  -------------------
//  Actions: the program's commands, each written once and reachable by
//  key, by menu and by toolbar, so every key also has something to click.
//
//      app.actions().add("file.save", "Save", [&]() { save(); })
//                   .key('s', "s").key(gfx::terminal::KeyF2);
//      app.actions().add("view.grid", "Show grid", [&]() { grid = !grid; })
//                   .key('g').checked([&]() { return grid; });
//
//      toolbar.action("file.save")                        // a button
//             .menu("View ▾", {"view.grid", "-", "view.zoom"});  // a menu
//      fillMenu(menu, app, {"file.save", "-", "app.quit"});  // any Menu
//
//    Actions        the registry (App::actions()): add, find, trigger,
//                   key handling (App::dispatch asks it after the focused
//                   widget and bindKey), help text of every key.
//    Action         id, label (or a function giving it), keys (with Ctrl,
//                   Alt, Shift), the text shown for the key, run, checked,
//                   enabled, a group and a help line.
//    fillMenu()     a Menu from action ids ("-" = separator), labels,
//                   keys and ✓ marks up to date; picking runs the action.
//    Toolbar        a row of buttons and drop-down menus that wraps onto
//                   more rows when narrow (its preferredSize says how many),
//                   menus opening under their button.
//
//  How it fits in
//  --------------
//  Keys: a key chord with shift = false matches printable keys whatever
//  Shift says ('A' is a different key from 'a' already) and special keys
//  (arrows, F-keys) only without Shift.  Actions whose enabled() is false
//  are skipped by keys and shown dimmed in menus.
// ============================================================================
#ifndef GRAPHICX_ACTIONS_H
#define GRAPHICX_ACTIONS_H

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "widgets.h"

namespace gfx {
namespace ui {

struct KeyChord {
    int key;  // a Unicode character or a terminal::Key
    bool ctrl, alt, shift;
};

struct Action {
    Action();
    std::string id;
    std::string label;                       // menus, buttons, help
    std::function<std::string()> labelFn;    // a label that changes (optional)
    std::vector<KeyChord> keys;              // none, one or several
    std::string keyText;                     // shown in menus (default: the first key's name)
    std::function<void()> run;
    std::function<bool()> checked;           // a ✓ in menus (optional)
    std::function<bool()> enabled;           // false: dimmed, keys ignored (optional)
    std::string group;                       // for help screens ("Tuning", "View" ...)
    std::string help;                        // a longer line for help screens

    std::string currentLabel() const { return labelFn ? labelFn() : label; }
    bool isChecked() const { return checked && checked(); }
    bool isEnabled() const { return !enabled || enabled(); }
    // "Ctrl+S", "F1", "→" ... (keyText, else the first key's name).
    std::string shortcut() const;
};

// A handle for setting an action up in one statement (chainable).
class ActionRef {
public:
    explicit ActionRef(Action* a) : a_(a) {}
    // A key; `text` overrides how it is shown ("Space", "→").
    ActionRef& key(int key, const std::string& text = std::string());
    ActionRef& ctrlKey(int key);   // Ctrl+key
    ActionRef& altKey(int key);    // Alt+key
    ActionRef& shiftKey(int key);  // Shift+key (arrows, F-keys ...)
    // How the keys are shown in menus and help ("Enter, f"), when the
    // first key's name is not what you want.
    ActionRef& keyText(const std::string& text);
    ActionRef& label(std::function<std::string()> fn);
    ActionRef& checked(std::function<bool()> fn);
    ActionRef& enabled(std::function<bool()> fn);
    ActionRef& group(const std::string& g);
    ActionRef& help(const std::string& text);
    Action& action() { return *a_; }

private:
    Action* a_;
};

class Actions {
public:
    // Adds (or replaces) the action `id`.
    ActionRef add(const std::string& id, const std::string& label, std::function<void()> run);
    Action* find(const std::string& id);
    const Action* find(const std::string& id) const;
    // Runs it (if enabled); false if unknown or disabled.
    bool trigger(const std::string& id);
    // Runs the action bound to this key event, if any.
    bool handleKey(const Event& e);
    // Every action, in the order added.
    const std::vector<std::unique_ptr<Action> >& all() const { return list_; }
    // A help text: one line per action with keys, "key   label", grouped
    // under their group names, in the order added.
    std::string helpText(int keyColumn = 14) const;

private:
    std::vector<std::unique_ptr<Action> > list_;
};

// Fills `menu` from action ids ("-" = a separator) and makes picking an
// item run its action.  Call it each time before opening the menu so labels
// and ✓ marks are current (Toolbar does this by itself).
void fillMenu(Menu& menu, App& app, const std::vector<std::string>& ids);

class Toolbar : public Widget {
public:
    Toolbar();
    // A button for an action (label: the action's, unless given).
    Toolbar& action(const std::string& id, const std::string& label = std::string());
    // An action button that must always stand out (an emergency): bold, on
    // the theme's `bad` colour whatever its state; while the action is
    // checked (or the button is held), inverted: `bad` text on `text`.
    Toolbar& alert(const std::string& id, const std::string& label = std::string());
    // A plain button.
    Toolbar& button(const std::string& label, std::function<void()> run);
    // A drop-down menu of actions ("-" = separator).
    Toolbar& menu(const std::string& label, const std::vector<std::string>& ids);
    // A drop-down menu filled by a function each time it opens.
    Toolbar& menu(const std::string& label, std::function<void(Menu&)> fill);
    void clear();

    int gap;    // columns between items (default 1)
    bool bar;   // one colour side to side behind the items, as a menu bar
                // (default false: each item on its own patch)
    bool wrap;  // onto more rows when narrow (default true); else items that
                // don't fit are hidden

    // Rows needed at this width.
    Extent preferredSize(int availableWidth, int availableHeight) const;
    bool focusable() const { return enabled && !items_.empty(); }
    bool focusOnClick() const { return false; }  // Tab reaches it; clicks keep the keys elsewhere
    void draw(Painter& p, const Theme& t, bool focused);
    bool handle(const Event& e);
    // Runs item `index` (a button) or opens its menu under the item.
    void activate(int index);

private:
    struct Item {
        std::string label;
        std::string actionId;
        std::function<void()> run;
        std::vector<std::string> menuIds;
        std::function<void(Menu&)> fill;
        bool isMenu;
        bool alert;  // drawn in the theme's `bad` colour (alert())
        std::unique_ptr<Menu> popup;
        mutable Rect at;  // local, set when drawn / measured
    };
    void place(int width) const;
    int itemAt(int x, int y) const;
    std::string text(const Item& it) const;
    std::vector<std::unique_ptr<Item> > items_;
    int selected_, pressed_;
    unsigned generation_;  // changes on clear(): items may be gone after a callback
};

}  // namespace ui
}  // namespace gfx

#endif
