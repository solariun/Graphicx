// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   src/dialogs.cpp
//
//  What this file does
//  -------------------
//  InputDialog (dialogs.h) and the App's services that are not about
//  widgets themselves: run() with its own session, the fixed screen size,
//  time and timers, notices (and the toast), the layout tree, actions and
//  the ready-made dialogs (message, ask, confirm).
//
//  How it fits in
//  --------------
//  App's widget routing and drawing are in widgets.cpp; App::frame() calls
//  runTimers(), applies the layout and draws the toast when no StatusBar
//  showed the notice.
//
//  Contributing
//  ------------
//  Keep the dialogs keyboard- and mouse-complete (every button clickable).
//  runTimers() looks each due timer up again right before running a copy
//  of its action: actions may add, cancel or re-schedule any timer.
//  ~App() detaches every widget it knew (known_): keep it that way.
// ============================================================================
#include "graphicx/dialogs.h"

#include <algorithm>
#include <ctime>

#include "graphicx/actions.h"
#include "graphicx/layout.h"

namespace gfx {
namespace ui {

using terminal::EventType;
using terminal::MouseAction;
using terminal::MouseButton;

namespace {

double monotonic() {
    timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec * 1e-9;
}

}  // namespace

// ------------------------------------------------------------- InputDialog --

InputDialog::InputDialog() : okX_(0), cancelX_(0) {
    input.maxLength = 200;
    input.onSubmit = [this](const std::string&) { accept(); };
    input.onCancel = [this]() { cancel(); };
}

void InputDialog::place(const Rect& screen, int width) {
    width = std::max(30, std::min(width, screen.width - 2));
    bounds = centered(screen, width, 6);
}

Extent InputDialog::preferredSize(int availableWidth, int) const { return extent(std::min(64, availableWidth), 6); }

void InputDialog::accept() {
    if (validate) {
        error = validate(input.text);
        if (!error.empty()) return;
    }
    error.clear();
    std::function<void(const std::string&)> ok = onOk;  // the callback may reuse this dialog
    const std::string text = input.text;
    if (app()) app()->closePopup(*this);
    if (ok) ok(text);
}

void InputDialog::cancel() {
    std::function<void()> c = onCancel;
    error.clear();
    if (app()) app()->closePopup(*this);
    if (c) c();
}

void InputDialog::draw(Painter& p, const Theme& t, bool) {
    p.panel(p.bounds(), t.focus, t.panel, Border::Double, title.empty() ? title : " " + title + " ");
    int lw = label.empty() ? 0 : columns(label) + 1;
    if (lw) p.text(2, 2, label, t.text);
    Painter in = p.sub(rect(2 + lw, 2, std::max(1, p.width() - 4 - lw), 1));
    input.draw(in, t, true);
    if (app()) app()->setCursor(bounds.x + 2 + lw + static_cast<int>(input.cursor()), bounds.y + 2);
    if (!error.empty()) p.text(rect(2, 3, p.width() - 4, 1), error, t.bad, Align::Left);
    else p.text(rect(2, 3, p.width() - 4, 1), hint.empty() ? std::string("Enter accepts, Esc cancels") : hint, t.dim, Align::Left);
    cancelX_ = p.width() - 2 - 10;
    okX_ = cancelX_ - 1 - 6;
    p.text(okX_, 4, "[ OK ]", t.accentText, t.accent, Bold);
    p.text(cancelX_, 4, "[ Cancel ]", t.text, lerp(t.panel, t.text, 0.12));
}

bool InputDialog::handle(const Event& e) {
    if (e.type == EventType::Mouse) {
        if (e.button == MouseButton::Left && e.action == MouseAction::Release && e.y == 4) {
            if (e.x >= okX_ && e.x < okX_ + 6) accept();
            else if (e.x >= cancelX_ && e.x < cancelX_ + 10) cancel();
        } else if (e.y == 2) {
            Event local = e;
            local.x -= 2 + (label.empty() ? 0 : columns(label) + 1);
            local.y = 0;
            input.handle(local);  // place the cursor
        }
        return true;
    }
    return input.handle(e) || e.type == EventType::Key;  // modal: keys stay here
}

// ------------------------------------------------------------ App services --

App::~App() {
    // Widgets may outlive the App: make sure none keeps a pointer to it
    // (Widget::~Widget would call remove() on a destroyed App).
    for (size_t i = 0; i < known_.size(); ++i) known_[i]->app_ = 0;
    known_.clear();
    widgets_.clear();
    popups_.clear();
    modal_.clear();
    focusBefore_.clear();
    focus_ = capture_ = 0;
}

void App::run(int fps, std::function<void()> onTick) {
    terminal::Session session;
    session.enableMouse(true, mouseMotion);
    display_.invalidate();
    run(session, fps, onTick);
}

void App::setLayout(const Layout& root) {
    std::vector<Widget*> ws;
    root.widgets(ws);
    // Widgets of a previous tree that are not in the new one leave the App.
    if (layout_) {
        std::vector<Widget*> old;
        layout_->widgets(old);
        for (size_t i = 0; i < old.size(); ++i)
            if (std::find(ws.begin(), ws.end(), old[i]) == ws.end()) remove(*old[i]);
    }
    layout_.reset(new Layout(root));
    for (size_t i = 0; i < ws.size(); ++i) add(*ws[i]);
    needLayout_ = true;
}

void App::setScreenSize(int columns, int rows) {
    fixedColumns_ = std::max(0, columns);
    fixedRows_ = std::max(0, rows);
    needLayout_ = true;
}

Rect App::screen() const {
    if (fixedColumns_ > 0 && fixedRows_ > 0) return rect(0, 0, fixedColumns_, fixedRows_);
    terminal::Size s = terminal::size();
    return rect(0, 0, s.columns, s.rows);
}

double App::now() const { return timeSource_ ? timeSource_() : monotonic(); }

void App::setTimeSource(std::function<double()> source) {
    // Timers already set keep their time left on the new clock.
    const double before = now();
    timeSource_ = source;
    const double shift = now() - before;
    for (size_t i = 0; i < timers_.size(); ++i) timers_[i].due += shift;
}

int App::every(double seconds, std::function<void()> action) {
    Timer t = {++nextTimer_, now() + std::max(0.001, seconds), std::max(0.001, seconds), action};
    timers_.push_back(t);
    return t.id;
}

int App::after(double seconds, std::function<void()> action) {
    Timer t = {++nextTimer_, now() + std::max(0.0, seconds), 0, action};
    timers_.push_back(t);
    return t.id;
}

void App::cancelTimer(int id) {
    for (size_t i = 0; i < timers_.size(); ++i)
        if (timers_[i].id == id) {
            timers_.erase(timers_.begin() + static_cast<long>(i));
            return;
        }
}

void App::runTimers() {
    const double t = now();
    // The ids due now, first; each one is looked up again just before it
    // runs, so an action may add, cancel (even a due one) or re-schedule
    // timers safely, and a timer cancelled by an earlier action never runs.
    std::vector<int> due;
    for (size_t i = 0; i < timers_.size(); ++i)
        if (timers_[i].due <= t) due.push_back(timers_[i].id);
    for (size_t k = 0; k < due.size(); ++k) {
        size_t i = 0;
        while (i < timers_.size() && timers_[i].id != due[k]) ++i;
        if (i == timers_.size()) continue;  // cancelled meanwhile
        std::function<void()> action = timers_[i].action;  // a copy: the list may change
        if (timers_[i].period > 0) timers_[i].due = std::max(timers_[i].due + timers_[i].period, t);
        else timers_.erase(timers_.begin() + static_cast<long>(i));
        if (action) action();
    }
}

void App::notify(const std::string& text, double seconds, Tone tone) {
    notice_ = text;
    noticeUntil_ = now() + std::max(0.1, seconds);
    noticeTone_ = tone;
}

bool App::noticeActive() const { return !notice_.empty() && now() < noticeUntil_; }

void App::drawToast(Painter& screen) {
    if (!noticeActive() || noticeShown_) return;
    const Rect s = screen.bounds();
    const int w = std::min(s.width - 2, columns(notice_) + 4);
    if (w < 6 || s.height < 4) return;
    const Rect r = rect(s.right() - w - 1, s.bottom() - 4, w, 3);
    Rgb edge = noticeTone_ == Tone::Bad ? theme_.bad : noticeTone_ == Tone::Warn ? theme_.warn
             : noticeTone_ == Tone::Good ? theme_.good : theme_.accent;
    screen.shadow(r);
    screen.panel(r, edge, theme_.panel, Border::Rounded, std::string());
    screen.text(rect(r.x + 2, r.y + 1, r.width - 4, 1), notice_, theme_.text, Align::Left);
}

Actions& App::actions() {
    if (!actions_) actions_.reset(new Actions());
    return *actions_;
}

bool App::trigger(const std::string& id) { return actions().trigger(id); }

void App::message(const std::string& title, const std::string& text, std::function<void()> onClose) {
    if (!messageDialog_) messageDialog_.reset(new Dialog());
    Dialog& d = *messageDialog_;
    d.title = title;
    d.message = text;
    d.buttons.assign(1, "OK");
    d.selected = 0;
    d.onClose = [onClose](int) {
        if (onClose) onClose();
    };
    d.place(screen(), std::min(76, std::max(40, columns(text) + 6)));
    openPopup(d, true);
}

void App::ask(const std::string& title, const std::string& label, const std::string& initial,
              std::function<void(const std::string&)> onOk, const std::string& hint,
              std::function<std::string(const std::string&)> validate) {
    if (!askDialog_) askDialog_.reset(new InputDialog());
    InputDialog& d = *askDialog_;
    d.title = title;
    d.label = label;
    d.hint = hint;
    d.error.clear();
    d.onOk = onOk;
    d.onCancel = std::function<void()>();
    d.validate = validate;
    d.input.setText(initial);
    d.place(screen());
    openPopup(d, true);
}

void App::confirm(const std::string& title, const std::string& text, std::function<void()> onYes, const std::string& yes,
                  const std::string& no) {
    if (!confirmDialog_) confirmDialog_.reset(new Dialog());
    Dialog& d = *confirmDialog_;
    d.title = title;
    d.message = text;
    d.buttons.clear();
    d.buttons.push_back(yes);
    d.buttons.push_back(no);
    d.selected = 1;  // the safe answer
    d.onClose = [onYes](int b) {
        if (b == 0 && onYes) onYes();
    };
    d.place(screen(), std::min(76, std::max(40, columns(text) + 6)));
    openPopup(d, true);
}

}  // namespace ui
}  // namespace gfx
