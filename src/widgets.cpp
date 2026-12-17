// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   src/widgets.cpp
//
//  What this file does
//  -------------------
//  Implementation of widgets.h: the App (layers, focus, mouse capture, key
//  bindings, main loop) and every widget.
//
//  Contributing
//  ------------
//  * A widget draws only inside its Painter (already clipped to bounds) and
//    takes its colors from the Theme, so every theme works everywhere.
//  * Mouse coordinates in handle() are local (App subtracts bounds.x/y).
//  * Keep keyboard and mouse equivalent: everything clickable should also
//    be reachable with Tab, arrows, Enter and Space.
//  * Callbacks run as copies when they may replace or destroy their owner
//    (Button::onPress, Menu::onPick, Dialog::onClose, key bindings); text
//    typed into TextInput is filtered with isSafeCodePoint(); doubles from
//    data become columns through toColumn() (never a raw int cast).
// ============================================================================
#include "graphicx/widgets.h"

#include "graphicx/actions.h"
#include "graphicx/dialogs.h"
#include "graphicx/layout.h"

#include <algorithm>
#include <cmath>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <limits>

#include <poll.h>
#include <time.h>

namespace gfx {
namespace ui {

using terminal::EventType;
using terminal::MouseAction;
using terminal::MouseButton;

namespace {

double nan() { return std::numeric_limits<double>::quiet_NaN(); }

// A column / cell from a double that may be NaN or huge (data values):
// limited to +-2^30, NaN gives `nanValue` (no undefined conversion).
int toColumn(double v, int nanValue) {
    if (v != v) return nanValue;
    if (v > 1073741824.0) return 1073741824;
    if (v < -1073741824.0) return -1073741824;
    return static_cast<int>(v);
}

std::string fmt(const char* format, double v) {
    char buf[64];
    std::snprintf(buf, sizeof(buf), format, v);
    return buf;
}

bool isPress(const Event& e) { return e.type == EventType::Mouse && e.action == MouseAction::Press && e.button == MouseButton::Left; }
bool isWheel(const Event& e, int& direction) {
    if (e.type != EventType::Mouse) return false;
    if (e.button == MouseButton::WheelUp) direction = 1;
    else if (e.button == MouseButton::WheelDown) direction = -1;
    else return false;
    return true;
}
bool isActivate(const Event& e) { return e.isKey(terminal::KeyEnter) || e.isChar(' '); }

double monotonicSeconds() {
    timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec * 1e-9;
}

// Text color of a widget: dim when disabled.
Rgb textColor(const Widget& w, const Theme& t) { return w.enabled ? t.text : t.dim; }

}  // namespace

// ------------------------------------------------------------------ Widget --

Widget::Widget() : bounds(rect(0, 0, 0, 0)), visible(true), enabled(true), app_(0) {}

Extent Widget::preferredSize(int, int) const { return extent(0, 0); }
Widget::~Widget() {
    if (app_) app_->remove(*this);
}

// --------------------------------------------------------------------- App --

App::App(const Theme& theme)
    : autoFocus(true),
      mouseMotion(false),
      theme_(theme),
      focus_(0),
      capture_(0),
      needLayout_(true),
      quit_(false),
      cursorWanted_(false),
      cursorX_(0),
      cursorY_(0),
      fixedColumns_(0),
      fixedRows_(0),
      nextTimer_(0),
      noticeUntil_(0),
      noticeTone_(Tone::Normal),
      noticeShown_(false) {}

void App::adopt(Widget& w) {
    if (w.app_ && w.app_ != this) w.app_->remove(w);  // one App at a time
    w.app_ = this;
    if (std::find(known_.begin(), known_.end(), &w) == known_.end()) known_.push_back(&w);
}

bool App::attached(const Widget* w) const {
    return w && std::find(known_.begin(), known_.end(), w) != known_.end();
}

void App::add(Widget& w) {
    if (std::find(widgets_.begin(), widgets_.end(), &w) != widgets_.end()) return;
    adopt(w);
    widgets_.push_back(&w);
    if (autoFocus && !focus_ && w.focusable() && w.focusOnClick()) focus_ = &w;  // toolbars wait for Tab
}

void App::remove(Widget& w) {
    widgets_.erase(std::remove(widgets_.begin(), widgets_.end(), &w), widgets_.end());
    for (size_t i = 0; i < popups_.size(); ++i) {
        if (popups_[i] == &w) {
            popups_.erase(popups_.begin() + static_cast<long>(i));
            modal_.erase(modal_.begin() + static_cast<long>(i));
            // Keep focusBefore_ aligned with popups_ (one entry each); the
            // popup opened over this one goes back to where this one would.
            if (i < focusBefore_.size()) {
                if (i + 1 < focusBefore_.size() && focusBefore_[i + 1] == &w) focusBefore_[i + 1] = focusBefore_[i];
                focusBefore_.erase(focusBefore_.begin() + static_cast<long>(i));
            }
            break;
        }
    }
    for (size_t i = 0; i < focusBefore_.size(); ++i)
        if (focusBefore_[i] == &w) focusBefore_[i] = 0;
    known_.erase(std::remove(known_.begin(), known_.end(), &w), known_.end());
    if (focus_ == &w) focus_ = popups_.empty() ? 0 : popups_.back();
    if (capture_ == &w) capture_ = 0;
    if (w.app_ == this) w.app_ = 0;
}

void App::openPopup(Widget& w, bool modal) {
    closePopup(w);
    adopt(w);
    focusBefore_.push_back(focus_);
    popups_.push_back(&w);
    modal_.push_back(modal);
    focus_ = &w;
}

void App::closePopup(Widget& w) {
    for (size_t i = 0; i < popups_.size(); ++i) {
        if (popups_[i] == &w) {
            Widget* before = i < focusBefore_.size() ? focusBefore_[i] : 0;
            popups_.erase(popups_.begin() + static_cast<long>(i));
            modal_.erase(modal_.begin() + static_cast<long>(i));
            if (i < focusBefore_.size()) focusBefore_.erase(focusBefore_.begin() + static_cast<long>(i));
            if (focus_ == &w) {
                // Back to where the keys were before the popup (if that
                // widget is still around), else the popup below.
                focus_ = !popups_.empty() ? popups_.back() : 0;
                if (popups_.empty() && attached(before)) focus_ = before;
                if (!focus_ && autoFocus) {
                    std::vector<Widget*> f = focusables();
                    if (!f.empty()) focus_ = f[0];
                }
            }
            if (capture_ == &w) capture_ = 0;
            return;
        }
    }
}

void App::focus(Widget& w) {
    if (w.focusable()) focus_ = &w;
}

std::vector<Widget*> App::focusables() const {
    std::vector<Widget*> out;
    for (size_t i = 0; i < widgets_.size(); ++i)
        if (widgets_[i]->visible && widgets_[i]->enabled && widgets_[i]->focusable() && !widgets_[i]->bounds.empty())
            out.push_back(widgets_[i]);
    return out;
}

void App::focusNext(bool backwards) {
    std::vector<Widget*> f = focusables();
    if (f.empty()) return;
    std::vector<Widget*>::iterator it = std::find(f.begin(), f.end(), focus_);
    long i = it == f.end() ? -1 : it - f.begin();
    long n = static_cast<long>(f.size());
    i = backwards ? (i <= 0 ? n - 1 : i - 1) : (i + 1) % n;
    focus_ = f[static_cast<size_t>(i)];
}

void App::bindKey(int key, std::function<void()> action, bool ctrl, bool alt) {
    Binding b;
    b.key = key;
    b.ctrl = ctrl;
    b.alt = alt;
    b.action = action;
    bindings_.push_back(b);
}

Widget* App::widgetAt(int x, int y) {
    for (size_t i = widgets_.size(); i-- > 0;) {
        Widget* w = widgets_[i];
        if (w->visible && w->bounds.contains(x, y)) return w;
    }
    return 0;
}

bool App::dispatch(const Event& e) {
    if (eventFilter && eventFilter(e)) return true;
    if (e.type == EventType::Resize) {
        needLayout_ = true;
        display_.invalidate();
        return true;
    }
    if (e.type == EventType::Mouse) {
        // Drag / release go to the widget that got the press.
        Widget* target = 0;
        if ((e.action == MouseAction::Drag || e.action == MouseAction::Release) && capture_) {
            target = capture_;
        } else if (!popups_.empty()) {
            Widget* top = popups_.back();
            if (top->bounds.contains(e.x, e.y)) {
                target = top;
            } else if (e.action == MouseAction::Press) {
                if (!modal_.back()) closePopup(*top);  // click outside closes a menu
                return true;
            } else {
                return true;
            }
        } else {
            target = widgetAt(e.x, e.y);
        }
        if (e.action == MouseAction::Release) capture_ = 0;
        if (!target || !target->enabled) return false;
        if (e.action == MouseAction::Press && e.button != MouseButton::WheelUp && e.button != MouseButton::WheelDown) {
            capture_ = target;
            if (target->focusable() && target->focusOnClick()) focus_ = target;
        }
        Event local = e;
        local.x -= target->bounds.x;
        local.y -= target->bounds.y;
        if (target->handle(local)) return true;
        if (onUnhandled) onUnhandled(e);
        return false;
    }
    if (e.type != EventType::Key) return false;

    // (a focused widget the layout has hidden, empty bounds, takes no keys:
    // they go on to the bindings and actions, as with nothing focused)
    Widget* target = !popups_.empty() ? popups_.back() : focus_;
    if (target && target->visible && target->enabled && (!popups_.empty() || !target->bounds.empty()) && target->handle(e)) return true;
    if (popups_.empty()) {
        if (e.isKey(terminal::KeyTab) && !e.ctrl && !e.alt) {
            focusNext(false);
            return true;
        }
        if (e.isKey(terminal::KeyBackTab)) {
            focusNext(true);
            return true;
        }
    } else if (e.isKey(terminal::KeyEscape) && !modal_.back()) {
        closePopup(*popups_.back());
        return true;
    }
    for (size_t i = 0; i < bindings_.size(); ++i) {
        const Binding& b = bindings_[i];
        if (b.key == e.key && b.ctrl == e.ctrl && b.alt == e.alt) {
            // A copy: the action may call bindKey (which can move the list).
            std::function<void()> action = b.action;
            if (action) action();
            return true;
        }
    }
    if (popups_.empty() && actions_ && actions_->handleKey(e)) return true;
    if (onUnhandled) onUnhandled(e);
    return false;
}

void App::frame(std::string& out) {
    runTimers();
    const Rect scr = this->screen();
    if (scr.width != surface_.width() || scr.height != surface_.height()) {
        surface_.resize(scr.width, scr.height, theme_.background);
        needLayout_ = true;
    }
    if (needLayout_) {
        needLayout_ = false;
        if (onLayout) onLayout(scr);
    }
    // The layout tree: every frame (hidden widgets collapse, toolbars wrap).
    if (layout_) layout_->apply(scr);
    surface_.clear(theme_.background, theme_.text);
    Painter screen(surface_);
    cursorWanted_ = false;
    noticeShown_ = false;
    if (onDrawBackground) onDrawBackground(screen);
    for (size_t i = 0; i < widgets_.size(); ++i) {
        Widget* w = widgets_[i];
        if (!w->visible || w->bounds.empty()) continue;
        Painter p = screen.sub(w->bounds);
        w->draw(p, theme_, w == focus_ && popups_.empty());
    }
    for (size_t i = 0; i < popups_.size(); ++i) {
        Widget* w = popups_[i];
        if (modal_[i]) screen.darken(screen.bounds(), 0.55);
        screen.shadow(w->bounds);
        Painter p = screen.sub(w->bounds);
        w->draw(p, theme_, w == focus_);
    }
    drawToast(screen);
    if (onDrawOverlay) onDrawOverlay(screen);
    if (cursorWanted_) display_.showCursor(cursorX_, cursorY_);
    else display_.hideCursor();
    display_.render(surface_, out);
}

void App::run(terminal::Session& session, int fps, std::function<void()> onTick) {
    double period = 1.0 / std::max(1, fps), next = monotonicSeconds();
    std::string out;
    while (!quit_ && !terminal::Session::interrupted()) {
        double now = monotonicSeconds();
        if (now >= next) {
            next = std::max(next + period, now);
            if (onTick) onTick();
            out.clear();
            frame(out);
            session.write(out);
        }
        int wait = static_cast<int>((next - monotonicSeconds()) * 1000);
        Event e;
        if (session.readEvent(e, std::max(0, wait))) {
            dispatch(e);
            // Drain queued events quickly (drags, wheel bursts).
            while (session.readEvent(e, 0)) dispatch(e);
        }
    }
}

// ---------------------------------------------------------------- displays --

Label::Label(const std::string& t, Align a) : text(t), align(a), wrap(false), useColor(false), color(rgb(255, 255, 255)), attrs(Plain) {}

Extent Label::preferredSize(int availableWidth, int) const {
    if (!wrap) return extent(columns(text), 1);
    std::vector<std::string> lines = gfx::ui::wrap(text, std::max(1, availableWidth));
    int w = 0;
    for (size_t i = 0; i < lines.size(); ++i) w = std::max(w, columns(lines[i]));
    return extent(w, std::max(1, static_cast<int>(lines.size())));
}

void Label::draw(Painter& p, const Theme& t, bool) {
    Rgb c = useColor ? color : textColor(*this, t);
    if (wrap) p.paragraph(p.bounds(), text, c, attrs);
    else p.text(rect(0, 0, p.width(), 1), text, c, align, attrs);
}

Panel::Panel(const std::string& t, Border b) : title(t), border(b), filled(true) {}

void Panel::draw(Painter& p, const Theme& t, bool) {
    if (filled) p.fill(t.panel);
    std::string head = title.empty() ? title : " " + title + " ";
    p.box(p.bounds(), t.border, border, head);
    if (!title.empty() && p.width() > 4) p.text(rect(2, 0, p.width() - 4, 1), head, t.accent, Align::Left, Bold);
}

bool Panel::handle(const Event& e) {
    if (onTitleClick && e.type == EventType::Mouse && e.y == 0 && e.button == MouseButton::Left && e.action == MouseAction::Press) {
        onTitleClick();
        return true;
    }
    return false;
}

Splitter::Splitter(bool v)
    : vertical(v), onBorder(false), fraction(0.5), minFirst(3), minSecond(3), area_(rect(0, 0, 0, 0)), dragging_(false), before_(0.5) {}

int Splitter::firstLength(int room) const {
    if (room <= 0) return 0;
    const double f = fraction >= 0 && fraction <= 1 ? fraction : 0.5;  // (also NaN)
    int a = static_cast<int>(std::floor(f * room + 0.5));
    const int lo = std::max(0, minFirst), hi = room - std::max(0, minSecond);
    if (lo <= hi) a = std::max(lo, std::min(hi, a));   // (too small for both minimums: the share as it is)
    return std::max(0, std::min(room, a));
}

Extent Splitter::preferredSize(int, int) const {
    if (onBorder) return extent(0, 0);
    return vertical ? extent(1, 0) : extent(0, 1);
}

void Splitter::draw(Painter& p, const Theme& t, bool) {
    const Rgb c = dragging_ ? t.accent : t.border;
    const int len = vertical ? p.height() : p.width();
    if (!onBorder || dragging_) {
        if (vertical) p.vline(0, 0, len, c, dragging_ ? Border::Double : Border::Single);
        else p.hline(0, 0, len, c, dragging_ ? Border::Double : Border::Single);
    }
    // the grip: three cells in the middle
    const std::uint32_t g = vertical ? 0x2551 : 0x2550;   // ║ ═
    const int n = std::min(3, len), at = (len - n) / 2;
    for (int i = 0; i < n; ++i) {
        if (vertical) p.put(0, at + i, g, dragging_ ? t.accent : t.dim);
        else p.put(at + i, 0, g, dragging_ ? t.accent : t.dim);
    }
}

bool Splitter::handle(const Event& e) {
    if (e.type != EventType::Mouse || e.button == MouseButton::WheelUp || e.button == MouseButton::WheelDown) return false;
    if (e.action == MouseAction::Press) {
        if (e.button != MouseButton::Left) return false;
        dragging_ = true;
        before_ = fraction;
        return true;
    }
    if (!dragging_) return false;
    if (e.action == MouseAction::Drag || e.action == MouseAction::Release) {
        // where the bar should be: the pointer (e is relative to the bar's bounds)
        const int at = vertical ? bounds.x + e.x : bounds.y + e.y;
        const int start = vertical ? area_.x : area_.y, total = vertical ? area_.width : area_.height;
        const int room = total - (onBorder ? 0 : 1);
        if (room > 0) {
            const int lo = std::max(0, minFirst), hi = room - std::max(0, minSecond);
            int a = at - start + (onBorder ? 1 : 0);   // (on a border the bar is the first pane's last cell)
            if (lo <= hi) a = std::max(lo, std::min(hi, a));
            a = std::max(0, std::min(room, a));
            fraction = static_cast<double>(a) / room;
            if (app()) app()->relayout();
        }
        if (e.action == MouseAction::Release) {
            dragging_ = false;
            if (onChange && fraction != before_) onChange(fraction);
        }
        return true;
    }
    return false;
}

void Separator::draw(Painter& p, const Theme& t, bool) {
    if (vertical) p.vline(0, 0, p.height(), t.border);
    else p.hline(0, 0, p.width(), t.border);
}

void StatusBar::addLeft(const std::string& text) {
    Segment s = {text, rgb(0, 0, 0), rgb(0, 0, 0), false};
    left.push_back(s);
}
void StatusBar::addLeft(const std::string& text, Rgb fg, Rgb bg) {
    Segment s = {text, fg, bg, true};
    left.push_back(s);
}
void StatusBar::addRight(const std::string& text) {
    Segment s = {text, rgb(0, 0, 0), rgb(0, 0, 0), false};
    right.push_back(s);
}
void StatusBar::addRight(const std::string& text, Rgb fg, Rgb bg) {
    Segment s = {text, fg, bg, true};
    right.push_back(s);
}

void StatusBar::draw(Painter& p, const Theme& t, bool) {
    p.fill(rect(0, 0, p.width(), 1), t.panel);
    int x = 0;
    // The App's notice first (App::notify), in its tone.
    if (showNotices && app() && app()->noticeActive()) {
        const Tone tone = app()->noticeTone();
        Rgb bg = tone == Tone::Bad ? t.bad : tone == Tone::Warn ? t.warn : tone == Tone::Good ? t.good : t.accent;
        x = p.text(x, 0, " " + app()->notice() + " ", t.accentText, bg);
        app()->noticeShown();
    }
    for (size_t i = 0; i < left.size(); ++i) {
        const Segment& s = left[i];
        std::string text = " " + s.text + " ";
        x = p.text(x, 0, text, s.useColors ? s.fg : t.text, s.useColors ? s.bg : t.panel) ;
    }
    int rx = p.width();
    // The focused widget's tooltip, rightmost (Widget::tooltip).
    if (showTooltips && app() && app()->focused() && !app()->focused()->tooltip.empty()) {
        std::string tip = " " + app()->focused()->tooltip + " ";
        const int tw = std::min(columns(tip), std::max(0, p.width() - x));
        if (tw > 2) {
            rx -= tw;
            p.text(rect(rx, 0, tw, 1), tip, t.text, Align::Left, Italic);
        }
    }
    for (size_t i = right.size(); i-- > 0;) {
        const Segment& s = right[i];
        std::string text = " " + s.text + " ";
        rx -= columns(text);
        if (rx < x) break;
        p.text(rx, 0, text, s.useColors ? s.fg : t.dim, s.useColors ? s.bg : t.panel);
    }
}

Led::Led(const std::string& l) : label(l), on(false), useColor(false), color(rgb(0, 255, 0)) {}

void Led::draw(Painter& p, const Theme& t, bool) {
    Rgb c = on ? (useColor ? color : t.good) : scale(t.dim, 0.6);
    p.put(0, 0, on ? 0x25CF : 0x25CB, c);  // ● / ○
    if (!label.empty()) p.text(2, 0, label, on ? t.text : t.dim);
}

void Spinner::draw(Painter& p, const Theme& t, bool) {
    static const std::uint32_t frames[10] = {0x280B, 0x2819, 0x2839, 0x2838, 0x283C, 0x2834, 0x2826, 0x2827, 0x2807, 0x280F};
    if (active) ++step_;
    p.put(0, 0, active ? frames[(step_ / 2) % 10] : 0x2800, t.accent);
    if (!label.empty()) p.text(2, 0, label, t.text);
}

void ProgressBar::draw(Painter& p, const Theme& t, bool) {
    int x = 0;
    if (!label.empty()) x = p.text(0, 0, label + " ", t.text);
    std::string pct = showPercent ? fmt(" %3.0f%%", std::max(0.0, std::min(1.0, value)) * 100) : std::string();
    int w = p.width() - x - columns(pct);
    p.bar(rect(x, 0, std::max(0, w), 1), value, t.accent, scale(t.panel, 1.4));
    if (showPercent) p.text(p.width() - columns(pct), 0, pct, t.text);
}

Meter::Meter()
    : min(0), max(1), value(0), peak(nan()), warnAt(nan()), badAt(nan()), segmented(true) {}

void Meter::update(double v, double decay) {
    value = v;
    if (std::isnan(peak) || v > peak) peak = v;
    else peak = std::max(v, peak - decay);
}

void Meter::draw(Painter& p, const Theme& t, bool) {
    int x = 0;
    if (!label.empty()) x = p.text(0, 0, label, t.dim, Bold) + 1;
    int vw = valueText.empty() ? 0 : columns(valueText) + 1;
    int w = p.width() - x - vw;
    if (w <= 0) return;
    double range = max - min;
    if (range <= 0) range = 1;
    double f = (value - min) / range;
    if (!(f > 0)) f = 0;
    f = std::min(1.0, f);
    Rgb empty = gfx::scale(t.panel, 1.6);
    for (int i = 0; i < w; ++i) {
        double cellValue = min + range * (i + 0.5) / w;
        Rgb c = t.good;
        if (!std::isnan(badAt) && cellValue >= badAt) c = t.bad;
        else if (!std::isnan(warnAt) && cellValue >= warnAt) c = t.warn;
        double fill = f * w - i;  // how much of this cell is lit
        if (segmented) {
            p.put(x + i, 0, fill >= 0.5 ? 0x25AE : 0x25AF, fill >= 0.5 ? c : empty);  // ▮ / ▯
        } else {
            int k = fill >= 1 ? 8 : (fill <= 0 ? 0 : static_cast<int>(fill * 8 + 0.5));
            p.put(x + i, 0, k == 0 ? ' ' : (k == 8 ? 0x2588 : 0x2590 - static_cast<std::uint32_t>(k)), c, empty);
        }
    }
    if (!std::isnan(peak)) {
        double pf = (peak - min) / range;
        int px = static_cast<int>(std::max(0.0, std::min(1.0, pf)) * w - 0.5);
        if (px >= 0 && px < w) p.put(x + px, 0, 0x2503, t.text);  // ┃
    }
    if (vw > 0) p.text(p.width() - vw + 1, 0, valueText, t.accent, Bold);
    if (p.height() >= 2) {
        int used = -1;  // last column taken by a label: skip labels that would overlap
        for (size_t i = 0; i < scale.size(); ++i) {
            double sf = (scale[i].first - min) / range;
            int sx = x + static_cast<int>(std::max(0.0, std::min(1.0, sf)) * (w - 1) + 0.5);
            int lw = columns(scale[i].second);
            int lx = std::min(std::max(x, sx - lw / 2), x + w - lw);
            if (lx <= used) continue;
            p.text(lx, 1, scale[i].second, t.dim);
            used = lx + lw;
        }
    }
}

void Sparkline::push(double v, size_t keep) {
    values.push_back(v);
    if (values.size() > keep) values.erase(values.begin(), values.begin() + static_cast<long>(values.size() - keep));
}

void Sparkline::draw(Painter& p, const Theme& t, bool) {
    int w = p.width(), h = std::max(1, p.height());
    if (values.empty() || w <= 0) return;
    size_t first = values.size() > static_cast<size_t>(w) ? values.size() - w : 0;
    double lo = min, hi = max;
    if (lo == hi) {
        lo = hi = values[first];
        for (size_t i = first; i < values.size(); ++i) {
            lo = std::min(lo, values[i]);
            hi = std::max(hi, values[i]);
        }
        if (hi == lo) hi = lo + 1;
    }
    int x = w - static_cast<int>(values.size() - first);
    for (size_t i = first; i < values.size(); ++i, ++x) {
        double f = (values[i] - lo) / (hi - lo);
        p.columnBar(rect(x, 0, 1, h), f, useColor ? color : t.accent, t.background);
    }
}

void BarChart::draw(Painter& p, const Theme& t, bool) {
    if (bars.empty()) return;
    double lo = min, hi = max;
    if (lo == hi) {
        lo = 0;
        hi = bars[0].value;
        for (size_t i = 0; i < bars.size(); ++i) hi = std::max(hi, bars[i].value);
        if (hi <= lo) hi = lo + 1;
    }
    int h = p.height() - 1;  // last row: labels
    int x = 0;
    for (size_t i = 0; i < bars.size() && x < p.width(); ++i) {
        double f = (bars[i].value - lo) / (hi - lo);
        if (!std::isfinite(f)) f = 0;
        p.columnBar(rect(x, 0, barWidth, h), f, bars[i].useColor ? bars[i].color : t.accent, t.background);
        p.text(rect(x, h, barWidth + gap, 1), bars[i].label, t.dim, Align::Left);
        x += barWidth + gap;
    }
    // The reference: a dim tick in each gap and past the last bar, on the row
    // that holds the value (it never covers a bar).
    if (std::isfinite(reference) && h > 0 && reference >= lo && reference <= hi) {
        const int row = h - 1 - static_cast<int>(std::floor((reference - lo) / (hi - lo) * (h - 1) + 0.5));
        for (int c = 0, k = 0; c < std::min(x, p.width()); ++c, k = (k + 1) % (barWidth + gap))
            if (k >= barWidth) p.put(c, row, 0x2508, t.dim);  // ┈
    }
}

// -------------------------------------------------------------------- Plot --

Plot::Plot()
    : spansAtBottom(false),
      style(Style::AsSeries),
      markerLabelsAtBottom(false),
      xMin(0),
      xMax(1),
      yMin(0),
      yMax(0),
      showAxes(true),
      showGrid(true),
      xTicks(4),
      yTicks(4),
      maxDecimation(true),
      symmetric(false),
      rangeFall(0),
      minSpan(0),
      autoLo_(0),
      autoHi_(1),
      haveAuto_(false) {}

Rect Plot::plotArea() const {
    if (!showAxes) return rect(0, 0, bounds.width, bounds.height);
    int left = 7;  // y labels
    return rect(left, 0, std::max(0, bounds.width - left), std::max(0, bounds.height - 1));
}

double Plot::xAt(int column) const {
    Rect a = plotArea();
    if (a.width <= 1) return xMin;
    return xMin + (xMax - xMin) * (column - a.x + 0.5) / a.width;
}

int Plot::columnOf(double x) const {
    Rect a = plotArea();
    if (xMax == xMin) return a.x;
    // NaN (or a NaN range) gives a column left of the area: not drawn.
    return Rect::addClamped(a.x, toColumn(std::floor((x - xMin) / (xMax - xMin) * a.width), -1));
}

namespace {

// Plot::Style::Shaded: how much of the line's colour the cells' background
// takes at the top of the plot and at the floor.
const double kGlowTop = 0.45;
const double kGlowBottom = 0.05;
const int kDotRows = 4;  // braille dots per cell, vertically

// Plot::Style::Dots: the share of dots lit under the line (at the top of the
// plot and at the floor) and how much of the line's colour they take.
const double kHalftoneTop = 0.55;
const double kHalftoneBottom = 0.10;
const double kHalftoneInkTop = 0.85;
const double kHalftoneInkBottom = 0.35;
const int kBayer4[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};

// Plot::Style::Ascii: the characters for a value high, in the middle and
// low inside its cell, and the one joining rows.
const char kAsciiHigh = '\'';
const char kAsciiMid = '-';
const char kAsciiLow = '_';
const char kAsciiJoin = '|';
const int kAsciiLevels = 3;

// Relative luminance (0 dark .. 1 light) of a colour, for a readable ink.
double luminance(Rgb c) {
    const double kR = 0.2126, kG = 0.7152, kB = 0.0722, kFull = 255.0;
    return (kR * c.r + kG * c.g + kB * c.b) / kFull;
}

}  // namespace

void Plot::draw(Painter& p, const Theme& t, bool) {
    Rect a = plotArea();
    if (a.width <= 0 || a.height <= 0) return;

    // y range
    double lo = yMin, hi = yMax;
    if (lo == hi) {
        bool any = false;
        for (size_t s = 0; s < series.size(); ++s)
            for (size_t i = 0; i < series[s].y.size(); ++i) {
                double v = series[s].y[i];
                if (std::isnan(v)) continue;
                if (!any) lo = hi = v;
                lo = std::min(lo, v);
                hi = std::max(hi, v);
                any = true;
            }
        if (symmetric) {
            const double m = std::max(std::fabs(lo), std::fabs(hi)) * 1.15;
            lo = -m;
            hi = m;
        }
        if (minSpan > 0 && hi - lo < minSpan) {
            const double c = symmetric ? 0 : (lo + hi) / 2;
            lo = c - minSpan / 2;
            hi = c + minSpan / 2;
        }
        if (hi == lo) hi = lo + 1;
        // Smooth: grow at once, shrink slowly.
        if (rangeFall > 0 && haveAuto_ && any) {
            autoLo_ = lo < autoLo_ ? lo : autoLo_ + rangeFall * (lo - autoLo_);
            autoHi_ = hi > autoHi_ ? hi : autoHi_ + rangeFall * (hi - autoHi_);
            lo = autoLo_;
            hi = autoHi_;
        } else if (any) {
            autoLo_ = lo;
            autoHi_ = hi;
            haveAuto_ = true;
        }
    }

    // Shaded bands (background), then grid.
    for (size_t b = 0; b < bands.size(); ++b) {
        int c0 = std::max(a.x, columnOf(std::min(bands[b].x0, bands[b].x1)));
        int c1 = std::min(a.right() - 1, columnOf(std::max(bands[b].x0, bands[b].x1)));
        if (c1 >= c0) p.tint(rect(c0, a.y, c1 - c0 + 1, a.height), bands[b].color);
    }
    Rgb grid = lerp(t.background, t.dim, 0.35);
    if (showGrid) {
        for (int i = 1; i < yTicks; ++i) {
            int y = a.y + a.height * i / yTicks;
            for (int x = a.x; x < a.right(); ++x) p.put(x, y, 0x2508, grid);  // ┈
        }
        for (int i = 1; i < xTicks; ++i) {
            int x = a.x + a.width * i / xTicks;
            for (int y = a.y; y < a.bottom(); ++y) p.put(x, y, 0x250A, grid);  // ┊
        }
    }

    // Series as braille dots.
    DotCanvas dots(a.width, a.height);
    int dw = dots.dotWidth(), dh = dots.dotHeight();
    for (size_t s = 0; s < series.size(); ++s) {
        const Series& se = series[s];
        if (se.y.empty()) continue;
        Rgb color = se.useColor ? se.color : t.accent;
        const bool ascii = style == Style::Ascii || style == Style::AsciiLine;
        const bool glow = (style == Style::Shaded || style == Style::Ascii) && se.fill;
        const bool halftone = style == Style::Dots && se.fill;
        std::vector<int> top(glow ? static_cast<size_t>(a.width) : 0, -1);  // the lower of a cell's two dots
        // Dots: the line's dot rows (-1: no data), drawn after the halftone
        // so the line keeps its own colour in the cells they share.
        std::vector<int> lineY(halftone ? static_cast<size_t>(dw) : 0, -1);
        int prevY = -1;
        size_t n = se.y.size();
        if (ascii) drawAsciiSeries(p, a, se, lo, hi, color, glow ? &top : 0);
        for (int dx = 0; dx < dw && !ascii; ++dx) {
            // Points covered by this dot column.
            size_t i0 = static_cast<size_t>(static_cast<double>(dx) * n / dw);
            size_t i1 = std::max(i0 + 1, static_cast<size_t>(static_cast<double>(dx + 1) * n / dw));
            i1 = std::min(i1, n);
            double v = se.y[std::min(i0, n - 1)];
            if (maxDecimation)
                for (size_t i = i0; i < i1; ++i)
                    if (!std::isnan(se.y[i]) && (std::isnan(v) || se.y[i] > v)) v = se.y[i];
            if (std::isnan(v)) {
                prevY = -1;
                continue;
            }
            double f = (v - lo) / (hi - lo);
            f = std::max(0.0, std::min(1.0, f));
            int y = dh - 1 - static_cast<int>(f * (dh - 1) + 0.5);
            const bool filled = style == Style::Filled || (style == Style::AsSeries && se.fill);
            if (filled) dots.column(dx, y, dh - 1, lerp(t.background, color, 0.35));
            if (glow) top[static_cast<size_t>(dx / 2)] = std::max(top[static_cast<size_t>(dx / 2)], y);
            if (halftone) {
                lineY[static_cast<size_t>(dx)] = y;
                for (int yy = y + 1; yy < dh; ++yy) {
                    const double f = dh > 1 ? static_cast<double>(yy) / (dh - 1) : 1.0;
                    const double share = kHalftoneTop + (kHalftoneBottom - kHalftoneTop) * f;
                    if ((kBayer4[yy & 3][dx & 3] + 0.5) / 16.0 < share)
                        dots.set(dx, yy, lerp(t.background, color, kHalftoneInkTop + (kHalftoneInkBottom - kHalftoneInkTop) * f));
                }
                prevY = y;
                continue;
            }
            if (prevY >= 0) dots.line(dx - 1, prevY, dx, y, color);
            else dots.set(dx, y, color);
            prevY = y;
        }
        for (int dx = 0; dx < static_cast<int>(lineY.size()); ++dx) {
            const int y = lineY[static_cast<size_t>(dx)];
            if (y < 0) continue;
            const int py = dx > 0 ? lineY[static_cast<size_t>(dx - 1)] : -1;
            if (py >= 0) dots.line(dx - 1, py, dx, y, color);
            else dots.set(dx, y, color);
        }
        // The glow: the cells wholly under the line (never one the line
        // crosses, so it never shows above the dots), their background
        // moved towards the line's colour by height, as a radio's display:
        // kGlowTop at the top of the plot to kGlowBottom at the floor, so
        // strong signals glow and the noise floor stays faint (over
        // whatever is there: theme, bands, grid).
        for (int cx = 0; glow && cx < a.width; ++cx) {
            if (top[static_cast<size_t>(cx)] < 0) continue;  // (no data in this column)
            const int row0 = (top[static_cast<size_t>(cx)] + kDotRows) / kDotRows;
            for (int r = row0; r < a.height; ++r) {
                const double f = a.height > 1 ? static_cast<double>(r) / (a.height - 1) : 1.0;
                if (Cell* c = p.cell(a.x + cx, a.y + r)) c->bg = lerp(c->bg, color, kGlowTop + (kGlowBottom - kGlowTop) * f);
            }
        }
    }
    Painter area = p.sub(a);
    dots.paint(area);

    // Spans: a strip of coloured stretches with their labels.
    if (!spans.empty()) {
        const int y = spansAtBottom ? a.bottom() - 1 : a.y;
        for (size_t s = 0; s < spans.size(); ++s) {
            const Span& sp = spans[s];
            const double lo = std::min(sp.x0, sp.x1), hi = std::max(sp.x0, sp.x1);
            if (!(hi >= xMin && lo <= xMax)) continue;
            const int c0 = std::max(a.x, columnOf(std::max(lo, xMin)));
            const int c1 = std::min(a.right() - 1, columnOf(std::min(hi, xMax)));
            if (c1 < c0) continue;
            const Rgb ink = luminance(sp.color) > 0.5 ? rgb(0, 0, 0) : rgb(255, 255, 255);
            for (int x = c0; x <= c1; ++x) p.put(x, y, 0x20, ink, sp.color);
            const int w = c1 - c0 + 1;
            const int lw = columns(sp.label);
            if (!sp.label.empty() && lw <= w) p.text(c0 + (w - lw) / 2, y, sp.label, ink, sp.color);
        }
    }

    // Marker labels: the top row (or the bottom), one row inwards when the
    // spans' strip is on that edge.
    const bool stripTop = !spans.empty() && !spansAtBottom, stripBottom = !spans.empty() && spansAtBottom;
    const int labelRow = markerLabelsAtBottom ? a.bottom() - 1 - (stripBottom && a.height > 1 ? 1 : 0)
                                              : a.y + (stripTop && a.height > 1 ? 1 : 0);

    // Markers on top.
    for (size_t m = 0; m < markers.size(); ++m) {
        int x = columnOf(markers[m].x);
        if (x < a.x || x >= a.right()) continue;
        for (int y = a.y; y < a.bottom(); ++y) {
            Cell* c = p.cell(x, y);
            if (c && c->ch == 0x20) p.put(x, y, 0x2502, markers[m].color);  // │ where empty
            else if (c) c->bg = lerp(c->bg, markers[m].color, 0.35);
        }
        if (!markers[m].label.empty()) {
            int lw = columns(markers[m].label);
            int lx = std::min(std::max(a.x, x - lw / 2), a.right() - lw);
            p.text(lx, labelRow, markers[m].label, t.accentText, markers[m].color, Bold);
        }
    }

    if (showAxes) {
        for (int i = 0; i <= yTicks; ++i) {
            int y = a.y + (a.height - 1) * i / std::max(1, yTicks);
            double v = hi - (hi - lo) * i / std::max(1, yTicks);
            std::string label = formatY ? formatY(v) : fmt("%.4g", v);
            p.text(rect(0, y, a.x - 1, 1), label, t.dim, Align::Right);
        }
        for (int i = 0; i <= xTicks; ++i) {
            double v = xMin + (xMax - xMin) * i / std::max(1, xTicks);
            std::string label = formatX ? formatX(v) : fmt("%.4g", v);
            int lw = columns(label);
            int x = a.x + (a.width - 1) * i / std::max(1, xTicks) - lw / 2;
            x = std::max(a.x, std::min(x, a.right() - lw));
            p.text(x, a.bottom(), label, t.dim);
        }
    }
}

// One series as plain ASCII, one character per cell column (the largest
// value of the column's points when maxDecimation, else its first); fills
// top (if given) with the dot row just above the line's cell, as the
// braille path does, so the glow starts under the line's own cell.
void Plot::drawAsciiSeries(Painter& p, const Rect& a, const Series& se, double lo, double hi, Rgb color,
                           std::vector<int>* top) const {
    const size_t n = se.y.size();
    int prevRow = -1;
    for (int cx = 0; cx < a.width; ++cx) {
        const size_t i0 = static_cast<size_t>(static_cast<double>(cx) * n / a.width);
        const size_t i1 = std::min(n, std::max(i0 + 1, static_cast<size_t>(static_cast<double>(cx + 1) * n / a.width)));
        double v = se.y[std::min(i0, n - 1)];
        if (maxDecimation)
            for (size_t i = i0; i < i1; ++i)
                if (!std::isnan(se.y[i]) && (std::isnan(v) || se.y[i] > v)) v = se.y[i];
        if (std::isnan(v)) {
            prevRow = -1;
            continue;
        }
        const double f = std::max(0.0, std::min(1.0, (v - lo) / (hi - lo)));
        const int levels = a.height * kAsciiLevels;
        const int level = levels - 1 - static_cast<int>(f * (levels - 1) + 0.5);  // 0 = the top
        const int row = level / kAsciiLevels, part = level % kAsciiLevels;
        const char ch = part == 0 ? kAsciiHigh : part == 1 ? kAsciiMid : kAsciiLow;
        // A steep step: | in this column over the rows between.
        if (prevRow >= 0 && std::abs(row - prevRow) > 1)
            for (int r = std::min(row, prevRow) + 1; r < std::max(row, prevRow); ++r) p.put(a.x + cx, a.y + r, kAsciiJoin, color);
        p.put(a.x + cx, a.y + row, static_cast<unsigned char>(ch), color);
        if (top) (*top)[static_cast<size_t>(cx)] = row * kDotRows + kDotRows - 1;
        prevRow = row;
    }
}

bool Plot::handle(const Event& e) {
    if (e.type != EventType::Mouse || !onMouse) return false;
    Rect a = plotArea();
    double x = xAt(e.x);
    double f = a.height > 0 ? 1.0 - static_cast<double>(e.y - a.y) / a.height : 0;
    double y = yMin + (yMax - yMin) * f;
    onMouse(x, y, e);
    return true;
}

// --------------------------------------------------------------- Waterfall --

namespace {
const size_t kDefaultMaxMarks = 512;
const int kDefaultScaleTicks = 4;
const size_t kMaxWaitingRows = 1024;  // rows kept before the widget has a size
}  // namespace

Waterfall::Waterfall()
    : low(-110),
      high(-30),
      useThemeMap(true),
      map(Colormap::Classic),
      showScale(false),
      scaleMin(0),
      scaleMax(1),
      scaleTicks(kDefaultScaleTicks),
      maxMarks(kDefaultMaxMarks),
      keepRows(0),
      rowsAdded_(0),
      tableMap_(Colormap::Classic),
      hasTable_(false) {}

int Waterfall::pictureRows() const { return std::max(0, bounds.height - (showScale ? 1 : 0)); }

void Waterfall::ensureSize() {
    int w = std::max(1, bounds.width), h = std::max(1, pictureRows() * 2);
    if (history_.width() == w && history_.height() == h) return;
    Image next(w, h, rgb(0, 0, 0));
    if (!rows_.empty()) {
        // Rows kept (keepRows, or added before the widget had a size):
        // drawn again at the new size, sharp.
        history_ = next;
        ensureTable();
        for (size_t i = 0; i < rows_.size() && static_cast<int>(i) < h; ++i) paintRow(static_cast<int>(i), rows_[i]);
        if (keepRows == 0 && !bounds.empty()) rows_.clear();  // they were only waiting for a size
        return;
    }
    // Keep what fits of the old history (stretched horizontally).
    if (!history_.empty()) {
        Canvas c(next);
        Image old = history_;
        c.drawImage(old, rect(0, 0, w, std::min(h, old.height())), false);
    }
    history_ = next;
}

void Waterfall::ensureTable() {
    Colormap m = map;
    if (!hasTable_ || tableMap_ != m) {
        table_ = colormapTable(m, 256);
        tableMap_ = m;
        hasTable_ = true;
    }
}

void Waterfall::paintRow(int y, const std::vector<float>& values) {
    const int w = history_.width();
    const size_t n = values.size();
    if (n == 0 || y < 0 || y >= history_.height()) return;
    Rgb* row = history_.row(y);
    double span = high - low;
    if (span == 0 || !(span == span)) span = 1;
    for (int x = 0; x < w; ++x) {
        size_t i0 = static_cast<size_t>(static_cast<double>(x) * n / w);
        size_t i1 = std::min(n, std::max(i0 + 1, static_cast<size_t>(static_cast<double>(x + 1) * n / w)));
        float v = values[std::min(i0, n - 1)];
        for (size_t i = i0; i < i1; ++i) v = std::max(v, values[i]);
        double f = (v - low) / span;
        if (!(f == f)) f = 0;  // NaN
        int k = static_cast<int>(std::max(0.0, std::min(1.0, f)) * 255 + 0.5);
        row[x] = table_[static_cast<size_t>(k)];
    }
}

void Waterfall::clear() {
    history_ = Image();
    rows_.clear();
    marks_.clear();
}

void Waterfall::addRow(const std::vector<float>& values) {
    if (values.empty()) return;
    ++rowsAdded_;
    dropOldMarks();
    // Before the widget has a size, rows wait (up to kMaxWaitingRows) and are
    // drawn when it gets one; with keepRows they are kept for exports anyway.
    const bool sized = !bounds.empty();
    const size_t keep = sized ? keepRows : std::max<size_t>(keepRows, kMaxWaitingRows);
    if (keep > 0) {
        rows_.push_front(values);
        while (rows_.size() > keep) rows_.pop_back();
    }
    if (!sized) {
        history_ = Image();
        return;
    }
    const bool resized = history_.width() != std::max(1, bounds.width) || history_.height() != std::max(1, pictureRows() * 2);
    if (resized && keep > 0) {  // rebuilt from rows_, which already hold this row
        ensureSize();
        return;
    }
    ensureSize();
    ensureTable();
    Canvas c(history_);
    c.scroll(rect(0, 0, history_.width(), history_.height()), 0, 1, rgb(0, 0, 0));
    paintRow(0, values);
}

// A mark's row must be one that was added and is still in the picture (two
// rows per cell; before the widget has a size, as many as wait for it).
bool Waterfall::addMark(const Mark& m, int rowsAgo) {
    const long long limit = bounds.empty() ? static_cast<long long>(kMaxWaitingRows) : pictureRows() * 2LL;
    if (rowsAgo < 0 || rowsAgo >= rowsAdded_ || rowsAgo >= limit || maxMarks == 0) return false;
    Mark k = m;
    k.row = rowsAdded_ - 1 - rowsAgo;
    marks_.push_back(k);
    while (marks_.size() > maxMarks) marks_.pop_front();
    return true;
}

bool Waterfall::markRow(Rgb color, int rowsAgo) {
    Mark m = {0, true, 0, std::string(), color};
    return addMark(m, rowsAgo);
}

bool Waterfall::labelRow(double x, const std::string& text, Rgb color, int rowsAgo) {
    if (text.empty() || !(x >= 0 && x <= 1)) return false;  // (NaN too)
    Mark m = {0, false, x, text, color};
    return addMark(m, rowsAgo);
}

void Waterfall::clearMarks() { marks_.clear(); }

// Marks whose row went off the bottom are gone (as their row).
void Waterfall::dropOldMarks() {
    if (bounds.empty()) return;
    const long long rows = pictureRows() * 2LL;
    for (size_t i = 0; i < marks_.size();) {
        if (rowsAdded_ - 1 - marks_[i].row >= rows) marks_.erase(marks_.begin() + static_cast<long>(i));
        else ++i;
    }
}

void Waterfall::draw(Painter& p, const Theme& t, bool) {
    if (useThemeMap && (!hasTable_ || tableMap_ != t.colormap)) {
        map = t.colormap;  // next rows use the theme's map
    }
    ensureSize();
    dropOldMarks();
    const int top = showScale ? 1 : 0;
    const Rect picture = rect(0, top, p.width(), std::max(0, p.height() - top));
    // Lines: on a copy of the picture, so the rows themselves stay clean.
    bool lines = false;
    for (size_t m = 0; m < marks_.size() && !lines; ++m) lines = marks_[m].line;
    if (lines) {
        Image shown = history_;
        for (size_t m = 0; m < marks_.size(); ++m) {
            if (!marks_[m].line) continue;
            const long long age = rowsAdded_ - 1 - marks_[m].row;
            if (age < 0 || age >= shown.height()) continue;
            Rgb* row = shown.row(static_cast<int>(age));
            for (int x = 0; x < shown.width(); ++x) row[x] = marks_[m].color;
        }
        p.image(picture, shown, PixelMode::HalfBlocks, Filter::Nearest);
    } else {
        p.image(picture, history_, PixelMode::HalfBlocks, Filter::Nearest);
    }
    for (size_t m = 0; m < markers.size(); ++m) {
        int x = toColumn(markers[m].x * p.width(), -1);  // NaN / huge: off the widget
        if (x < 0 || x >= p.width()) continue;
        for (int y = top; y < p.height(); ++y) {
            Cell* c = p.cell(x, y);
            if (!c) continue;
            c->fg = lerp(c->fg, markers[m].color, 0.6);
            c->bg = lerp(c->bg, markers[m].color, 0.6);
        }
    }
    // Labels: on their row's cell, over the theme's background (readable
    // on any colour of the map); cut at the right edge.
    for (size_t m = 0; m < marks_.size(); ++m) {
        if (marks_[m].line) continue;
        const long long age = rowsAdded_ - 1 - marks_[m].row;
        if (age < 0 || age >= picture.height * 2LL) continue;
        const int y = top + static_cast<int>(age / 2);
        const int x = std::min(p.width() - 1, toColumn(marks_[m].x * p.width(), 0));
        if (x < 0) continue;
        p.text(x, y, truncate(marks_[m].text, p.width() - x), marks_[m].color, t.background);
    }
    if (showScale && p.height() > 0) {
        for (int x = 0; x < p.width(); ++x) p.put(x, 0, ' ', t.dim, t.background);
        const int ticks = std::max(1, scaleTicks);
        int free = 0;  // the first column not yet written
        for (int i = 0; i <= ticks; ++i) {
            const double v = scaleMin + (scaleMax - scaleMin) * i / ticks;
            std::string label;
            if (formatScale) label = formatScale(v);
            else {
                char b[32];
                std::snprintf(b, sizeof b, "%g", v);
                label = b;
            }
            const int w = columns(label);
            int x = toColumn(static_cast<double>(i) * p.width() / ticks, 0);
            if (i == ticks) x = p.width() - w;   // the last one ends at the edge
            else if (i > 0) x -= w / 2;          // the others centred on their tick
            if (x < free || x + w > p.width()) continue;
            p.text(x, 0, label, t.dim, t.background);
            free = x + w + 1;
        }
    }
}

bool Waterfall::handle(const Event& e) {
    if (e.type != EventType::Mouse || !onMouse || bounds.width <= 0) return false;
    onMouse((e.x + 0.5) / bounds.width, e);
    return true;
}

// ----------------------------------------------------------------- BigText --

BigText::BigText(const std::string& t)
    : text(t), font(Font::Font3x5), scale(1), mode(PixelMode::Quadrants), align(Align::Left), useColor(false), color(rgb(255, 255, 255)) {}

namespace {
int bigTextScale(int s) { return std::max(1, std::min(BigText::kMaxScale, s)); }
}  // namespace

void BigText::measure(int& width, int& height) const {
    int across, down;
    pixelsPerCell(mode, across, down);
    const int k = bigTextScale(scale);
    int pw = textWidth(text, font, k) + k, ph = textHeight(font, k) + k;
    width = (pw + across - 1) / across;
    height = (ph + down - 1) / down;
}

void BigText::draw(Painter& p, const Theme& t, bool) {
    int w, h;
    measure(w, h);
    int across, down;
    pixelsPerCell(mode, across, down);
    Rgb bg = p.cell(0, 0) ? p.cell(0, 0)->bg : t.background;
    int x = 0;
    if (align == Align::Center) x = (p.width() - w) / 2;
    else if (align == Align::Right) x = p.width() - w;
    // Only the cells that show are rendered: a long (or hostile) text is
    // cut to the characters in view instead of becoming a huge picture.
    const int vx0 = std::max(0, x), vx1 = std::min(p.width(), Rect::addClamped(x, w));
    if (vx1 <= vx0 || h <= 0) return;
    const int k = bigTextScale(scale);
    const int advance = (font == Font::Font5x7 ? 6 : 4) * k;
    const long long skipPx = static_cast<long long>(vx0 - x) * across;  // pixels left of the view
    const size_t first = static_cast<size_t>(std::max(0LL, skipPx / advance - 1));
    const size_t count = static_cast<size_t>((static_cast<long long>(vx1 - vx0) * across) / advance + 3);
    const std::string visibleText = first < text.size() ? text.substr(first, count) : std::string();
    Image img((vx1 - vx0) * across, h * down, bg);
    Canvas c(img);
    c.text(static_cast<int>(static_cast<long long>(first) * advance - skipPx), 0, visibleText, useColor ? color : t.accent, font, k);
    p.image(rect(vx0, 0, vx1 - vx0, h), img, mode, Filter::Nearest);
}

// ---------------------------------------------------------- SegmentDisplay --

namespace {

enum { SegA = 1, SegB = 2, SegC = 4, SegD = 8, SegE = 16, SegF = 32, SegG = 64, SegAll = 127 };

// Bars two thick (columns for the sides, pixel rows across) on big digits.
int barThickness(int w, int h) { return w >= 7 && h >= 7 ? 2 : 1; }

}  // namespace

SegmentDisplay::SegmentDisplay(const std::string& t)
    : text(t), digitWidth(3), digitHeight(3), glass(rgb(176, 186, 166)), lit(rgb(28, 34, 30)), ghost(rgb(160, 170, 151)) {}

int SegmentDisplay::segments(char c) {
    switch (c) {
    case '0': return SegA | SegB | SegC | SegD | SegE | SegF;
    case '1': return SegB | SegC;
    case '2': return SegA | SegB | SegG | SegE | SegD;
    case '3': return SegA | SegB | SegG | SegC | SegD;
    case '4': return SegF | SegG | SegB | SegC;
    case '5': return SegA | SegF | SegG | SegC | SegD;
    case '6': return SegA | SegF | SegG | SegE | SegC | SegD;
    case '7': return SegA | SegB | SegC;
    case '8': return SegAll;
    case '9': return SegA | SegB | SegC | SegD | SegF | SegG;
    case '-': return SegG;
    default: return 0;
    }
}

int SegmentDisplay::columnsFor(const std::string& s) const {
    int digits = 0, points = 0;
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] != '.') ++digits;
        else ++points;
    }
    const int w = digitWidth < 3 ? 3 : digitWidth;
    // A margin; each digit and the gap after it; a point and the gap after it;
    // the unit and a margin after it.
    return 1 + digits * (w + 1) + points * (barThickness(w, digitHeight) + 1) + (unit.empty() ? 0 : columns(unit) + 1);
}

void SegmentDisplay::draw(Painter& p, const Theme&, bool) {
    const int W = digitWidth < 3 ? 3 : digitWidth;
    const int rows = std::min(p.height(), digitHeight < 3 ? 3 : digitHeight);
    const int cols = p.width();
    if (cols <= 0 || rows <= 0) return;
    const int P = 2 * rows;                 // pixel rows
    const int v = barThickness(W, digitHeight);  // side width (columns)
    const int t = barThickness(W, rows);         // bar thickness (pixel rows)
    // The digit between a margin pixel row above and one below (3 rows: no
    // room for the one below).  Every bar the same thickness; a spare row
    // goes to the lower sides (as on a real display: the lower half a
    // little taller), never to the middle bar.
    const int y0 = 1, y1 = rows >= 4 ? P - 2 : P - 1;
    const int H = y1 - y0 + 1;
    const int tm = t;                         // the middle bar's thickness
    const int gy = y0 + t + (H - 3 * t) / 2;  // its first row
    // 0 glass, 1 ghost, 2 lit.
    std::vector<unsigned char> px(static_cast<std::size_t>(cols) * P, 0);
    auto put = [&](int x, int y, bool on) {
        if (x < 0 || x >= cols || y < 0 || y >= P) return;
        unsigned char& c = px[static_cast<std::size_t>(y) * cols + x];
        const unsigned char want = on ? 2 : 1;
        if (want > c) c = want;
    };
    auto bar = [&](int xa, int xb, int ya, int yb, bool on) {
        for (int y = ya; y <= yb; ++y)
            for (int x = xa; x <= xb; ++x) put(x, y, on);
    };
    int x = 1;  // the next digit's left column
    for (std::size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (c == '.') {  // a dot on the baseline, glass on both sides
            bar(x, x + v - 1, y1 - t + 1, y1, true);
            x += v + 1;
            continue;
        }
        const int s = segments(c);
        // Bars between the sides; sides between the bars: the corners stay
        // glass (small digits, under 5 columns, have no room: the bars
        // reach over the sides' columns, or the digits would not read).
        const bool joined = W < 5;
        const int hx0 = joined ? x : x + v, hx1 = joined ? x + W - 1 : x + W - 1 - v;
        bar(hx0, hx1, y0, y0 + t - 1, (s & SegA) != 0);
        bar(hx0, hx1, gy, gy + tm - 1, (s & SegG) != 0);
        bar(hx0, hx1, y1 - t + 1, y1, (s & SegD) != 0);
        const int up0 = y0 + t, up1 = gy - 1, lo0 = gy + tm, lo1 = y1 - t;
        bar(x, x + v - 1, up0, up1, (s & SegF) != 0);
        bar(x + W - v, x + W - 1, up0, up1, (s & SegB) != 0);
        bar(x, x + v - 1, lo0, lo1, (s & SegE) != 0);
        bar(x + W - v, x + W - 1, lo0, lo1, (s & SegC) != 0);
        x += W + 1;
    }
    const Rgb colour[3] = {glass, ghost, lit};
    p.fill(glass);
    for (int row = 0; row < rows; ++row)
        for (int cx = 0; cx < cols; ++cx) {
            Cell* cell = p.cell(cx, row);
            if (!cell) continue;
            cell->ch = 0x2580;  // ▀
            cell->fg = colour[px[static_cast<std::size_t>(2 * row) * cols + cx]];
            cell->bg = colour[px[static_cast<std::size_t>(2 * row + 1) * cols + cx]];
            cell->attrs = 0;
        }
    if (!unit.empty()) p.text(x, rows - 1, unit, lit, glass);  // on the baseline, after the digits
}

void ImageView::draw(Painter& p, const Theme&, bool) {
    if (image.empty()) return;
    Rect r = p.bounds();
    if (keepAspect) {
        int across, down;
        pixelsPerCell(mode, across, down);
        double s = std::min(static_cast<double>(r.width * across) / image.width(), static_cast<double>(r.height * down) / image.height());
        int w = std::max(1, static_cast<int>(image.width() * s / across)), h = std::max(1, static_cast<int>(image.height() * s / down));
        r = centered(r, w, h);
    }
    p.image(r, image, mode, filter, dots);
}

// ---------------------------------------------------------------- controls --

Button::Button(const std::string& l) : label(l), active(false), brackets(true), padded(true), solid(false) {}

void Button::draw(Painter& p, const Theme& t, bool focused) {
    Rgb fg = enabled ? (active ? t.accentText : t.text) : t.dim;
    Rgb bg = active ? t.accent : (focused ? lerp(t.panel, t.focus, 0.3) : solid ? lerp(t.panel, t.accent, 0.45) : lerp(t.panel, t.text, 0.08));
    if (solid && !active && enabled) fg = t.accentText;
    std::string text = brackets ? "[ " + label + " ]" : padded ? " " + label + " " : label;
    p.fill(rect(0, 0, p.width(), 1), bg);
    p.text(rect(0, 0, p.width(), 1), text, fg, Align::Center, focused || active ? Bold : Plain);
    if (focused && p.height() == 1 && !active) {
        // Underline the label under focus so it reads in every theme.
        for (int x = 0; x < p.width(); ++x)
            if (Cell* c = p.cell(x, 0)) c->attrs |= Underline;
    }
}

bool Button::handle(const Event& e) {
    if (isActivate(e) || (e.type == EventType::Mouse && e.action == MouseAction::Release && e.button == MouseButton::Left &&
                          e.x >= 0 && e.y >= 0 && e.x < bounds.width && e.y < bounds.height)) {
        // A copy, and nothing of this Button touched after it: the callback
        // may replace onPress or destroy the button (e.g. Form::clear()).
        std::function<void()> press = onPress;
        if (press) press();
        return true;
    }
    return isPress(e);  // the press itself is used (capture), action on release
}

Toggle::Toggle(const std::string& l, bool c) : label(l), checked(c) {}

void Toggle::draw(Painter& p, const Theme& t, bool focused) {
    Rgb box = focused ? t.focus : t.border;
    p.text(0, 0, "[", box);
    p.put(1, 0, checked ? 0x2714 : ' ', t.accent, Bold);  // ✔
    p.text(2, 0, "]", box);
    p.text(4, 0, label, textColor(*this, t), focused ? Bold : Plain);
}

bool Toggle::handle(const Event& e) {
    if (isActivate(e) || isPress(e)) {
        checked = !checked;
        if (onChange) onChange(checked);
        return true;
    }
    return false;
}

RadioGroup::RadioGroup() : selected(0), vertical(false) {}

Extent RadioGroup::preferredSize(int, int) const {
    if (vertical) {
        int w = 0;
        for (size_t i = 0; i < options.size(); ++i) w = std::max(w, columns(options[i]) + 2);
        return extent(w, static_cast<int>(options.size()));
    }
    int w = 0;
    for (size_t i = 0; i < options.size(); ++i) w += columns(options[i]) + 2 + (i ? 1 : 0);
    return extent(w, 1);
}

int RadioGroup::optionAt(int x, int y) const {
    if (vertical) return y >= 0 && y < static_cast<int>(options.size()) ? y : -1;
    int pos = 0;
    for (size_t i = 0; i < options.size(); ++i) {
        int w = columns(options[i]) + 2;
        if (x >= pos && x < pos + w) return static_cast<int>(i);
        pos += w + 1;
    }
    return -1;
}

void RadioGroup::select(int i) {
    if (i < 0 || i >= static_cast<int>(options.size())) return;
    if (i < static_cast<int>(disabled.size()) && disabled[static_cast<size_t>(i)]) return;
    if (i == selected) return;
    selected = i;
    if (onChange) onChange(i);
}

void RadioGroup::draw(Painter& p, const Theme& t, bool focused) {
    int x = 0;
    for (size_t i = 0; i < options.size(); ++i) {
        bool off = (i < disabled.size() && disabled[i]) || !enabled;
        bool sel = static_cast<int>(i) == selected;
        if (vertical) {
            Rgb c = off ? scale(t.dim, 0.7) : (sel ? t.accent : t.text);
            p.text(0, static_cast<int>(i), sel ? "(\xE2\x80\xA2) " : "( ) ", focused && sel ? t.focus : t.border);
            p.text(4, static_cast<int>(i), options[i], c, sel ? Bold : Plain);
        } else {
            std::string text = " " + options[i] + " ";
            Rgb fg = off ? scale(t.dim, 0.7) : (sel ? t.accentText : t.text);
            Rgb bg = sel ? (focused ? t.focus : t.accent) : lerp(t.panel, t.text, 0.08);
            x = p.text(x, 0, text, fg, bg, sel ? Bold : Plain) + 1;
        }
    }
}

bool RadioGroup::handle(const Event& e) {
    if (e.type == EventType::Mouse) {
        int dir;
        if (isWheel(e, dir)) {
            select(selected - dir);
            return true;
        }
        if (e.action == MouseAction::Press && e.button == MouseButton::Left) {
            select(optionAt(e.x, e.y));
            return true;
        }
        return false;
    }
    int prev = vertical ? terminal::KeyUp : terminal::KeyLeft, next = vertical ? terminal::KeyDown : terminal::KeyRight;
    if (e.isKey(prev) || e.isKey(next)) {
        int step = e.isKey(prev) ? -1 : 1;
        for (int i = selected + step; i >= 0 && i < static_cast<int>(options.size()); i += step) {
            if (i < static_cast<int>(disabled.size()) && disabled[static_cast<size_t>(i)]) continue;
            select(i);
            break;
        }
        return true;
    }
    return false;
}

Slider::Slider(const std::string& l, double mn, double mx, double v) : label(l), min(mn), max(mx), value(v), step(0), labelWidth(0) {}

Rect Slider::track() const {
    int lw = label.empty() ? 0 : (labelWidth > 0 ? labelWidth : columns(label) + 1);
    std::string v = format ? format(value) : fmt("%g", value);
    int vw = 8;
    (void)v;
    return rect(lw, 0, std::max(1, bounds.width - lw - vw), 1);
}

void Slider::set(double v) {
    if (step > 0) v = min + std::floor((v - min) / step + 0.5) * step;
    v = std::max(std::min(min, max), std::min(std::max(min, max), v));
    if (v == value) return;
    value = v;
    if (onChange) onChange(value);
}

void Slider::draw(Painter& p, const Theme& t, bool focused) {
    Rect tr = track();
    if (!label.empty()) p.text(0, 0, label, focused ? t.focus : textColor(*this, t), focused ? Bold : Plain);
    double f = max == min ? 0 : (value - min) / (max - min);
    f = std::max(0.0, std::min(1.0, f));
    int knob = tr.x + static_cast<int>(f * (tr.width - 1) + 0.5);
    for (int x = tr.x; x < tr.right(); ++x) p.put(x, 0, x < knob ? 0x2501 : 0x2500, x < knob ? t.accent : t.border);  // ━ ─
    p.put(knob, 0, 0x25C6, focused ? t.focus : t.accent, Bold);  // ◆
    std::string v = format ? format(value) : fmt("%g", value);
    p.text(rect(tr.right() + 1, 0, std::max(0, p.width() - tr.right() - 1), 1), v, t.text, Align::Right);
}

bool Slider::handle(const Event& e) {
    double stepSize = step > 0 ? step : (max - min) / 50.0;
    if (e.type == EventType::Mouse) {
        int dir;
        if (isWheel(e, dir)) {
            set(value + dir * stepSize);
            return true;
        }
        if ((e.action == MouseAction::Press || e.action == MouseAction::Drag) && e.button == MouseButton::Left) {
            Rect tr = track();
            double f = tr.width > 1 ? static_cast<double>(e.x - tr.x) / (tr.width - 1) : 0;
            set(min + (max - min) * std::max(0.0, std::min(1.0, f)));
            return true;
        }
        return e.action == MouseAction::Release;
    }
    if (e.isKey(terminal::KeyLeft) || e.isKey(terminal::KeyDown)) {
        set(value - stepSize * (e.shift ? 10 : 1));
        return true;
    }
    if (e.isKey(terminal::KeyRight) || e.isKey(terminal::KeyUp)) {
        set(value + stepSize * (e.shift ? 10 : 1));
        return true;
    }
    if (e.isKey(terminal::KeyHome)) {
        set(min);
        return true;
    }
    if (e.isKey(terminal::KeyEnd)) {
        set(max);
        return true;
    }
    return false;
}

TextInput::TextInput(const std::string& ph) : placeholder(ph), maxLength(0), masked(false), cursor_(0), scroll_(0) {}

namespace {

std::vector<std::uint32_t> codePoints(const std::string& s) {
    std::vector<std::uint32_t> cps;
    for (size_t i = 0; i < s.size();) cps.push_back(nextCodePoint(s, i));
    return cps;
}

std::string fromCodePoints(const std::vector<std::uint32_t>& cps) {
    std::string s;
    for (size_t i = 0; i < cps.size(); ++i) appendUtf8(s, cps[i]);
    return s;
}

}  // namespace

void TextInput::setText(const std::string& s) {
    text = s;
    cursor_ = codePoints(s).size();
    scroll_ = 0;  // (an old scroll past the new text would show the field empty; draw() scrolls to the cursor)
}

void TextInput::draw(Painter& p, const Theme& t, bool focused) {
    int x = 0;
    if (!label.empty()) x = p.text(0, 0, label + " ", focused ? t.focus : t.text, focused ? Bold : Plain);
    int w = p.width() - x;
    if (w <= 0) return;
    Rgb bg = focused ? lerp(t.panel, t.focus, 0.18) : lerp(t.panel, t.text, 0.06);
    p.fill(rect(x, 0, w, 1), bg);
    std::vector<std::uint32_t> cps = codePoints(text);
    cursor_ = std::min(cursor_, cps.size());
    if (cursor_ < scroll_) scroll_ = cursor_;
    if (cursor_ >= scroll_ + static_cast<size_t>(w)) scroll_ = cursor_ - static_cast<size_t>(w) + 1;
    if (cps.empty() && !focused) {
        p.text(x, 0, truncate(placeholder, w), t.dim, bg, Italic);
    } else {
        for (size_t i = scroll_; i < cps.size() && static_cast<int>(i - scroll_) < w; ++i)
            p.put(x + static_cast<int>(i - scroll_), 0, masked ? 0x2022u : cps[i], t.text, bg);  // (•: a password)
    }
    if (focused && app()) app()->setCursor(p.area().x + x + static_cast<int>(cursor_ - scroll_), p.area().y);
}

bool TextInput::handle(const Event& e) {
    if (e.type == EventType::Mouse) {
        if (isPress(e)) {
            int x = label.empty() ? 0 : columns(label) + 1;
            size_t pos = scroll_ + static_cast<size_t>(std::max(0, e.x - x));
            cursor_ = std::min(pos, codePoints(text).size());
        }
        return true;
    }
    if (e.type != EventType::Key) return false;
    std::vector<std::uint32_t> cps = codePoints(text);
    // `text` is public: the program may have changed it (in a callback,
    // between two keys with no frame between): keep the cursor inside it.
    cursor_ = std::min(cursor_, cps.size());
    scroll_ = std::min(scroll_, cursor_);
    bool changed = false;
    if (e.isKey(terminal::KeyEnter)) {
        if (onSubmit) onSubmit(text);
        return true;
    }
    if (e.isKey(terminal::KeyEscape)) {
        if (onCancel) onCancel();
        return static_cast<bool>(onCancel);
    }
    if (e.isKey(terminal::KeyLeft)) {
        if (cursor_ > 0) --cursor_;
    } else if (e.isKey(terminal::KeyRight)) {
        if (cursor_ < cps.size()) ++cursor_;
    } else if (e.isKey(terminal::KeyHome) || (e.ctrl && e.key == 'a')) {
        cursor_ = 0;
    } else if (e.isKey(terminal::KeyEnd) || (e.ctrl && e.key == 'e')) {
        cursor_ = cps.size();
    } else if (e.isKey(terminal::KeyBackspace)) {
        if (cursor_ > 0) {
            cps.erase(cps.begin() + static_cast<long>(cursor_ - 1));
            --cursor_;
            changed = true;
        }
    } else if (e.isKey(terminal::KeyDelete)) {
        if (cursor_ < cps.size()) {
            cps.erase(cps.begin() + static_cast<long>(cursor_));
            changed = true;
        }
    } else if (e.ctrl && e.key == 'u') {
        cps.clear();
        cursor_ = 0;
        changed = true;
    } else if (!e.ctrl && !e.alt && e.key >= 32 && e.key < terminal::KeyUp) {
        std::uint32_t cp = static_cast<std::uint32_t>(e.key);
        // Never a control character (C1, DEL), bidi override or invalid code
        // point in the text: it is the program's data, used beyond the screen.
        if (!isSafeCodePoint(cp)) return true;
        if (accept && !accept(cp)) return true;
        if (maxLength && cps.size() >= maxLength) return true;
        cps.insert(cps.begin() + static_cast<long>(cursor_), cp);
        ++cursor_;
        changed = true;
    } else {
        return false;  // Tab, arrows up/down, function keys: not ours
    }
    if (changed) {
        text = fromCodePoints(cps);
        if (onChange) onChange(text);
    }
    return true;
}

// ----------------------------------------------------------------- ListBox --

ListBox::ListBox() : selected(-1), border(false), top_(0) {}

void ListBox::setItems(const std::vector<std::string>& texts) {
    items.clear();
    for (size_t i = 0; i < texts.size(); ++i) {
        Item it = {texts[i], std::string(), false, rgb(255, 255, 255)};
        items.push_back(it);
    }
    if (selected >= static_cast<int>(items.size())) selected = static_cast<int>(items.size()) - 1;
}

Rect ListBox::listArea() const {
    Rect r = rect(0, 0, bounds.width, bounds.height);
    return border ? inset(r, 1) : r;
}

void ListBox::ensureVisible() {
    int h = listArea().height;
    if (h <= 0 || selected < 0) return;
    if (selected < top_) top_ = selected;
    if (selected >= top_ + h) top_ = selected - h + 1;
}

void ListBox::draw(Painter& p, const Theme& t, bool focused) {
    if (border) p.box(p.bounds(), focused ? t.focus : t.border, Border::Rounded, title.empty() ? title : " " + title + " ");
    Rect a = listArea();
    int n = static_cast<int>(items.size());
    top_ = std::max(0, std::min(top_, std::max(0, n - a.height)));
    bool scrollBar = n > a.height && a.height > 0;
    int textRight = a.right() - (scrollBar ? 1 : 0);  // keep the bar's column free
    for (int row = 0; row < a.height && top_ + row < n; ++row) {
        const Item& it = items[static_cast<size_t>(top_ + row)];
        bool sel = top_ + row == selected;
        Rgb fg = sel ? t.accentText : (it.useColor ? it.color : t.text);
        int y = a.y + row;
        // Unselected rows: the panel inside the frame; borderless, whatever
        // is under the list (the panel it sits in, not the screen's black).
        if (sel) p.fill(rect(a.x, y, a.width, 1), focused ? t.focus : lerp(t.panel, t.accent, 0.5));
        else if (border) p.fill(rect(a.x, y, a.width, 1), t.panel);
        int rw = it.right.empty() ? 0 : columns(it.right) + 1;
        p.text(rect(a.x + 1, y, textRight - a.x - 1 - rw, 1), it.text, fg, Align::Left, sel ? Bold : Plain);
        if (rw) p.text(textRight - rw, y, it.right, sel ? fg : t.dim);
    }
    // Scroll bar when the list is longer than the view.
    if (n > a.height && a.height > 0) {
        int thumb = std::max(1, a.height * a.height / n);
        int pos = (a.height - thumb) * top_ / std::max(1, n - a.height);
        for (int y = 0; y < a.height; ++y) p.put(a.right() - 1, a.y + y, y >= pos && y < pos + thumb ? 0x2588 : 0x2502, t.border);
    }
}

bool ListBox::handle(const Event& e) {
    int n = static_cast<int>(items.size());
    int old = selected;
    Rect a = listArea();
    if (e.type == EventType::Mouse) {
        int dir;
        if (isWheel(e, dir)) {
            top_ = std::max(0, std::min(top_ - dir * 3, std::max(0, n - a.height)));
            return true;
        }
        if (isPress(e)) {
            int i = top_ + e.y - a.y;
            if (i >= 0 && i < n && e.y >= a.y && e.y < a.bottom()) {
                if (i == selected && onActivate) onActivate(i);
                selected = i;
            }
        }
        if (selected != old && onSelect) onSelect(selected);
        return true;
    }
    if (e.isKey(terminal::KeyUp)) selected = std::max(0, selected - 1);
    else if (e.isKey(terminal::KeyDown)) selected = std::min(n - 1, selected + 1);
    else if (e.isKey(terminal::KeyPageUp)) selected = std::max(0, selected - std::max(1, a.height - 1));
    else if (e.isKey(terminal::KeyPageDown)) selected = std::min(n - 1, selected + std::max(1, a.height - 1));
    else if (e.isKey(terminal::KeyHome)) selected = n > 0 ? 0 : -1;
    else if (e.isKey(terminal::KeyEnd)) selected = n - 1;
    else if (isActivate(e) && selected >= 0) {
        if (onActivate) onActivate(selected);
        return true;
    } else {
        return false;
    }
    ensureVisible();
    if (selected != old && onSelect) onSelect(selected);
    return true;
}

// ------------------------------------------------------------------- Table --

Table::Column::Column(const std::string& t, int w, Align a) : title(t), width(w), align(a), sortable(true) {}

Table::Table()
    : selected(-1), border(true), scrollBar(true), sortable(true), autoSort(true), sortColumn(-1), sortAscending(true), top_(0),
      shownSelected_(-2), barDrag_(false) {}

// Rows that fit under the header.
int Table::visibleRows() const { return std::max(0, bounds.height - 1 - (border ? 2 : 0)); }
bool Table::barShown() const { return scrollBar && static_cast<int>(rows.size()) > visibleRows() && visibleRows() > 0; }

void Table::addColumn(const std::string& t, int width, Align align) { columns.push_back(Column(t, width, align)); }

Table& Table::setColumnWidth(int column, int width) {
    if (column >= 0 && column < static_cast<int>(columns.size())) columns[static_cast<size_t>(column)].width = width;
    return *this;
}

namespace {

// Leading number of a cell (after spaces); false when it does not start with one.
bool leadingNumber(const std::string& s, double& v) {
    const char* begin = s.c_str();
    char* end = 0;
    v = std::strtod(begin, &end);
    return end != begin && !std::isnan(v);
}

bool defaultCellLess(const std::string& a, const std::string& b) {
    double va, vb;
    const bool na = leadingNumber(a, va), nb = leadingNumber(b, vb);
    if (na && nb && va != vb) return va < vb;
    if (na != nb) return na;  // numbers first
    for (size_t i = 0; i < a.size() && i < b.size(); ++i) {
        int ca = std::tolower(static_cast<unsigned char>(a[i])), cb = std::tolower(static_cast<unsigned char>(b[i]));
        if (ca != cb) return ca < cb;
    }
    return a.size() < b.size();
}

}  // namespace

int Table::fitWidth(size_t c) const {
    int w = ui::columns(this->columns[c].title) + 2;  // room for " ▲"
    for (size_t r = 0; r < rows.size(); ++r)
        if (c < rows[r].size()) w = std::max(w, ui::columns(rows[r][c]));
    return w;
}

std::vector<Rect> Table::columnRects() const {
    Rect a = rect(0, 0, bounds.width, bounds.height);
    if (border) a = inset(a, 1);
    if (border && a.width > 2) {  // a column of space inside the frame (the scroll bar's)
        a.x += 1;
        a.width -= 2;
    } else if (!border && barShown() && a.width > 1) {
        a.width -= 1;  // the scroll bar's column
    }
    std::vector<Size> sizes;
    for (size_t i = 0; i < columns.size(); ++i) {
        const int w = columns[i].width;
        sizes.push_back(w > 0 ? fixed(w) : (w < 0 ? fixed(fitWidth(i)) : flex()));
    }
    return splitColumns(rect(a.x, a.y, std::max(0, a.width), 1), sizes, 1);
}

int Table::columnAt(int x) const {
    std::vector<Rect> cols = columnRects();
    for (size_t i = 0; i < cols.size(); ++i)
        if (x >= cols[i].x && x < cols[i].right()) return static_cast<int>(i);
    return -1;
}

Extent Table::preferredSize(int, int) const {
    int w = 0;
    for (size_t i = 0; i < columns.size(); ++i) {
        const int cw = columns[i].width;
        w += (cw > 0 ? cw : (cw < 0 ? fitWidth(i) : ui::columns(columns[i].title) + 2)) + (i ? 1 : 0);
    }
    int h = 1 + static_cast<int>(rows.size());
    if (border) {
        w += 2;
        h += 2;
    }
    return extent(w, h);
}

bool Table::rowLess(int column, const std::vector<std::string>& a, const std::vector<std::string>& b) const {
    static const std::string none;
    const size_t c = static_cast<size_t>(column);
    const std::string& x = c < a.size() ? a[c] : none;
    const std::string& y = c < b.size() ? b[c] : none;
    const Column& col = columns[c];
    if (!sortAscending) return col.less ? col.less(y, x) : defaultCellLess(y, x);
    return col.less ? col.less(x, y) : defaultCellLess(x, y);
}

// Sorts `rows` by sortColumn (stable), keeping the selection on its row.
void Table::applySort() {
    if (!autoSort || sortColumn < 0 || sortColumn >= static_cast<int>(columns.size())) return;
    bool sorted = true;
    for (size_t i = 1; i < rows.size() && sorted; ++i)
        if (rowLess(sortColumn, rows[i], rows[i - 1])) sorted = false;
    if (sorted) return;
    std::vector<size_t> order(rows.size());
    for (size_t i = 0; i < order.size(); ++i) order[i] = i;
    const Table* self = this;
    const int col = sortColumn;
    std::stable_sort(order.begin(), order.end(),
                     [self, col](size_t a, size_t b) { return self->rowLess(col, self->rows[a], self->rows[b]); });
    std::vector<std::vector<std::string> > next(rows.size());
    int sel = -1;
    for (size_t i = 0; i < order.size(); ++i) {
        next[i].swap(rows[order[i]]);
        if (static_cast<int>(order[i]) == selected) sel = static_cast<int>(i);
    }
    rows.swap(next);
    if (selected >= 0) selected = sel;
}

void Table::sortBy(int column, bool ascending) {
    if (column >= static_cast<int>(columns.size()) || column < -1) return;
    sortColumn = column;
    sortAscending = ascending;
    applySort();
    if (onSort) onSort(sortColumn, sortAscending);
}

void Table::draw(Painter& p, const Theme& t, bool focused) {
    Rect a = p.bounds();
    if (border) {
        p.box(a, focused ? t.focus : t.border, Border::Rounded, title.empty() ? title : " " + title + " ");
        a = inset(a, 1);
    }
    if (a.empty() || columns.empty()) return;
    applySort();
    std::vector<Rect> cols = columnRects();
    for (size_t i = 0; i < columns.size(); ++i) {
        const bool sortedHere = static_cast<int>(i) == sortColumn;
        Rect tr = cols[i];
        if (sortedHere) tr.width = std::max(0, tr.width - 2);
        p.text(tr, columns[i].title, t.accent, columns[i].align, Bold | Underline);
        if (sortedHere && cols[i].width > 0) {
            int x = cols[i].right() - 1;
            if (columns[i].align == Align::Left) x = std::min(x, tr.x + ui::columns(columns[i].title) + 1);
            p.put(x, tr.y, sortAscending ? 0x25B2 : 0x25BC, t.accent, Bold);  // ▲ ▼
        }
    }
    int h = a.height - 1, n = static_cast<int>(rows.size());
    if (selected >= 0 && selected != shownSelected_) {  // a new selection: into view (else the wheel's scrolling stays)
        if (selected < top_) top_ = selected;
        if (selected >= top_ + h) top_ = selected - h + 1;
    }
    shownSelected_ = selected;
    top_ = std::max(0, std::min(top_, std::max(0, n - h)));
    for (int r = 0; r < h && top_ + r < n; ++r) {
        int y = a.y + 1 + r;
        bool sel = top_ + r == selected;
        if (sel) p.fill(rect(a.x, y, a.width, 1), focused ? t.focus : lerp(t.panel, t.accent, 0.5));
        const std::vector<std::string>& row = rows[static_cast<size_t>(top_ + r)];
        for (size_t c = 0; c < columns.size() && c < row.size(); ++c) {
            Rect cr = rect(cols[c].x, y, cols[c].width, 1);
            p.text(cr, row[c], sel ? t.accentText : t.text, columns[c].align);
        }
    }
    if (scrollBar && n > h && h > 0) {  // ▐ thumb on │, as the lists
        const int x = a.right() - 1, thumb = std::max(1, h * h / n), pos = (h - thumb) * top_ / std::max(1, n - h);
        for (int i = 0; i < h; ++i) p.put(x, a.y + 1 + i, i >= pos && i < pos + thumb ? 0x2588 : 0x2502, t.border);
    }
}

bool Table::handle(const Event& e) {
    int n = static_cast<int>(rows.size()), old = selected;
    int headerY = border ? 2 : 1;
    int h = bounds.height - headerY - (border ? 1 : 0);
    if (e.type == EventType::Mouse) {
        int dir;
        if (isWheel(e, dir)) {
            top_ = std::max(0, std::min(top_ - dir * 3, std::max(0, n - h)));
            return true;
        }
        // the scroll bar: a click or a drag on it scrolls there
        const int barX = bounds.width - (border ? 2 : 1);
        if (e.action == MouseAction::Release) barDrag_ = false;
        if (barShown() && e.button == MouseButton::Left &&
            ((e.action == MouseAction::Press && e.x == barX && e.y >= headerY && e.y < headerY + h) ||
             (e.action == MouseAction::Drag && barDrag_))) {
            barDrag_ = true;
            const int at = std::max(0, std::min(h - 1, e.y - headerY));
            top_ = h > 1 ? (n - h) * at / (h - 1) : 0;
            top_ = std::max(0, std::min(top_, std::max(0, n - h)));
            return true;
        }
        if (isPress(e)) {
            if (e.y == headerY - 1) {
                int c = columnAt(e.x);
                if (sortable && c >= 0 && columns[static_cast<size_t>(c)].sortable)
                    sortBy(c, c == sortColumn ? !sortAscending : true);
                return true;
            }
            int i = top_ + e.y - headerY;
            if (e.y >= headerY && i >= 0 && i < n) {
                if (i == selected && onActivate) onActivate(i);
                selected = i;
            }
        }
        if (selected != old && onSelect) onSelect(selected);
        return true;
    }
    if (sortable && (e.isChar('<') || e.isChar('>')) && !columns.empty()) {
        const int nc = static_cast<int>(columns.size());
        const int step = e.isChar('<') ? -1 : 1;
        int c = sortColumn < 0 ? (step > 0 ? -1 : nc) : sortColumn;
        for (int k = 0; k < nc; ++k) {
            c = (c + step + nc) % nc;
            if (columns[static_cast<size_t>(c)].sortable) break;
        }
        if (columns[static_cast<size_t>(c)].sortable) sortBy(c, true);
        if (selected != old && onSelect) onSelect(selected);
        return true;
    }
    if (sortable && e.isChar('/') && sortColumn >= 0) {
        sortBy(sortColumn, !sortAscending);
        if (selected != old && onSelect) onSelect(selected);
        return true;
    }
    if (e.isKey(terminal::KeyUp)) selected = std::max(0, selected - 1);
    else if (e.isKey(terminal::KeyDown)) selected = std::min(n - 1, selected + 1);
    else if (e.isKey(terminal::KeyPageUp)) selected = std::max(0, selected - std::max(1, h - 1));
    else if (e.isKey(terminal::KeyPageDown)) selected = std::min(n - 1, selected + std::max(1, h - 1));
    else if (e.isKey(terminal::KeyHome)) selected = n > 0 ? 0 : -1;
    else if (e.isKey(terminal::KeyEnd)) selected = n - 1;
    else if (isActivate(e) && selected >= 0) {
        if (onActivate) onActivate(selected);
        return true;
    } else {
        return false;
    }
    if (selected != old && onSelect) onSelect(selected);
    return true;
}

// -------------------------------------------------------------------- Tabs --

// Columns of tab i: its name, padding on both sides, and " ×" when closable.
int Tabs::tabWidth(size_t i, int pad) const { return columns(tabs[i]) + 2 * pad + (closable ? 2 : 0); }

// Tabs pad each name with a space on both sides; when they would not fit the
// width they drop the padding (compact).
int Tabs::padding() const {
    int total = 0;
    for (size_t i = 0; i < tabs.size(); ++i) total += tabWidth(i, 1) + 1;
    return total - 1 <= bounds.width ? 1 : 0;
}

Extent Tabs::preferredSize(int, int) const {
    int total = 0;
    for (size_t i = 0; i < tabs.size(); ++i) total += tabWidth(i, 1) + 1;
    return extent(std::max(0, total - 1), 1);
}

int Tabs::tabAt(int x) const {
    int pos = 0, pad = padding();
    for (size_t i = 0; i < tabs.size(); ++i) {
        int w = tabWidth(i, pad);
        if (x >= pos && x < pos + w) return static_cast<int>(i);
        pos += w + 1;
    }
    return -1;
}

int Tabs::closeAt(int x) const {
    if (!closable) return -1;
    int pos = 0, pad = padding();
    for (size_t i = 0; i < tabs.size(); ++i) {
        int w = tabWidth(i, pad);
        if (x == pos + pad + columns(tabs[i]) + 1) return static_cast<int>(i);  // the ×
        pos += w + 1;
    }
    return -1;
}

void Tabs::close(int index) {
    const int n = static_cast<int>(tabs.size());
    if (index < 0 || index >= n) return;
    const int old = selected;
    const bool closedSelected = index == selected;
    if (removeOnClose) {
        tabs.erase(tabs.begin() + index);
        if (index < selected) --selected;
        selected = std::max(0, std::min(selected, n - 2));
    }
    if (onClose) onClose(index);
    if (removeOnClose && (selected != old || closedSelected) && !tabs.empty() && onChange) onChange(selected);
}

void Tabs::draw(Painter& p, const Theme& t, bool focused) {
    int x = 0;
    const std::string pad(static_cast<size_t>(padding()), ' ');
    for (size_t i = 0; i < tabs.size(); ++i) {
        bool sel = static_cast<int>(i) == selected;
        Rgb fg = sel ? t.accentText : t.text;
        Rgb bg = sel ? (focused ? t.focus : t.accent) : lerp(t.panel, t.text, 0.06);
        x = p.text(x, 0, pad + tabs[i], fg, bg, sel ? Bold : Plain);
        if (closable) {
            x = p.text(x, 0, " ", fg, bg);
            x = p.text(x, 0, "\xC3\x97", sel ? fg : t.dim, bg);  // ×
        }
        x = p.text(x, 0, pad, fg, bg);
        x = p.text(x, 0, " ", t.border) ;
    }
    if (p.height() > 1) p.hline(0, 1, p.width(), t.border);
}

bool Tabs::handle(const Event& e) {
    int old = selected, n = static_cast<int>(tabs.size());
    if (isPress(e)) {
        int c = closeAt(e.x);
        if (c >= 0 && e.y == 0) {
            close(c);
            return true;
        }
        int i = tabAt(e.x);
        if (i >= 0) selected = i;
    } else if (e.isKey(terminal::KeyLeft)) {
        selected = (selected + n - 1) % std::max(1, n);
    } else if (e.isKey(terminal::KeyRight)) {
        selected = (selected + 1) % std::max(1, n);
    } else if (closable && (e.isKey(terminal::KeyDelete) || (e.ctrl && !e.alt && (e.key == 'w' || e.key == 'W')))) {
        close(selected);
        return true;
    } else {
        return e.type == EventType::Mouse;
    }
    if (selected != old && onChange) onChange(selected);
    return true;
}

// -------------------------------------------------------------------- Menu --

Menu::Menu() : selected(0) {}

void Menu::addItem(const std::string& text, const std::string& shortcut, bool checked) {
    Item it = {text, shortcut, false, false, checked};
    items.push_back(it);
}

void Menu::addSeparator() {
    Item it = {std::string(), std::string(), true, true, false};
    items.push_back(it);
}

void Menu::place(int x, int y, const Rect& screen) {
    int w = columns(title) + 4, h = static_cast<int>(items.size()) + 2;
    for (size_t i = 0; i < items.size(); ++i) w = std::max(w, columns(items[i].text) + columns(items[i].shortcut) + 7);
    w = std::min(w, screen.width);
    h = std::min(h, screen.height);
    x = std::max(screen.x, std::min(x, screen.right() - w));
    y = std::max(screen.y, std::min(y, screen.bottom() - h));
    bounds = rect(x, y, w, h);
    if (selected < 0 || selected >= static_cast<int>(items.size()) || items[static_cast<size_t>(selected)].separator) {
        selected = -1;
        move(1);
    }
}

void Menu::move(int dir) {
    int n = static_cast<int>(items.size());
    for (int k = 0; k < n; ++k) {
        selected = (selected + dir + n) % n;
        const Item& it = items[static_cast<size_t>(selected)];
        if (!it.separator && !it.disabled) return;
    }
}

void Menu::draw(Painter& p, const Theme& t, bool) {
    p.panel(p.bounds(), t.focus, t.panel, Border::Rounded, title.empty() ? title : " " + title + " ");
    for (size_t i = 0; i < items.size(); ++i) {
        int y = 1 + static_cast<int>(i);
        if (y >= p.height() - 1) break;
        const Item& it = items[i];
        if (it.separator) {
            p.hline(1, y, p.width() - 2, t.border);
            p.put(0, y, 0x251C, t.focus);               // ├ joined to the frame
            p.put(p.width() - 1, y, 0x2524, t.focus);   // ┤
            continue;
        }
        bool sel = static_cast<int>(i) == selected;
        Rgb fg = it.disabled ? t.dim : (sel ? t.accentText : t.text);
        if (sel) p.fill(rect(1, y, p.width() - 2, 1), t.accent);
        p.put(2, y, it.checked ? 0x2713 : ' ', sel ? fg : t.accent);  // ✓
        int sw = columns(it.shortcut);
        p.text(rect(4, y, p.width() - 6 - sw, 1), it.text, fg, Align::Left, sel ? Bold : Plain);
        if (sw) p.text(p.width() - 2 - sw, y, it.shortcut, sel ? fg : t.dim);
    }
}

bool Menu::handle(const Event& e) {
    App* a = app();
    if (e.type == EventType::Mouse) {
        int i = e.y - 1;
        bool onItem = i >= 0 && i < static_cast<int>(items.size()) && !items[static_cast<size_t>(i)].separator &&
                      !items[static_cast<size_t>(i)].disabled;
        if (onItem && (e.action == MouseAction::Move || e.action == MouseAction::Drag || e.action == MouseAction::Press)) selected = i;
        if (onItem && e.action == MouseAction::Release) {
            // A copy: onPick may refill this menu (fillMenu replaces onPick)
            // or destroy it; nothing of the menu is used after the call.
            std::function<void(int)> pick = onPick;
            if (a) a->closePopup(*this);
            if (pick) pick(i);
        }
        return true;
    }
    if (e.isKey(terminal::KeyUp)) move(-1);
    else if (e.isKey(terminal::KeyDown)) move(1);
    else if (isActivate(e) && selected >= 0) {
        const int index = selected;
        std::function<void(int)> pick = onPick;
        if (a) a->closePopup(*this);
        if (pick) pick(index);
    } else if (e.isKey(terminal::KeyEscape)) {
        if (a) a->closePopup(*this);
    } else {
        return true;  // a menu swallows everything else while open
    }
    return true;
}

// ------------------------------------------------------------------ Dialog --

Dialog::Dialog() : buttons(1, "OK"), selected(0) {}

void Dialog::place(const Rect& screen, int width) {
    width = std::min(width, screen.width - 2);
    int lines = static_cast<int>(wrap(message, width - 4).size());
    bounds = centered(screen, width, lines + 5);
}

int Dialog::buttonAt(int x, int y) const {
    if (y != bounds.height - 2) return -1;
    int total = 0;
    for (size_t i = 0; i < buttons.size(); ++i) total += columns(buttons[i]) + 4 + 1;
    int pos = (bounds.width - total) / 2;
    for (size_t i = 0; i < buttons.size(); ++i) {
        int w = columns(buttons[i]) + 4;
        if (x >= pos && x < pos + w) return static_cast<int>(i);
        pos += w + 1;
    }
    return -1;
}

void Dialog::draw(Painter& p, const Theme& t, bool) {
    p.panel(p.bounds(), t.focus, t.panel, Border::Double, title.empty() ? title : " " + title + " ");
    p.paragraph(rect(2, 2, p.width() - 4, p.height() - 5), message, t.text);
    int total = 0;
    for (size_t i = 0; i < buttons.size(); ++i) total += columns(buttons[i]) + 4 + 1;
    int x = (p.width() - total) / 2;
    for (size_t i = 0; i < buttons.size(); ++i) {
        bool sel = static_cast<int>(i) == selected;
        x = p.text(x, p.height() - 2, "[ " + buttons[i] + " ]", sel ? t.accentText : t.text, sel ? t.accent : t.panel,
                   sel ? Bold : Plain) + 1;
    }
}

bool Dialog::handle(const Event& e) {
    App* a = app();
    int n = static_cast<int>(buttons.size());
    int pick = -2;
    if (e.type == EventType::Mouse) {
        int i = buttonAt(e.x, e.y);
        if (i >= 0 && e.action == MouseAction::Press) selected = i;
        if (i >= 0 && e.action == MouseAction::Release) pick = i;
    } else if (e.isKey(terminal::KeyLeft) || e.isKey(terminal::KeyBackTab)) {
        selected = (selected + n - 1) % std::max(1, n);
    } else if (e.isKey(terminal::KeyRight) || e.isKey(terminal::KeyTab)) {
        selected = (selected + 1) % std::max(1, n);
    } else if (isActivate(e)) {
        pick = selected;
    } else if (e.isKey(terminal::KeyEscape)) {
        pick = -1;
    }
    if (pick != -2) {
        // A copy: onClose may open another message (App::message reuses
        // this dialog and replaces onClose) or destroy the dialog.
        std::function<void(int)> close = onClose;
        if (a) a->closePopup(*this);
        if (close) close(pick);
    }
    return true;
}

}  // namespace ui
}  // namespace gfx
