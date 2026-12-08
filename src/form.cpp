// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   src/form.cpp
//
//  What this file does
//  -------------------
//  Implementation of form.h: fields bound to variables, the automatic
//  label / field layout with scrolling, and the routing of drawing, keys
//  and mouse to the child widgets.
//
//      gfx::ui::Form form;
//      form.text("Name", &name).check("Enabled", &on);
//      app.add(form);
//
//  How it fits in
//  --------------
//  The App sees one widget.  place() gives every child bounds in screen
//  cells (the form's position + the field's place - the scroll), so a
//  child behaves exactly as if the App held it: draw() gets a sub-Painter
//  at those bounds (clipped to the form), handle() gets mouse coordinates
//  local to the child.  adopt() hands the children the App pointer with
//  App::adopt (they are not added to the App's drawn list).
//
//  Contributing
//  ------------
//  * Everything that moves fields (bounds, scroll, hidden widgets) goes
//    through place(), called at the start of draw() and handle().
//  * A child's callback may call clear(): draw() and handle() hold a Busy
//    guard so the children are only deleted after they return (never while
//    one of them is running).
//  * Keep the focus a Widget pointer validated against focusOrder(), so
//    fields can be hidden or disabled at any time.
// ============================================================================
#include "graphicx/form.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace gfx {
namespace ui {

using terminal::EventType;
using terminal::MouseAction;
using terminal::MouseButton;

namespace {

// Digits after the point that show a step (0.25 -> 2; >= 1 -> 0).
int digitsFor(double step) {
    if (step <= 0) return 1;
    int d = 0;
    while (d < 4 && std::fabs(step * std::pow(10.0, d) - std::floor(step * std::pow(10.0, d) + 0.5)) > 1e-9) ++d;
    return d;
}

std::string fixedText(double v, int decimals) {
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.*f", decimals, v);
    return buf;
}

}  // namespace

Form::Form()
    : autoRefresh(true),
      labelWidth(0),
      fieldWidth(0),
      gap(0),
      focus_(0),
      capture_(0),
      scroll_(0),
      viewWidth_(0),
      bar_(false),
      busy_(0) {}

Form::~Form() {}

// Marks the form busy for a scope; the last one out deletes what clear()
// retired meanwhile.
struct Form::Busy {
    explicit Busy(Form& f) : form(f) { ++form.busy_; }
    ~Busy() {
        if (--form.busy_ == 0) form.retired_.clear();
    }
    Form& form;

private:
    Busy(const Busy&);
    Busy& operator=(const Busy&);
};

template <class W>
W& Form::own(W* w) {
    owned_.push_back(std::unique_ptr<Widget>(w));
    return *w;
}

Form::Field& Form::addField(Kind kind, const std::string& label) {
    Field f;
    f.kind = kind;
    f.label = label;
    f.height = 1;
    f.fullWidth = false;
    f.fit = 0;
    f.section = false;
    f.open = true;
    f.area = rect(0, 0, 0, 0);
    fields_.push_back(f);
    return fields_.back();
}

void Form::changed(const std::string& label) {
    if (onFieldChange) onFieldChange(label);
    if (onChange) onChange();
}

// ------------------------------------------------------------------ fields --

Form& Form::text(const std::string& label, std::string* value, const std::string& placeholder) {
    TextInput& in = own(new TextInput(placeholder));
    if (value) in.setText(*value);
    Form* self = this;
    in.onChange = [self, value, label](const std::string& s) {
        if (value) *value = s;
        self->changed(label);
    };
    in.onSubmit = [self](const std::string&) {
        self->moveFocus(1);
        self->scrollToFocus();
    };
    Field& f = addField(Field_, label);
    f.widgets.push_back(&in);
    TextInput* p = &in;
    f.pull = [p, value]() {
        if (value && p->text != *value) p->setText(*value);
    };
    return *this;
}

Form& Form::password(const std::string& label, std::string* value, const std::string& placeholder) {
    text(label, value, placeholder);
    static_cast<TextInput*>(fields_.back().widgets.back())->masked = true;
    return *this;
}

Form& Form::number(const std::string& label, int* value, int min, int max, int step) {
    SpinBox& s = own(new SpinBox(std::string(), min, max, value ? *value : min, step));
    s.decimals = 0;
    Form* self = this;
    s.onChange = [self, value, label](double v) {
        if (value) *value = static_cast<int>(std::floor(v + 0.5));
        self->changed(label);
    };
    Field& f = addField(Field_, label);
    f.widgets.push_back(&s);
    f.fit = -1;
    SpinBox* p = &s;
    f.pull = [p, value]() {
        if (value && p->value != *value) p->value = *value;
    };
    return *this;
}

Form& Form::number(const std::string& label, double* value, double min, double max, double step, int decimals) {
    SpinBox& s = own(new SpinBox(std::string(), min, max, value ? *value : min, step));
    s.decimals = decimals;
    Form* self = this;
    s.onChange = [self, value, label](double v) {
        if (value) *value = v;
        self->changed(label);
    };
    Field& f = addField(Field_, label);
    f.widgets.push_back(&s);
    f.fit = -1;
    SpinBox* p = &s;
    f.pull = [p, value]() {
        if (value && p->value != *value) p->value = *value;
    };
    return *this;
}

Form& Form::slider(const std::string& label, double min, double max, double* value, double step) {
    Slider& sl = own(new Slider(std::string(), min, max, value ? *value : min));
    sl.step = step;
    const int digits = step > 0 ? digitsFor(step) : (max - min >= 50 ? 0 : 2);
    sl.format = [digits](double v) { return fixedText(v, digits); };
    Form* self = this;
    sl.onChange = [self, value, label](double v) {
        if (value) *value = v;
        self->changed(label);
    };
    Field& f = addField(Field_, label);
    f.widgets.push_back(&sl);
    Slider* p = &sl;
    f.pull = [p, value]() {
        if (value && p->value != *value) p->value = *value;
    };
    return *this;
}

Form& Form::slider(const std::string& label, int min, int max, int* value, int step) {
    Slider& sl = own(new Slider(std::string(), min, max, value ? *value : min));
    sl.step = std::max(1, step);
    sl.format = [](double v) { return fixedText(v, 0); };
    Form* self = this;
    sl.onChange = [self, value, label](double v) {
        if (value) *value = static_cast<int>(std::floor(v + 0.5));
        self->changed(label);
    };
    Field& f = addField(Field_, label);
    f.widgets.push_back(&sl);
    Slider* p = &sl;
    f.pull = [p, value]() {
        if (value && p->value != *value) p->value = *value;
    };
    return *this;
}

Form& Form::check(const std::string& label, bool* value) {
    Toggle& tg = own(new Toggle(std::string(), value ? *value : false));
    Form* self = this;
    tg.onChange = [self, value, label](bool b) {
        if (value) *value = b;
        self->changed(label);
    };
    Field& f = addField(Field_, label);
    f.widgets.push_back(&tg);
    f.fit = -1;
    Toggle* p = &tg;
    f.pull = [p, value]() {
        if (value) p->checked = *value;
    };
    return *this;
}

Form& Form::choice(const std::string& label, const std::vector<std::string>& options, int* value) {
    Dropdown& d = own(new Dropdown(std::string(), options, value ? *value : 0));
    Form* self = this;
    d.onChange = [self, value, label](int i) {
        if (value) *value = i;
        self->changed(label);
    };
    Field& f = addField(Field_, label);
    f.widgets.push_back(&d);
    f.fit = -1;
    Dropdown* p = &d;
    f.pull = [p, value]() {
        if (value) p->selected = *value;
    };
    return *this;
}

Form& Form::button(const std::string& label, std::function<void()> onPress) {
    Button& b = own(new Button(label));
    b.onPress = onPress;
    if (fields_.empty() || fields_.back().kind != Buttons_) addField(Buttons_, std::string());
    fields_.back().widgets.push_back(&b);
    return *this;
}

Form& Form::separator(const std::string& title) {
    Field& f = addField(Separator_, std::string());
    f.text = title;
    f.height = fields_.size() > 1 ? 2 : 1;
    return *this;
}

Form& Form::section(const std::string& title, bool open) {
    separator(title);
    fields_.back().section = true;
    fields_.back().open = open;
    return *this;
}

bool Form::setSectionOpen(const std::string& title, bool open) {
    for (size_t i = 0; i < fields_.size(); ++i)
        if (fields_[i].kind == Separator_ && fields_[i].section && fields_[i].text == title) {
            fields_[i].open = open;
            return true;
        }
    return false;
}

bool Form::sectionOpen(const std::string& title) const {
    for (size_t i = 0; i < fields_.size(); ++i)
        if (fields_[i].kind == Separator_ && fields_[i].section && fields_[i].text == title) return fields_[i].open;
    return false;
}

std::vector<std::string> Form::sectionTitles() const {
    std::vector<std::string> titles;
    for (size_t i = 0; i < fields_.size(); ++i)
        if (fields_[i].kind == Separator_ && fields_[i].section) titles.push_back(fields_[i].text);
    return titles;
}

Form& Form::note(const std::string& text) {
    Field& f = addField(Note_, std::string());
    f.text = text;
    return *this;
}

Form& Form::add(const std::string& label, Widget& widget, int height) {
    Field& f = addField(Custom_, label);
    f.widgets.push_back(&widget);
    f.height = std::max(1, height);
    f.fullWidth = label.empty();
    return *this;
}

void Form::clear() {
    fields_.clear();
    if (busy_ > 0) {
        // A child may be running (its callback called clear()): keep the
        // widgets alive, hidden, until handle() / draw() return.
        for (size_t i = 0; i < owned_.size(); ++i) {
            owned_[i]->visible = false;
            retired_.push_back(std::move(owned_[i]));
        }
    }
    owned_.clear();
    focus_ = capture_ = 0;
    scroll_ = 0;
}

// ----------------------------------------------------------------- binding --

void Form::refresh() {
    for (size_t i = 0; i < fields_.size(); ++i)
        if (fields_[i].pull) fields_[i].pull();
}

// ------------------------------------------------------------------ layout --

int Form::labelColumns() const {
    if (labelWidth > 0) return labelWidth;
    int w = 0;
    for (size_t i = 0; i < fields_.size(); ++i) {
        const Field& f = fields_[i];
        if ((f.kind == Field_ || f.kind == Custom_) && !f.fullWidth) w = std::max(w, columns(f.label));
    }
    return w > 0 ? w + 2 : 0;
}

namespace {

bool shown(const Widget* w) { return w->visible; }

}  // namespace

int Form::layoutFields(int width) const {
    const int lw = std::min(labelColumns(), std::max(0, width - 4));
    const int avail = std::max(0, width - lw);
    int y = 0;
    bool any = false;
    bool hidden = false;  // inside a closed section
    for (size_t i = 0; i < fields_.size(); ++i) {
        Field& f = fields_[i];
        f.area = rect(0, 0, 0, 0);
        int h = f.height;
        if (f.kind == Separator_) hidden = f.section && !f.open;
        else if (hidden) continue;
        switch (f.kind) {
            case Field_:
            case Custom_: {
                if (!shown(f.widgets[0])) continue;
                if (f.fullWidth) {
                    f.area = rect(0, y, width, h);
                    break;
                }
                int w = avail;
                if (fieldWidth > 0) w = std::min(w, fieldWidth);
                if (f.fit < 0) w = std::min(w, f.widgets[0]->preferredSize(avail, h).width);
                f.area = rect(lw, y, std::max(0, w), h);
                break;
            }
            case Buttons_: {
                bool anyShown = false;
                for (size_t b = 0; b < f.widgets.size(); ++b) anyShown = anyShown || shown(f.widgets[b]);
                if (!anyShown) continue;
                h = buttonRows(f, avail);
                f.area = rect(lw, y, avail, h);
                break;
            }
            case Separator_:
                h = any ? 2 : 1;
                f.area = rect(0, y, width, h);
                break;
            case Note_:
                h = std::max(1, static_cast<int>(wrap(f.text, std::max(1, avail)).size()));
                f.area = rect(lw, y, avail, h);
                break;
        }
        y += h + gap;
        any = true;
    }
    return any ? y - gap : 0;
}

int Form::contentHeight(int width) const { return layoutFields(width); }

// Rows a run of buttons takes in `avail` columns (they wrap, as place() lays them).
int Form::buttonRows(const Field& f, int avail) const {
    int rows = 1, used = 0;
    for (size_t b = 0; b < f.widgets.size(); ++b) {
        if (!shown(f.widgets[b])) continue;
        const int w = f.widgets[b]->preferredSize(avail, 1).width;
        if (used > 0 && used + 1 + w > avail) {
            ++rows;
            used = 0;
        }
        used += (used > 0 ? 1 : 0) + w;
    }
    return rows;
}

void Form::place() {
    const int W = bounds.width, H = bounds.height;
    int h = layoutFields(W);
    bar_ = h > H && W > 2;
    if (bar_) h = layoutFields(W - 1);
    viewWidth_ = W - (bar_ ? 1 : 0);
    scroll_ = std::max(0, std::min(scroll_, h - H));
    for (size_t i = 0; i < fields_.size(); ++i) {
        Field& f = fields_[i];
        const int x0 = bounds.x + f.area.x, y0 = bounds.y + f.area.y - scroll_;
        if (f.kind == Buttons_) {
            // Left to right; a button that does not fit starts the next row.
            int x = x0, y = y0;
            for (size_t b = 0; b < f.widgets.size(); ++b) {
                Widget* w = f.widgets[b];
                if (!shown(w) || f.area.empty()) {
                    w->bounds = rect(0, 0, 0, 0);
                    continue;
                }
                const int want = w->preferredSize(f.area.width, 1).width;
                if (x > x0 && x + want > bounds.x + f.area.right()) {
                    x = x0;
                    ++y;
                }
                int bw = std::min(want, bounds.x + f.area.right() - x);
                w->bounds = rect(x, y, std::max(0, bw), 1);
                x += bw + 1;
            }
        } else if (f.kind == Field_ || f.kind == Custom_) {
            f.widgets[0]->bounds = f.area.empty() ? rect(0, 0, 0, 0) : rect(x0, y0, f.area.width, f.area.height);
        }
    }
}

void Form::adopt() {
    App* a = app();
    if (!a) return;
    for (size_t i = 0; i < fields_.size(); ++i) {
        for (size_t k = 0; k < fields_[i].widgets.size(); ++k) {
            Widget* w = fields_[i].widgets[k];
            if (w->app() != a) a->adopt(*w);
        }
    }
}

// ------------------------------------------------------------------- focus --

std::vector<Widget*> Form::focusOrder() const {
    std::vector<Widget*> out;
    for (size_t i = 0; i < fields_.size(); ++i)
        for (size_t k = 0; k < fields_[i].widgets.size(); ++k) {
            Widget* w = fields_[i].widgets[k];
            if (w->visible && w->enabled && w->focusable() && !w->bounds.empty()) out.push_back(w);
        }
    return out;
}

const Form::Field* Form::fieldOf(const Widget* w) const {
    for (size_t i = 0; i < fields_.size(); ++i)
        for (size_t k = 0; k < fields_[i].widgets.size(); ++k)
            if (fields_[i].widgets[k] == w) return &fields_[i];
    return 0;
}

bool Form::focusable() const {
    if (!enabled) return false;
    if (fields_.empty()) return true;  // fields may come later
    for (size_t i = 0; i < fields_.size(); ++i)
        for (size_t k = 0; k < fields_[i].widgets.size(); ++k)
            if (fields_[i].widgets[k]->focusable()) return true;
    return false;
}

void Form::focusFirst() {
    place();
    std::vector<Widget*> order = focusOrder();
    focus_ = order.empty() ? 0 : order[0];
    scrollToFocus();
}

bool Form::focusField(const std::string& label) {
    place();
    std::vector<Widget*> order = focusOrder();
    Widget* w = widget(label);
    if (!w || std::find(order.begin(), order.end(), w) == order.end()) return false;
    focus_ = w;
    scrollToFocus();
    return true;
}

Widget* Form::widget(const std::string& label) const {
    for (size_t i = 0; i < fields_.size(); ++i) {
        const Field& f = fields_[i];
        if (f.kind == Buttons_) {
            for (size_t k = 0; k < f.widgets.size(); ++k) {
                const Button* b = dynamic_cast<const Button*>(f.widgets[k]);
                if (b && b->label == label) return f.widgets[k];
            }
        } else if (!f.widgets.empty() && f.label == label) {
            return f.widgets[0];
        }
    }
    return 0;
}

void Form::moveFocus(int direction) {
    std::vector<Widget*> order = focusOrder();
    if (order.empty()) {
        focus_ = 0;
        return;
    }
    long n = static_cast<long>(order.size());
    long i = std::find(order.begin(), order.end(), focus_) - order.begin();
    if (i >= n) i = direction > 0 ? -1 : n;
    i = (i + direction + n) % n;
    focus_ = order[static_cast<size_t>(i)];
}

bool Form::otherFocusables() const {
    App* a = app();
    if (!a) return false;
    const std::vector<Widget*>& ws = a->widgets();
    for (size_t i = 0; i < ws.size(); ++i) {
        const Widget* w = ws[i];
        if (w != this && w->visible && w->enabled && w->focusable() && !w->bounds.empty()) return true;
    }
    return false;
}

void Form::scrollToFocus() {
    if (!focus_) return;
    place();
    int y = focus_->bounds.y - bounds.y, h = focus_->bounds.height;
    // Show the section title right above the field too.
    const Field* f = fieldOf(focus_);
    if (f && f != &fields_[0] && (f - 1)->kind == Separator_ && !(f - 1)->area.empty()) {
        int sy = (f - 1)->area.y - scroll_;
        h += y - sy;
        y = sy;
    }
    if (y < 0) scroll_ += y;
    else if (y + h > bounds.height) scroll_ += std::min(y, y + h - bounds.height);
    place();
}

Widget* Form::childAt(int x, int y) const {
    for (size_t i = 0; i < fields_.size(); ++i)
        for (size_t k = 0; k < fields_[i].widgets.size(); ++k) {
            Widget* w = fields_[i].widgets[k];
            if (w->visible && w->bounds.contains(x, y)) return w;
        }
    return 0;
}

// ------------------------------------------------------------------- sizes --

Extent Form::preferredSize(int availableWidth, int) const {
    const int lw = labelColumns();
    int fw = 0;
    for (size_t i = 0; i < fields_.size(); ++i) {
        const Field& f = fields_[i];
        switch (f.kind) {
            case Field_:
            case Custom_: {
                int w = f.widgets[0]->preferredSize(availableWidth, f.height).width;
                if (f.fit == 0 && f.kind == Field_) w = std::max(w, 24);
                if (f.fullWidth) w -= lw;
                fw = std::max(fw, w);
                break;
            }
            case Buttons_: {
                int w = 0;
                for (size_t k = 0; k < f.widgets.size(); ++k) w += f.widgets[k]->preferredSize(0, 1).width + (k ? 1 : 0);
                fw = std::max(fw, w);
                break;
            }
            case Separator_:
                fw = std::max(fw, columns(f.text) + 6 - lw);
                break;
            case Note_:
                fw = std::max(fw, std::min(columns(f.text), 40));
                break;
        }
    }
    if (fieldWidth > 0) fw = std::min(fw, fieldWidth);
    int w = lw + fw;
    if (availableWidth > 0) w = std::min(w, availableWidth);
    return extent(w, contentHeight(w));
}

// -------------------------------------------------------------------- draw --

void Form::draw(Painter& p, const Theme& t, bool focused) {
    Busy busy(*this);
    place();
    adopt();
    std::vector<Widget*> order = focusOrder();
    if (std::find(order.begin(), order.end(), focus_) == order.end()) focus_ = order.empty() ? 0 : order[0];
    if (autoRefresh) {
        for (size_t i = 0; i < fields_.size(); ++i) {
            const Field& f = fields_[i];
            bool editing = focused && !f.widgets.empty() && f.widgets[0] == focus_;
            if (f.pull && !editing) f.pull();
        }
    }
    const int H = p.height(), lw = labelColumns();
    Painter content = p.sub(rect(0, 0, viewWidth_, H));
    for (size_t i = 0; i < fields_.size(); ++i) {
        const Field& f = fields_[i];
        if (f.area.empty()) continue;
        const int y = f.area.y - scroll_;
        if (f.kind == Separator_) {
            int ly = y + f.area.height - 1;
            content.hline(0, ly, viewWidth_, t.border);
            if (f.section) content.text(1, ly, std::string(f.open ? " \xE2\x96\xBC " : " \xE2\x96\xB6 ") + f.text + " ", t.accent, Bold);
            else if (!f.text.empty()) content.text(2, ly, " " + f.text + " ", t.accent, Bold);
            continue;
        }
        if (f.kind == Note_) {
            std::vector<std::string> lines = wrap(f.text, std::max(1, f.area.width));
            for (size_t l = 0; l < lines.size(); ++l) content.text(f.area.x, y + static_cast<int>(l), lines[l], t.dim, Italic);
            continue;
        }
        if ((f.kind == Field_ || f.kind == Custom_) && !f.fullWidth && !f.label.empty() && lw > 0) {
            const Widget* w = f.widgets[0];
            bool here = focused && w == focus_;
            Rgb c = !w->enabled || !enabled ? t.dim : (here ? t.focus : t.text);
            content.text(rect(0, y, lw - 1, 1), f.label, c, Align::Left, here ? Bold : Plain);
        }
    }
    for (size_t i = 0; i < fields_.size(); ++i) {
        // i < fields_.size() again: a custom widget's draw may clear the form.
        for (size_t k = 0; i < fields_.size() && k < fields_[i].widgets.size(); ++k) {
            Widget* w = fields_[i].widgets[k];
            if (!w->visible || w->bounds.empty()) continue;
            Painter cp = content.sub(rect(w->bounds.x - bounds.x, w->bounds.y - bounds.y, w->bounds.width, w->bounds.height));
            w->draw(cp, t, focused && w == focus_);
        }
    }
    if (bar_) {
        int total = contentHeight(viewWidth_);
        int thumb = std::max(1, H * H / std::max(1, total));
        int pos = (H - thumb) * scroll_ / std::max(1, total - H);
        for (int y = 0; y < H; ++y) p.put(p.width() - 1, y, y >= pos && y < pos + thumb ? 0x2588 : 0x2502, t.border);
    }
}

// ------------------------------------------------------------------ events --

bool Form::handle(const Event& e) {
    Busy busy(*this);
    place();
    adopt();
    const int H = bounds.height;
    if (e.type == EventType::Mouse) {
        const int ax = e.x + bounds.x, ay = e.y + bounds.y;
        const bool wheel = e.button == MouseButton::WheelUp || e.button == MouseButton::WheelDown;
        if (!wheel && (e.action == MouseAction::Drag || e.action == MouseAction::Release)) {
            Widget* c = capture_;
            if (e.action == MouseAction::Release) capture_ = 0;
            if (!c) return false;
            Event local = e;
            local.x = ax - c->bounds.x;
            local.y = ay - c->bounds.y;
            c->handle(local);
            return true;
        }
        const bool inView = e.x >= 0 && e.y >= 0 && e.x < viewWidth_ && e.y < H;
        Widget* child = inView ? childAt(ax, ay) : 0;
        Event local = e;
        if (child) {
            local.x = ax - child->bounds.x;
            local.y = ay - child->bounds.y;
        }
        if (wheel) {
            if (e.action != MouseAction::Press) return false;
            if (child && child == focus_ && child->enabled && child->handle(local)) return true;
            if (bar_) {
                scroll_ -= (e.button == MouseButton::WheelUp ? 1 : -1) * 3;
                place();
                return true;
            }
            return child && child->enabled && child->handle(local);
        }
        if (e.action == MouseAction::Press) {
            if (bar_ && e.x == bounds.width - 1) {  // the scroll bar: jump there
                int total = contentHeight(viewWidth_);
                scroll_ = (total - H) * e.y / std::max(1, H - 1);
                place();
                return true;
            }
            if (child) {
                if (!child->enabled) return true;
                if (child->focusable() && child->focusOnClick()) focus_ = child;
                capture_ = child;
                child->handle(local);
                return true;
            }
            // A click on a section's title row opens or closes it.
            for (size_t i = 0; i < fields_.size(); ++i) {
                Field& s = fields_[i];
                if (s.kind != Separator_ || !s.section || s.area.empty()) continue;
                if (e.y == s.area.bottom() - 1 - scroll_) {
                    s.open = !s.open;
                    const std::string title = s.text;  // (copies: the callback may change the form)
                    const bool open = s.open;
                    place();
                    std::function<void(const std::string&, bool)> cb = onSectionToggle;
                    if (cb) cb(title, open);
                    return true;
                }
            }
            // A click on a label focuses its field.
            for (size_t i = 0; i < fields_.size(); ++i) {
                const Field& f = fields_[i];
                if ((f.kind != Field_ && f.kind != Custom_) || f.area.empty()) continue;
                if (e.y >= f.area.y - scroll_ && e.y < f.area.bottom() - scroll_ && e.x < f.area.x) {
                    std::vector<Widget*> order = focusOrder();
                    if (std::find(order.begin(), order.end(), f.widgets[0]) != order.end()) focus_ = f.widgets[0];
                    return true;
                }
            }
            return true;
        }
        if (child && child->enabled) return child->handle(local);
        return false;
    }
    if (e.type != EventType::Key) return false;

    std::vector<Widget*> order = focusOrder();
    if (std::find(order.begin(), order.end(), focus_) == order.end()) focus_ = order.empty() ? 0 : order[0];
    const Field* f = fieldOf(focus_);
    const bool arrows = (e.isKey(terminal::KeyUp) || e.isKey(terminal::KeyDown)) && !e.ctrl && !e.alt;
    const bool builtIn = f && f->kind != Custom_;
    if (focus_ && !(arrows && builtIn) && focus_->handle(e)) {
        scrollToFocus();
        return true;
    }
    if (order.empty()) return false;
    const bool tab = e.isKey(terminal::KeyTab) && !e.ctrl && !e.alt;
    const bool backTab = e.isKey(terminal::KeyBackTab) || (e.isKey(terminal::KeyTab) && e.shift);
    if (tab || backTab) {
        const bool forward = tab && !backTab;
        // At the end: leave the form when something else can take the
        // focus (and start from the near end when coming back).
        if (otherFocusables() && focus_ == (forward ? order.back() : order.front())) {
            focus_ = forward ? order.front() : order.back();
            place();
            return false;
        }
        moveFocus(forward ? 1 : -1);
        scrollToFocus();
        return true;
    }
    if (arrows) {
        long i = std::find(order.begin(), order.end(), focus_) - order.begin();
        long j = std::max(0L, std::min(static_cast<long>(order.size()) - 1, i + (e.isKey(terminal::KeyUp) ? -1 : 1)));
        focus_ = order[static_cast<size_t>(j)];
        scrollToFocus();
        return true;
    }
    return false;
}

}  // namespace ui
}  // namespace gfx
