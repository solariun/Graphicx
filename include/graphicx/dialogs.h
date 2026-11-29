// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   include/graphicx/dialogs.h
//
//  What this file does
//  -------------------
//  InputDialog: a framed popup asking for one line of text, with a label, a
//  hint or an error line, and clickable [ OK ] / [ Cancel ] buttons.
//
//  Most programs never touch it directly: App::ask() opens one for them,
//  and App::message() / App::confirm() do the same for the message box
//  (Dialog in widgets.h):
//
//      app.ask("Go to", "Frequency:", "100.0", [&](const std::string& s) { tune(s); },
//              "e.g. 7074k or 145.8M",
//              [](const std::string& s) { return valid(s) ? "" : "not a frequency"; });
//      app.confirm("Quit", "Leave without saving?", [&]() { app.quit(); });
//      app.message("Saved", "picture.png written");
//
//  How it fits in
//  --------------
//  A Widget like any other: place() centres it, App::openPopup(dialog,
//  true) shows it modal.  validate (optional) returns an error text that
//  keeps the dialog open, or "" to accept.
// ============================================================================
#ifndef GRAPHICX_DIALOGS_H
#define GRAPHICX_DIALOGS_H

#include <functional>
#include <string>

#include "widgets.h"

namespace gfx {
namespace ui {

class InputDialog : public Widget {
public:
    InputDialog();
    std::string title, label, hint, error;
    TextInput input;
    std::function<void(const std::string&)> onOk;
    std::function<void()> onCancel;
    std::function<std::string(const std::string&)> validate;  // "" = fine

    // Centres itself on `screen`, `width` columns wide (6 rows).
    void place(const Rect& screen, int width = 64);
    bool focusable() const { return true; }
    Extent preferredSize(int availableWidth, int availableHeight) const;
    void draw(Painter& p, const Theme& t, bool focused);
    bool handle(const Event& e);
    // As Enter / OK and Esc / Cancel.
    void accept();
    void cancel();

private:
    int okX_, cancelX_;
};

}  // namespace ui
}  // namespace gfx

#endif
