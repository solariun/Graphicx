// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   include/graphicx/form.h
//
//  What this file does
//  -------------------
//  Form: the fastest way to a settings screen.  Labelled fields, laid out
//  by the form itself, each BOUND to one of the program's variables:
//
//      std::string name = "radio";
//      int port = 8080, mode = 0;
//      double volume = 40;
//      bool enabled = true;
//
//      gfx::ui::Form form;
//      form.separator("Connection")
//          .text("Name", &name)
//          .number("Port", &port, 1, 65535)
//          .choice("Mode", {"Fast", "Safe"}, &mode)
//          .separator("Sound")
//          .slider("Volume", 0, 100, &volume)
//          .check("Enabled", &enabled)
//          .note("Changes apply at once.")
//          .button("Save", [&]() { save(); })
//          .button("Quit", [&]() { app.quit(); });
//      app.add(form);                     // or put it in a layout
//
//  Every edit writes the variable at once (then onChange); refresh() (and,
//  with autoRefresh, every frame) shows variables the program changed.
//  Keys: Tab / Shift+Tab and ↑/↓ move between fields (Tab leaves the form
//  after the last field when other widgets can take the focus); inside a
//  field ←/→ change sliders, numbers and choices, Enter in a text field
//  goes to the next field.  The mouse works on every field; clicking a
//  label focuses its field; the wheel scrolls a form taller than its area.
//
//  How it fits in
//  --------------
//  A Form is ONE widget for the App: it owns the widgets it creates
//  (TextInput, SpinBox, Slider, Toggle, Dropdown, Button from widgets.h and
//  controls.h), gives them bounds in screen cells inside its own bounds
//  (moved by its scrolling), draws them through sub-Painters and forwards
//  events to them with coordinates local to each child; keys go to the
//  focused field.  The children get the Form's App (so Dropdowns open their
//  list and text fields show the cursor); they are never added to the App
//  themselves.  add(label, widget) puts a program-owned widget in the form
//  the same way (do not also add it to the App).
//
//  Contributing
//  ------------
//  * Fields are laid out again on every draw and event (bounds may change).
//  * Binding is per field: `push` (widget edits write the variable) is set
//    up when the field is made; `pull` (variable to widget) is stored and
//    run by refresh().
// ============================================================================
#ifndef GRAPHICX_FORM_H
#define GRAPHICX_FORM_H

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "controls.h"
#include "widgets.h"

namespace gfx {
namespace ui {

class Form : public Widget {
public:
    Form();
    ~Form();

    // ---- fields (each returns *this, so they chain).  `label` is shown in
    // the label column; the variable must outlive the Form.
    // A one-line text field bound to *value.
    Form& text(const std::string& label, std::string* value, const std::string& placeholder = std::string());
    // A text field drawn as • (a password).
    Form& password(const std::string& label, std::string* value, const std::string& placeholder = std::string());
    // A whole number from min to max (a SpinBox), bound to *value.
    Form& number(const std::string& label, int* value, int min, int max, int step = 1);
    // A number with `decimals` digits after the point (a SpinBox).
    Form& number(const std::string& label, double* value, double min, double max, double step = 1, int decimals = 2);
    // A slider from min to max bound to *value (step 0 = smooth, 50 steps
    // per range for the keys; ints use step 1 by default).
    Form& slider(const std::string& label, double min, double max, double* value, double step = 0);
    Form& slider(const std::string& label, int min, int max, int* value, int step = 1);
    // A check box bound to *value.
    Form& check(const std::string& label, bool* value);
    // One of `options` (a Dropdown) bound to the index *value.
    Form& choice(const std::string& label, const std::vector<std::string>& options, int* value);
    // A button.  Consecutive buttons share one row: [ Save ] [ Cancel ];
    // those that do not fit wrap onto the next row.
    Form& button(const std::string& label, std::function<void()> onPress);
    // A section title across the form ("── Title ───"), with an empty row
    // above it unless it is first.  Empty title = a plain line.
    Form& separator(const std::string& title = std::string());
    // A collapsible section: a title row with ▼ (open) or ▶ (closed); a
    // click on it folds or unfolds every field up to the next separator or
    // section.  Closed fields take no rows and no focus.
    //     form.section("Source").check(...)...section("Radio", false)...
    Form& section(const std::string& title, bool open = true);
    // Open or close a section by its title (false if there is none); and
    // whether it is open.
    bool setSectionOpen(const std::string& title, bool open);
    bool sectionOpen(const std::string& title) const;
    // Every collapsible section's title, top to bottom (for "open all" / "close all").
    std::vector<std::string> sectionTitles() const;
    // Called when a click opened or closed a section.
    std::function<void(const std::string& title, bool open)> onSectionToggle;
    // Help text under the fields' column, word-wrapped, dim.
    Form& note(const std::string& text);
    // Any widget (owned by the program), `height` rows, in the field column
    // (or across the whole width when label is empty).  It gets keys first,
    // ↑/↓ included.
    Form& add(const std::string& label, Widget& widget, int height = 1);
    // Removes every field (the widgets the form made are deleted).  Safe
    // from a field's own callback (a "Reset" button rebuilding the form):
    // while the form is handling an event the widgets are deleted when it
    // returns.
    void clear();

    // ---- binding
    // Variables to widgets (fields being edited keep their text).
    void refresh();
    // Called after any field wrote its variable.
    std::function<void()> onChange;
    // The same with the label of the field that changed.
    std::function<void(const std::string& label)> onFieldChange;
    // refresh() before every frame (default true), so variables the program
    // changes show at once; the focused field is skipped while edited.
    bool autoRefresh;

    // ---- look
    int labelWidth;  // label column (0 = longest label + 2)
    int fieldWidth;  // most columns a field gets (0 = all that is left)
    int gap;         // empty rows between fields (default 0)
    Form& setOnChange(std::function<void()> f) { onChange = f; return *this; }
    Form& setLabelWidth(int columns) { labelWidth = columns; return *this; }
    Form& setFieldWidth(int columns) { fieldWidth = columns; return *this; }
    Form& setGap(int rows) { gap = rows; return *this; }
    Form& setAutoRefresh(bool on = true) { autoRefresh = on; return *this; }

    // ---- access
    int fieldCount() const { return static_cast<int>(fields_.size()); }
    // The (first) widget of the field with this label; nullptr if none.  For
    // number: SpinBox, slider: Slider, check: Toggle, choice: Dropdown,
    // text: TextInput, button: Button (cast to change it further).
    Widget* widget(const std::string& label) const;
    // The focused field's widget (nullptr = none).
    Widget* focusedWidget() const { return focus_; }
    // Focuses the field with this label (false if none can take the focus).
    bool focusField(const std::string& label);
    // The first / next focusable widget (Tab order).
    void focusFirst();
    // Rows the fields take at this width (the scrolled content height).
    int contentHeight(int width) const;
    int scroll() const { return scroll_; }

    // Width: labels + the widest field's preferred width (at least 24 for
    // text and sliders); height: every field.
    Extent preferredSize(int availableWidth, int availableHeight) const;
    bool focusable() const;
    void draw(Painter& p, const Theme& t, bool focused);
    bool handle(const Event& e);

private:
    enum Kind { Field_, Buttons_, Separator_, Note_, Custom_ };
    struct Field {
        Kind kind;
        std::string label;
        std::vector<Widget*> widgets;  // one, or several buttons
        int height;                    // rows (Field_ / Custom_)
        std::string text;              // separator title / note
        std::function<void()> pull;    // variable -> widget
        bool fullWidth;                // Custom_ without label
        int fit;                       // field width wanted (0 = all)
        bool section;                  // Separator_: collapsible (section())
        bool open;                     // ... and open
        Rect area;                     // laid out: content cells (before scroll)
    };
    Form(const Form&);
    Form& operator=(const Form&);

    Field& addField(Kind kind, const std::string& label);
    template <class W>
    W& own(W* w);
    void changed(const std::string& label);
    int labelColumns() const;
    int layoutFields(int width) const;  // sets areas; returns height
    int buttonRows(const Field& f, int avail) const;  // a run of buttons, wrapped
    void place();                       // bounds of every child (screen cells)
    void adopt();                       // gives the children the App
    std::vector<Widget*> focusOrder() const;
    const Field* fieldOf(const Widget* w) const;
    void moveFocus(int direction);
    bool otherFocusables() const;
    void scrollToFocus();
    Widget* childAt(int x, int y) const;  // screen cells

    std::vector<std::unique_ptr<Widget> > owned_;
    mutable std::vector<Field> fields_;
    Widget* focus_;
    Widget* capture_;
    int scroll_;
    int viewWidth_;  // content width used by the last layout
    bool bar_;       // scroll bar shown
    int busy_;       // > 0 while handle() / draw() run: clear() defers deletes
    std::vector<std::unique_ptr<Widget> > retired_;  // cleared while busy, deleted after
    struct Busy;
    friend struct Busy;
};

}  // namespace ui
}  // namespace gfx

#endif
