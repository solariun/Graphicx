// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   tests/test_controls.cpp
//
//  What this file does
//  -------------------
//  Self-test of controls.h (Dropdown, PopupList, SpinBox, CheckList,
//  TreeView, KeyValue), form.h (Form: binding both ways, focus order,
//  scrolling, mouse) and the Table sorting / closable Tabs of widgets.h.
//  Everything is driven through TestScreen like a user would:
//
//      gfx::ui::TestScreen screen(app, 60, 20);
//      screen.clickText("Fast");
//      check(mode.selected == 2, "dropdown: click an option picks it");
//
//  Prints PASS / FAIL per check, then "N checks, M failures"; the exit
//  status is nonzero on any failure.
//
//  How it fits in
//  --------------
//  `make test` builds it as bin/test-controls and runs it; offscreen, no
//  terminal needed.
//
//  Contributing
//  ------------
//  One function per widget; each check says what a user would expect.
// ============================================================================
#include <cstdio>
#include <string>
#include <vector>

#include "graphicx/charts.h"
#include "graphicx/controls.h"
#include "graphicx/form.h"
#include "graphicx/layout.h"
#include "graphicx/testing.h"

using namespace gfx;
using namespace gfx::ui;

namespace {

int checks = 0, failures = 0;

void check(bool ok, const std::string& what, const std::string& detail = std::string()) {
    ++checks;
    if (!ok) ++failures;
    std::printf("%s  %s%s%s\n", ok ? "PASS" : "FAIL", what.c_str(), detail.empty() ? "" : "  -- ", detail.c_str());
}

std::string num(double v) {
    char b[64];
    std::snprintf(b, sizeof(b), "%g", v);
    return b;
}

bool sameColor(Rgb a, Rgb b) { return a.r == b.r && a.g == b.g && a.b == b.b; }

// ---------------------------------------------------------------- Dropdown --

void testDropdown() {
    App app;
    std::vector<std::string> opts;
    opts.push_back("Slow");
    opts.push_back("Normal");
    opts.push_back("Fast");
    Dropdown d("Mode", opts, 1);
    int changes = 0, last = -1;
    d.onChange = [&](int i) {
        ++changes;
        last = i;
    };
    d.bounds = rect(2, 1, 24, 1);
    app.add(d);
    TestScreen screen(app, 40, 16);
    check(screen.contains("Mode: [ Normal") && screen.contains("\xE2\x96\xBE ]"), "dropdown: shows \"label: [ value ▾ ]\"", screen.row(1));
    check(d.preferredSize(0, 0).width == 6 + 6 + 6 && d.preferredSize(0, 0).height == 1, "dropdown: preferredSize fits label + longest option",
          num(d.preferredSize(0, 0).width));

    screen.click(10, 1);
    check(d.isOpen() && screen.contains("Fast") && screen.contains("Slow"), "dropdown: a click opens the list with every option");
    int fx, fy;
    check(screen.find("Fast", fx, fy) && fy > 1, "dropdown: the list is placed under the box");
    screen.clickText("Fast");
    check(!d.isOpen() && d.selected == 2 && last == 2 && changes == 1, "dropdown: clicking an option picks it (onChange)", num(d.selected));
    check(app.focused() == &d, "dropdown: the focus comes back after picking");

    screen.key(terminal::KeyUp);
    check(!d.isOpen() && d.selected == 1 && last == 1, "dropdown: Up changes the value while closed");
    screen.key(terminal::KeyEnter);
    check(d.isOpen(), "dropdown: Enter opens the list");
    screen.key(terminal::KeyDown);
    screen.key(terminal::KeyEnter);
    check(!d.isOpen() && d.selected == 2, "dropdown: Down + Enter in the list picks the next option", num(d.selected));
    screen.key(' ');
    screen.type("s");
    screen.key(terminal::KeyEnter);
    check(d.selected == 0, "dropdown: a letter jumps to the option starting with it", num(d.selected));
    screen.key(terminal::KeyEnter);
    screen.key(terminal::KeyDown);
    screen.key(terminal::KeyEscape);
    check(!d.isOpen() && d.selected == 0 && app.focused() == &d, "dropdown: Esc closes without changing the value");
    screen.wheel(10, 1, false);
    check(d.selected == 1, "dropdown: the wheel changes the value", num(d.selected));
    screen.click(10, 1);
    screen.click(35, 14);
    check(!d.isOpen() && d.selected == 1, "dropdown: a click outside closes the list");
    d.select(7);
    check(d.selected == 1 && d.value() == "Normal", "dropdown: select() ignores bad indices; value() is the text");
}

// ------------------------------------------------- Gauge: typed values --

// The row of a TestScreen holding `text` (-1 = none).
int rowOf(TestScreen& screen, const std::string& text) {
    for (int y = 0; y < 30; ++y)
        if (screen.row(y).find(text) != std::string::npos) return y;
    return -1;
}

void testGaugeEdit() {
    App app;
    Gauge g;
    g.setRange(0, 100).setValue(42).setUnits("%").setLabel("Volume");
    int changes = 0;
    double last = -1;
    g.setOnChange([&](double v) {
        ++changes;
        last = v;
    });
    g.bounds = rect(0, 0, 24, 10);
    app.add(g);
    TestScreen screen(app, 30, 12);
    const int row = rowOf(screen, "42%");
    check(row >= 0, "gauge: the value is drawn", screen.text());
    screen.click(12, row);
    screen.type("7");
    check(!g.editing() && g.value == 42, "gauge: not editable by default (a click and typing change nothing)", num(g.value));

    g.setEditable(true);
    screen.click(12, row);
    check(g.editing() && g.editText() == "42", "gauge editable: a click on the value opens it, the number filled in", g.editText());
    screen.key(terminal::KeyBackspace);
    screen.key(terminal::KeyBackspace);
    screen.type("150");
    screen.key(terminal::KeyEnter);
    check(g.editing() && g.value == 42 && changes == 0 && g.editError() == "above 100%" && screen.contains("above 100%"),
          "gauge: 150 refused (above 100%): the value stays, the reason shown, still editing", g.editError());
    screen.key(terminal::KeyEscape);
    check(!g.editing() && g.value == 42 && screen.contains("42%") && screen.contains("Volume"), "gauge: Esc cancels");

    struct Bad {
        const char* typed;
        const char* why;
    } bad[] = {{"-5", "below 0%"}, {"abc", "not a number"}, {"12abc", "not a number"}, {"1e3", "not a number"}, {"1.2.3", "not a number"},
               {"", "not a number"},  {"-", "not a number"},  {"5 dB", "not a number"}};
    int refused = 0;
    for (std::size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        screen.key(terminal::KeyEnter);  // (opens it)
        while (!g.editText().empty()) screen.key(terminal::KeyBackspace);
        screen.type(bad[i].typed);
        screen.key(terminal::KeyEnter);
        if (g.editing() && g.editError() == bad[i].why && g.value == 42) ++refused;
        else std::printf("      \"%s\": %s\n", bad[i].typed, g.editError().c_str());
        screen.key(terminal::KeyEscape);
    }
    check(refused == 8 && changes == 0, "gauge: -5, abc, 12abc, 1e3, 1.2.3, empty, a sign alone, other units: all refused, the value untouched");

    screen.type("75 %");  // (a digit starts afresh; the units, spaced, accepted)
    screen.key(terminal::KeyEnter);
    check(!g.editing() && g.value == 75 && changes == 1 && last == 75 && screen.contains("75%"), "gauge: \"75 %\" taken, onChange once", num(g.value));
    screen.type("33,5");
    screen.key(terminal::KeyEnter);
    check(g.value == 33.5, "gauge: a comma as the point", num(g.value));
    screen.type("100");
    screen.key(terminal::KeyEnter);
    screen.type("0");
    screen.key(terminal::KeyEnter);
    check(g.value == 0 && changes == 4, "gauge: min and max themselves accepted");

    g.setValidator([](double v) { return v == static_cast<int>(v) ? std::string() : std::string("whole numbers only"); });
    screen.type("10.5");
    screen.key(terminal::KeyEnter);
    check(g.editing() && g.editError() == "whole numbers only" && g.value == 0, "gauge: the program's own check refuses 10.5 with its reason");
    screen.key(terminal::KeyBackspace);
    screen.key(terminal::KeyBackspace);
    screen.key(terminal::KeyEnter);
    check(!g.editing() && g.value == 10, "gauge: then 10 is taken", num(g.value));

    // Leaving the field: a valid entry is taken, a refused one dropped.
    Button other("Other");
    other.bounds = rect(0, 11, 10, 1);
    app.add(other);
    screen.type("200");
    screen.key(terminal::KeyTab);
    check(!g.editing() && g.value == 10, "gauge: Tab with a refused entry: dropped, the value stays", num(g.value));
    app.focus(g);
    screen.type("20");
    screen.key(terminal::KeyTab);
    check(!g.editing() && g.value == 20, "gauge: Tab with a valid entry: taken", num(g.value));

    std::string longText(60, '9');
    app.focus(g);
    screen.type(longText);
    check(g.editText().size() == 32, "gauge: at most 32 characters typed");
    screen.key(terminal::KeyEscape);

    Gauge big;  // the number filled in never has an exponent (which check() would refuse)
    big.setRange(0, 100000).setEditable(true).setValue(12345.5);
    big.beginEdit();
    check(big.editText() == "12345.5" && big.commitEdit() && big.value == 12345.5, "gauge: 12345.5 filled in as plain digits and taken back", big.editText());
    big.setValue(-0.0).setRange(-1, 1);
    big.beginEdit();
    check(big.editText() == "0", "gauge: -0 filled in as 0", big.editText());

    Gauge r;  // a range given high to low
    r.setRange(100, 0).setEditable(true).setValue(10);
    r.beginEdit();
    double v = 0;
    check(r.check("50", v).empty() && v == 50 && r.check("150", v) == "above 100", "gauge: a range given high to low still checks 0 ... 100");
}

// ----------------------------------------------------------------- SpinBox --

void testSpinBox() {
    App app;
    SpinBox s("Port", 1, 10, 5);
    int changes = 0;
    s.onChange = [&](double) { ++changes; };
    s.bounds = rect(2, 3, 20, 1);
    app.add(s);
    TestScreen screen(app, 40, 8);
    check(screen.contains("Port:") && screen.row(3).find("5") != std::string::npos, "spinbox: label and value shown", screen.row(3));
    screen.click(21, 3);  // ▶
    check(s.value == 6 && changes == 1, "spinbox: clicking ▶ steps up", num(s.value));
    screen.click(8, 3);  // ◀ right after "Port: "
    check(s.value == 5, "spinbox: clicking ◀ steps down", num(s.value));
    screen.wheel(12, 3, true);
    check(s.value == 6, "spinbox: the wheel steps", num(s.value));
    screen.key(terminal::KeyRight);
    check(s.value == 7, "spinbox: Right steps up", num(s.value));
    screen.key(terminal::KeyEnd);
    screen.key(terminal::KeyRight);
    check(s.value == 10, "spinbox: End = max, and max is a limit", num(s.value));
    screen.key(terminal::KeyHome);
    screen.key(terminal::KeyLeft);
    check(s.value == 1, "spinbox: Home = min, and min is a limit", num(s.value));
    screen.type("42");
    check(s.editing() && s.editText() == "42" && screen.contains("42"), "spinbox: typing shows the edited text");
    screen.key(terminal::KeyEnter);
    check(!s.editing() && s.value == 10, "spinbox: a typed value is limited to max", num(s.value));
    screen.type("3");
    screen.key(terminal::KeyEnter);
    check(s.value == 3, "spinbox: typing a value sets it", num(s.value));
    screen.type("7");
    screen.key(terminal::KeyEscape);
    check(s.value == 3 && !s.editing(), "spinbox: Esc cancels typing", num(s.value));

    SpinBox f("Gain", 0, 1, 0, 0.25);
    f.decimals = 2;
    f.stepBy(1);
    check(f.value == 0.25 && f.text() == "0.25", "spinbox: decimals and fractional steps", f.text());
    f.set(0.333);
    check(f.value == 0.33, "spinbox: values are rounded to decimals", num(f.value));
    f.setWrap(true).set(1);
    f.stepBy(1);
    check(f.value == 0, "spinbox: wrap goes from max to min", num(f.value));
    f.format = [](double v) { return num(v * 100) + " %"; };
    f.set(0.5);
    check(f.text() == "50 %", "spinbox: a format function gives the text", f.text());
    check(s.preferredSize(0, 0).width == 6 + 2 + 4, "spinbox: preferredSize", num(s.preferredSize(0, 0).width));
}

// --------------------------------------------------------------- CheckList --

void testCheckList() {
    App app;
    CheckList list;
    list.add("Alpha").add("Beta", true).add("Gamma");
    int lastIndex = -1;
    bool lastState = false;
    list.onChange = [&](int i, bool c) {
        lastIndex = i;
        lastState = c;
    };
    list.bounds = rect(0, 0, 20, 3);
    app.add(list);
    TestScreen screen(app, 30, 6);
    check(screen.contains("[\xE2\x9C\x94] Beta") && screen.contains("[ ] Alpha"), "checklist: boxes drawn, checked shows ✔", screen.row(1));
    screen.key(' ');
    check(list.isChecked(0) && lastIndex == 0 && lastState, "checklist: Space toggles the selected item (onChange)");
    screen.key(terminal::KeyDown);
    screen.key(terminal::KeyEnter);
    check(!list.isChecked(1) && lastIndex == 1 && !lastState, "checklist: Down then Enter toggles the next item");
    screen.clickText("Gamma");
    check(list.isChecked(2) && list.selected == 2, "checklist: a click toggles and selects the item");
    std::vector<int> c = list.checkedIndices();
    check(c.size() == 2 && c[0] == 0 && c[1] == 2, "checklist: checkedIndices()");
    list.items[1].disabled = true;
    list.toggle(1);
    check(!list.isChecked(1), "checklist: disabled items do not toggle");
    for (int i = 0; i < 10; ++i) list.add("Item " + num(i));
    screen.key(terminal::KeyEnd);
    check(list.selected == 12 && screen.contains("Item 9"), "checklist: End scrolls to the last item");
    check(list.preferredSize(0, 0).height == 13, "checklist: preferredSize height = items", num(list.preferredSize(0, 0).height));
}

// ---------------------------------------------------------------- TreeView --

void testTreeView() {
    App app;
    TreeView tree;
    tree.root.add("Fruit").leaf("Apple").leaf("Pear");
    tree.root.add("Veg", 7, "veg").add("Leafy", 8, "leafy").leaf("Kale");
    std::string activated, selectedLabel;
    int toggles = 0;
    tree.onActivate = [&](TreeNode& n) { activated = n.label; };
    tree.onSelect = [&](TreeNode& n) { selectedLabel = n.label; };
    tree.onToggle = [&](TreeNode&) { ++toggles; };
    tree.bounds = rect(0, 0, 30, 10);
    app.add(tree);
    TestScreen screen(app, 40, 12);
    check(screen.contains("\xE2\x96\xB8 Fruit") && screen.contains("\xE2\x96\xB8 Veg") && !screen.contains("Apple"),
          "tree: collapsed nodes show ▸ and hide children", screen.row(0));
    screen.key(terminal::KeyDown);
    check(tree.selectedNode() && tree.selectedNode()->label == "Fruit" && selectedLabel == "Fruit", "tree: Down selects the first node");
    screen.key(terminal::KeyRight);
    check(tree.root.child(0).expanded && screen.contains("Apple") && screen.contains("\xE2\x96\xBE Fruit") && toggles == 1,
          "tree: Right expands (▾, children shown, onToggle)");
    screen.key(terminal::KeyRight);
    check(tree.selectedNode()->label == "Apple", "tree: Right on an expanded node goes to its first child");
    screen.key(terminal::KeyLeft);
    check(tree.selectedNode()->label == "Fruit", "tree: Left on a leaf goes to the parent");
    screen.key(terminal::KeyLeft);
    check(!tree.root.child(0).expanded && !screen.contains("Apple"), "tree: Left collapses");
    screen.key(terminal::KeyEnter);
    check(activated == "Fruit", "tree: Enter activates");
    int vx, vy;
    screen.find("Veg", vx, vy);
    screen.click(vx - 2, vy);  // the ▸
    check(tree.root.child(1).expanded && screen.contains("Leafy"), "tree: a click on ▸ expands");
    screen.clickText("Leafy");
    check(tree.selectedNode()->label == "Leafy", "tree: a click on a label selects it");
    screen.clickText("Leafy");
    check(activated == "Leafy", "tree: a click on the selected node activates it");
    TreeNode* kale = tree.root.find("leafy") ? &tree.root.find("leafy")->child(0) : 0;
    check(kale && kale->path() == "Veg/Leafy/Kale" && kale->depth() == 3 && tree.root.findId(7) == &tree.root.child(1),
          "tree: find, findId, path and depth");
    tree.root.child(1).expanded = false;
    tree.select(kale);
    screen.frame();
    check(tree.root.child(1).expanded && tree.root.child(1).child(0).expanded && screen.contains("Kale"),
          "tree: select() expands the parents so the node shows");
    check(tree.preferredSize(0, 0).height == static_cast<int>(tree.visibleNodes().size()), "tree: preferredSize height = rows shown");
    tree.root.child(1).expanded = false;
    screen.frame();
    check(tree.selectedNode() == &tree.root.child(1), "tree: a hidden selection moves to its shown ancestor");
}

// ---------------------------------------------------------------- KeyValue --

void testKeyValue() {
    App app;
    KeyValue kv;
    kv.add("Host", "radio.local").add("Status", "online", Tone::Good).add("Notes", "a long value that has to wrap over lines");
    kv.bounds = rect(1, 1, 30, 8);
    app.add(kv);
    TestScreen screen(app, 40, 10);
    int hx = 0, hy = 0, sx = 0, sy = 0, nx = 0, ny = 0;
    bool found = screen.find("radio.local", hx, hy) && screen.find("online", sx, sy) && screen.find("a long", nx, ny);
    check(found && hx == sx && sx == nx && hx == 1 + kv.valueColumn() && hx == 1 + 6 + 2, "keyvalue: values start in one aligned column",
          num(hx) + " " + num(sx) + " " + num(nx));
    check(found && sameColor(screen.at(sx, sy).fg, app.theme().good), "keyvalue: a Good tone uses the theme's good colour");
    int wx, wy;
    check(screen.find("lines", wx, wy) && wy > ny && screen.row(wy).substr(0, 9).find_first_not_of(' ') == std::string::npos,
          "keyvalue: long values wrap under their own column", screen.row(ny + 1));
    Extent e = kv.preferredSize(30, 0);
    check(e.height == 4, "keyvalue: preferredSize counts wrapped lines", num(e.height));
    kv.set("Status", "offline", Tone::Bad);
    screen.frame();
    check(kv.value("Status") == "offline" && screen.contains("offline") && kv.entries.size() == 3, "keyvalue: set() changes a value in place");
}

// -------------------------------------------------------------------- Form --

// A password field: what is typed is kept, • is drawn.
void testFormPassword() {
    App app;
    Form f;
    std::string user = "admin", pass;
    f.text("User", &user).password("Password", &pass);
    f.bounds = rect(0, 0, 40, 6);
    app.add(f);
    TestScreen screen(app, 44, 8);
    screen.clickText("Password");
    screen.type("s3cret");
    check(pass == "s3cret", "form: the password typed is kept", pass);
    check(!screen.contains("s3cret") && screen.contains("\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2") &&
              screen.contains("admin"),
          "form: a password is drawn as dots, other fields as they are", screen.text());
}

// A prompt reused: after a long text scrolled the field, a short new one
// must show (not stay scrolled out of sight).
void testTextInputSetTextScroll() {
    App app;
    TextInput in;
    in.bounds = rect(0, 0, 10, 1);
    app.add(in);
    TestScreen screen(app, 12, 2);
    in.setText("a-very-long-file-name.wav");
    screen.frame();
    in.setText("1.840.000");
    screen.frame();
    check(screen.contains("1.840.000"), "text input: a short text after a long one shows", screen.text());
}

void testForm() {
    App app;
    std::string name = "radio";
    int port = 8080, mode = 0, level = 3;
    double volume = 40;
    bool enabled = true;
    int saves = 0, changes = 0;
    std::string lastField;
    std::vector<std::string> modes;
    modes.push_back("Fast");
    modes.push_back("Safe");
    modes.push_back("Eco");
    Form form;
    form.separator("Connection")
        .text("Name", &name)
        .number("Port", &port, 1, 65535)
        .choice("Mode", modes, &mode)
        .separator("Sound")
        .slider("Volume", 0, 100, &volume)
        .slider("Level", 0, 10, &level)
        .check("Enabled", &enabled)
        .note("Changes apply at once.")
        .button("Save", [&]() { ++saves; })
        .button("Close", [&]() {});
    form.onFieldChange = [&](const std::string& l) {
        ++changes;
        lastField = l;
    };
    form.bounds = rect(0, 0, 50, 20);
    app.add(form);
    TestScreen screen(app, 50, 20);
    check(screen.contains("Connection") && screen.contains("Name") && screen.contains("radio") && screen.contains("8080") &&
              screen.contains("[ Save ] [ Close ]"),
          "form: labels, values, separators and a button row are shown");
    Widget* nameW = form.widget("Name");
    Widget* portW = form.widget("Port");
    check(nameW && portW && nameW->bounds.x == portW->bounds.x && nameW->bounds.x == 9, "form: fields line up after the label column",
          nameW ? num(nameW->bounds.x) : "none");
    check(app.focused() == &form && form.focusedWidget() == nameW, "form: the first field has the focus");
    screen.type("X");
    check(name == "radioX" && changes == 1 && lastField == "Name", "form: typing writes the string variable at once (onFieldChange)", name);
    screen.key(terminal::KeyTab);
    check(form.focusedWidget() == portW, "form: Tab moves to the next field");
    screen.key(terminal::KeyRight);
    check(port == 8081, "form: Right in a number field changes the int variable", num(port));
    screen.key(terminal::KeyDown);
    check(form.focusedWidget() == form.widget("Mode"), "form: Down moves to the next field");
    screen.key(terminal::KeyRight);
    check(mode == 1, "form: Right in a choice changes the index variable", num(mode));
    screen.key(terminal::KeyDown);
    screen.key(terminal::KeyRight);
    check(volume > 40, "form: Right in a slider changes the double variable", num(volume));
    screen.key(terminal::KeyDown);
    screen.key(terminal::KeyRight);
    check(level == 4, "form: an int slider steps by 1", num(level));
    screen.key(terminal::KeyDown);
    screen.key(' ');
    check(!enabled, "form: Space toggles the bool variable");
    screen.key(terminal::KeyBackTab);
    check(form.focusedWidget() == form.widget("Level"), "form: Shift+Tab moves back");
    screen.key(terminal::KeyUp);
    screen.key(terminal::KeyUp);
    screen.key(terminal::KeyUp);
    screen.key(terminal::KeyUp);
    screen.key(terminal::KeyUp);
    check(form.focusedWidget() == nameW, "form: Up stops at the first field");
    screen.key(terminal::KeyEnter);
    check(form.focusedWidget() == portW, "form: Enter in a text field goes to the next field");

    // Variables -> widgets.
    name = "changed";
    port = 1234;
    enabled = true;
    screen.frame();
    check(screen.contains("changed") && screen.contains("[\xE2\x9C\x94]"), "form: changed variables show on the next frame (autoRefresh)");
    check(!screen.contains("1234"), "form: the focused field is not overwritten while edited");
    form.refresh();
    screen.frame();
    check(screen.contains("1234"), "form: refresh() reads every variable");

    // Mouse.
    Widget* check1 = form.widget("Enabled");
    screen.click(check1->bounds.x + 1, check1->bounds.y);
    check(!enabled && form.focusedWidget() == check1, "form: a click on the check box toggles it and focuses it");
    Widget* modeW = form.widget("Mode");
    screen.click(modeW->bounds.x + 3, modeW->bounds.y);
    Dropdown* dd = dynamic_cast<Dropdown*>(modeW);
    check(dd && dd->isOpen() && screen.contains("Eco"), "form: a click opens a choice's list (child gets the App)");
    screen.clickText("Eco");
    check(mode == 2 && app.focused() == &form, "form: picking from the list writes the variable; focus back on the form", num(mode));
    screen.clickText("Save");
    check(saves == 1, "form: a click on a button presses it");
    screen.clickText("Volume");
    check(form.focusedWidget() == form.widget("Volume"), "form: a click on a label focuses its field");

    Extent pe = form.preferredSize(50, 0);
    check(pe.height == form.contentHeight(50) && pe.height == 11, "form: preferredSize height = the fields", num(pe.height));

    // Scrolling in a short area.
    form.bounds = rect(0, 0, 50, 5);
    form.focusFirst();
    screen.frame();
    check(form.scroll() == 0, "form: starts at the top");
    for (int i = 0; i < 6; ++i) screen.key(terminal::KeyTab);
    Widget* f = form.focusedWidget();
    check(form.scroll() > 0 && f && f->bounds.y >= 0 && f->bounds.bottom() <= 5, "form: Tab scrolls the focused field into view",
          num(form.scroll()));
    screen.wheel(10, 2, true);
    screen.wheel(10, 2, true);
    screen.wheel(10, 2, true);
    check(form.scroll() == 0, "form: the wheel scrolls", num(form.scroll()));

    // Tab leaves the form when another widget can take the focus.
    Button other("Other");
    other.bounds = rect(0, 10, 10, 1);
    app.add(other);
    form.bounds = rect(0, 0, 50, 9);
    form.focusField("Close");
    screen.frame();
    screen.key(terminal::KeyTab);
    check(app.focused() == &other, "form: Tab after the last field moves on to the next widget");
    screen.key(terminal::KeyTab);
    check(app.focused() == &form && form.focusedWidget() == nameW, "form: coming back with Tab starts at the first field");
}

// ------------------------------------------------------------------- Table --

// More rows than fit: a scroll bar; the wheel scrolls away from the
// selection (it is not pulled back); a click on the bar's bottom shows the end.
void testTableScroll() {
    App app;
    Table t;
    t.addColumn("Row", 10);
    for (int i = 0; i < 40; ++i) t.rows.push_back(std::vector<std::string>(1, "row" + num(i)));
    t.bounds = rect(0, 0, 20, 10);  // 7 rows under the header
    app.add(t);
    TestScreen screen(app, 24, 12);
    check(screen.row(2).find("\xE2\x96\x88") != std::string::npos && screen.row(8).find("\xE2\x94\x82") != std::string::npos,
          "table: a scroll bar when the rows do not fit (thumb at the top)", screen.text());
    t.selected = 0;
    screen.wheel(5, 5, true);  // (drawn with the selection in view)
    for (int k = 0; k < 3; ++k) screen.wheel(5, 5, false);
    check(!screen.contains("row0 ") && screen.contains("row9"), "table: the wheel scrolls away from the selection", screen.text());
    screen.click(18, 8);  // the bar's last row
    check(screen.contains("row39") && !screen.contains("row30"), "table: a click on the bar's end shows the last rows", screen.text());
    Table few;
    few.addColumn("Row", 10);
    few.rows.push_back(std::vector<std::string>(1, "only"));
    few.bounds = rect(0, 0, 20, 10);
    App app2;
    app2.add(few);
    TestScreen s2(app2, 24, 12);
    check(s2.row(2).find("\xE2\x96\x88") == std::string::npos, "table: no scroll bar when everything fits");
}

void testTable() {
    App app;
    Table t;
    t.addColumn("Name", 10);
    t.addColumn("Size", 8, Align::Right);
    std::vector<std::string> r;
    r.push_back("b");
    r.push_back("10");
    t.rows.push_back(r);
    r[0] = "a";
    r[1] = "9";
    t.rows.push_back(r);
    r[0] = "c";
    r[1] = "100";
    t.rows.push_back(r);
    t.selected = 0;  // "b"
    int sortedBy = -2;
    bool asc = false;
    t.onSort = [&](int c, bool a) {
        sortedBy = c;
        asc = a;
    };
    t.bounds = rect(0, 0, 24, 8);
    app.add(t);
    TestScreen screen(app, 30, 10);
    screen.clickText("Size");
    check(t.sortColumn == 1 && t.rows[0][1] == "9" && t.rows[1][1] == "10" && t.rows[2][1] == "100", "table: a header click sorts (numbers by value)",
          t.rows[0][1] + "," + t.rows[1][1] + "," + t.rows[2][1]);
    check(sortedBy == 1 && asc && screen.contains("\xE2\x96\xB2"), "table: onSort called; ▲ shows the sorted column");
    check(t.selected == 1 && t.rows[1][0] == "b", "table: the selection follows its row", num(t.selected));
    screen.clickText("Size");
    check(!t.sortAscending && t.rows[0][1] == "100" && screen.contains("\xE2\x96\xBC"), "table: clicking again reverses (▼)");
    screen.clickText("Name");
    check(t.sortColumn == 0 && t.rows[0][0] == "a" && t.rows[2][0] == "c", "table: another header sorts by it");
    r[0] = "0";
    r[1] = "1";
    t.rows.push_back(r);
    screen.frame();
    check(t.rows[0][0] == "0", "table: rows added later are kept sorted");
    screen.key('>');
    check(t.sortColumn == 1, "table: '>' moves the sort to the next column");
    screen.key('/');
    check(t.sortColumn == 1 && !t.sortAscending, "table: '/' reverses the order");
    t.columns[0].sortable = false;
    screen.clickText("Name");
    check(t.sortColumn == 1, "table: a column that is not sortable ignores clicks");
    t.setColumnWidth(0, -1);
    std::vector<Rect> cr = t.columnRects();
    check(cr.size() == 2 && cr[0].width == 6, "table: width -1 fits the widest text (title + indicator)", num(cr[0].width));
    check(t.preferredSize(0, 0).height == 1 + 4 + 2, "table: preferredSize height = header + rows + frame");
}

// -------------------------------------------------------------------- Tabs --

void testTabs() {
    App app;
    Tabs tabs;
    tabs.tabs.push_back("One");
    tabs.tabs.push_back("Two");
    tabs.tabs.push_back("Three");
    tabs.closable = true;
    tabs.selected = 2;
    int closed = -1, changed = -1;
    tabs.onClose = [&](int i) { closed = i; };
    tabs.onChange = [&](int i) { changed = i; };
    tabs.bounds = rect(0, 0, 40, 2);
    app.add(tabs);
    TestScreen screen(app, 40, 4);
    check(screen.contains(" One \xC3\x97   Two \xC3\x97   Three \xC3\x97"), "tabs: closable tabs show a ×", screen.row(0));
    int x, y;
    screen.find("Two \xC3\x97", x, y);
    screen.click(x + 4, y);
    check(tabs.tabs.size() == 2 && tabs.tabs[1] == "Three" && closed == 1, "tabs: a click on × closes that tab (onClose)");
    check(tabs.selected == 1 && tabs.tabs[static_cast<size_t>(tabs.selected)] == "Three", "tabs: the selection stays on its tab",
          num(tabs.selected));
    screen.clickText("One");
    check(tabs.selected == 0 && changed == 0, "tabs: a click on a name still selects it");
    screen.key('w', false, true);
    check(tabs.tabs.size() == 1 && tabs.tabs[0] == "Three" && closed == 0 && changed == 0, "tabs: Ctrl+W closes the selected tab");
    tabs.removeOnClose = false;
    closed = -1;
    screen.key(terminal::KeyDelete);
    check(tabs.tabs.size() == 1 && closed == 0, "tabs: removeOnClose = false leaves removing to the program");
    tabs.closable = false;
    screen.frame();
    check(!screen.contains("\xC3\x97"), "tabs: not closable = no ×");
}

}  // namespace

// Buttons that do not fit one row wrap onto the next (never cut off).
void testFormButtonWrap() {
    App app;
    Form form;
    int pressed = 0;
    form.button("Add here", [&]() { ++pressed; })
        .button("Edit", [&]() { ++pressed; })
        .button("Remove", [&]() { ++pressed; })
        .button("Import", [&]() { ++pressed; });
    form.bounds = rect(0, 0, 20, 8);
    app.add(form);
    TestScreen screen(app, 20, 8);
    const Widget* add = form.widget("Add here");
    const Widget* remove = form.widget("Remove");
    const Widget* import = form.widget("Import");
    check(add && remove && import && add->bounds.y == 0 && remove->bounds.y > add->bounds.y && import->bounds.y > add->bounds.y,
          "form: a run of buttons wider than the form wraps onto new rows");
    bool whole = true;
    const char* labels[] = {"Add here", "Edit", "Remove", "Import"};
    for (int i = 0; i < 4; ++i) {
        const Widget* w = form.widget(labels[i]);
        whole = whole && w && w->bounds.width == w->preferredSize(20, 1).width && w->bounds.right() <= 20;
    }
    check(whole, "form: every wrapped button keeps its full width inside the form");
    check(form.contentHeight(20) >= 3 && form.contentHeight(80) == 1, "form: the height counts the wrapped rows (one row when wide)");
    check(screen.contains("[ Remove ]") && screen.contains("[ Import ]"), "form: the wrapped buttons are drawn whole");
    check(screen.clickText("Import") && pressed == 1, "form: a wrapped button still answers a click");
}

void testFormSections() {
    App app;
    bool agc = false, bias = false, stereo = true;
    int rate = 1;
    std::vector<std::string> rates;
    rates.push_back("1.024 MS/s");
    rates.push_back("2.048 MS/s");
    Form form;
    int toggles = 0;
    std::string lastTitle;
    form.section("Source")
        .choice("Sample rate", rates, &rate)
        .check("RTL AGC", &agc)
        .check("Bias T", &bias)
        .section("Radio", false)
        .check("Stereo", &stereo);
    form.onSectionToggle = [&](const std::string& title, bool) {
        ++toggles;
        lastTitle = title;
    };
    form.bounds = rect(0, 0, 40, 12);
    app.add(form);
    TestScreen screen(app, 40, 12);
    check(screen.contains("\xE2\x96\xBC Source") && screen.contains("\xE2\x96\xB6 Radio"), "section: open shows \xE2\x96\xBC, closed \xE2\x96\xB6");
    check(screen.contains("RTL AGC") && !screen.contains("Stereo"), "section: a closed section's fields are not shown");
    check(form.widget("Stereo") && form.widget("Stereo")->bounds.empty(), "section: a closed field takes no room (empty bounds)");
    const int openHeight = form.contentHeight(40);
    check(screen.clickText("Radio") && form.sectionOpen("Radio") && screen.contains("Stereo") && toggles == 1 && lastTitle == "Radio",
          "section: a click on its title opens it (onSectionToggle)");
    check(form.contentHeight(40) == openHeight + 1, "section: opening adds its rows");
    check(screen.clickText("Source") && !form.sectionOpen("Source") && !screen.contains("RTL AGC") && screen.contains("Stereo"),
          "section: a click closes it again; the next section moves up");
    // Keys never reach a closed field.
    form.focusField("Stereo");
    for (int i = 0; i < 6; ++i) {
        screen.key(terminal::KeyTab);
        check(form.focusedWidget() != form.widget("RTL AGC") && form.focusedWidget() != form.widget("Bias T"),
              "section: Tab skips the fields of a closed section");
    }
    check(form.setSectionOpen("Source", true) && form.sectionOpen("Source") && !form.setSectionOpen("Nope", true),
          "section: setSectionOpen by title (false for an unknown one)");
    screen.frame();
    check(screen.contains("RTL AGC"), "section: opened by the program, shown again");
    form.separator("Plain");
    check(!form.sectionOpen("Plain") && !form.setSectionOpen("Plain", false), "section: a plain separator is not a section");
    const std::vector<std::string> titles = form.sectionTitles();
    check(titles.size() == 2 && titles[0] == "Source" && titles[1] == "Radio", "section: sectionTitles, top to bottom, plain separators left out");
}

void testButtonUnpadded() {
    App app;
    Button minus("[-]");
    minus.brackets = false;
    minus.padded = false;
    int presses = 0;
    minus.onPress = [&]() { ++presses; };
    check(minus.preferredSize(80, 1).width == 3, "button: unpadded, as wide as its label");
    minus.bounds = rect(2, 0, 3, 1);
    app.add(minus);
    TestScreen screen(app, 10, 2);
    check(screen.row(0).find("[-]") == 2, "button: unpadded label in 3 columns", screen.row(0));
    app.clearFocus();  // (idle: not the focus colour)
    screen.frame();
    const Rgb plainBg = screen.at(2, 0).bg;
    minus.solid = true;
    screen.frame();
    check(!(screen.at(2, 0).bg == plainBg) && !(screen.at(2, 0).bg == app.theme().panel), "button: solid has its own colour when idle");
    screen.click(3, 0);
    check(presses == 1, "button: unpadded still clicks");
}

int main() {
    testDropdown();
    testButtonUnpadded();
    testSpinBox();
    testGaugeEdit();
    testCheckList();
    testTreeView();
    testKeyValue();
    testForm();
    testFormButtonWrap();
    testFormSections();
    testTable();
    testTableScroll();
    testFormPassword();
    testTextInputSetTextScroll();
    testTabs();
    std::printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
