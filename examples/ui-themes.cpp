// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   examples/ui-themes.cpp
//
//  What this file does
//  -------------------
//  Every built-in theme, switched live: pick one in the list (or press
//  t / T) and the whole screen follows.  The left panel shows the
//  theme's colours by role (background, panel, text, dim, accent ...)
//  with their hex values; the right one shows sample widgets in it.
//  A custom theme ("my theme", made from "blue") shows how to make your
//  own.
//
//      ./bin/example-ui-themes [256]     (256: xterm-256 colours instead
//                                         of 24-bit, to see how it looks
//                                         on older terminals)
//
//  Keys: ↑/↓ in the list, t / T next / previous theme, q / Esc / Ctrl+C
//  quit.
//
//  How it fits in
//  --------------
//  A Theme (color.h) is a plain struct of colours.  app.setTheme() changes
//  it at any time; widgets read it every frame in draw(), so nothing else
//  needs to be told.  Write your widgets with the theme's roles (t.text,
//  t.accent ...) and they follow too.
// ============================================================================
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include <graphicx/tui.h>

using namespace gfx::ui;

// A tiny widget that paints the theme's colours with their names.
class Swatches : public Widget {
public:
    void draw(Painter& p, const gfx::Theme& t, bool) {
        struct Role {
            const char* name;
            gfx::Rgb color;
        };
        const Role roles[] = {{"background", t.background}, {"panel", t.panel},   {"text", t.text},
                              {"dim", t.dim},               {"accent", t.accent}, {"accentText", t.accentText},
                              {"border", t.border},         {"focus", t.focus},   {"good", t.good},
                              {"warn", t.warn},             {"bad", t.bad}};
        for (int i = 0; i < 11 && i < p.height(); ++i) {
            const gfx::Rgb c = roles[i].color;
            char hexText[16];
            std::snprintf(hexText, sizeof(hexText), "#%02x%02x%02x", c.r, c.g, c.b);
            p.fill(gfx::rect(0, i, 6, 1), c);  // the colour itself
            p.text(7, i, roles[i].name, t.text);
            p.text(19, i, hexText, t.dim);
        }
        if (p.height() > 12) {
            p.text(0, 12, "colormap", t.text);
            for (int x = 0; x < p.width() - 9; ++x)
                p.put(9 + x, 12, ' ', t.text, gfx::colormap(t.colormap, x / double(std::max(1, p.width() - 10))));
        }
    }
};

int main(int argc, char** argv) {
    // The built-in themes plus one of our own.
    std::vector<gfx::Theme> themes;
    std::vector<std::string> names = gfx::themeNames();
    for (size_t i = 0; i < names.size(); ++i) themes.push_back(gfx::theme(names[i]));
    gfx::Theme mine = gfx::theme("blue");  // start from a built-in one ...
    mine.name = "my theme";
    mine.accent = gfx::hex(0xff5fd7);       // ... and change what you like
    mine.focus = gfx::hex(0xff5fd7);
    mine.colormap = gfx::Colormap::Hot;
    themes.push_back(mine);

    App app(themes[0]);
    if (argc > 1 && std::strcmp(argv[1], "256") == 0) app.setColorMode(gfx::ColorMode::Palette256);

    ListBox list;
    list.border = true;
    list.title = "Themes";
    for (size_t i = 0; i < themes.size(); ++i) {
        ListBox::Item it = {themes[i].name, "", false, gfx::rgb(0, 0, 0)};
        list.items.push_back(it);
    }
    list.selected = 0;
    list.onSelect = [&](int i) { app.setTheme(themes[static_cast<size_t>(i)]); };

    Panel colorsBox("Colours"), samplesBox("Samples");
    Swatches swatches;

    // Sample widgets.
    RichLabel rich("[b]Rich text[/b]: [accent]accent[/] [good]good[/] [warn]warn[/] [bad]bad[/] [dim]dim[/]");
    Button button("A button");
    Toggle toggle("A toggle", true);
    Slider slider("Slider", 0, 100, 65);
    ProgressBar progress;
    progress.label = "Progress";
    progress.setValue(0.42);
    RadioGroup radio;
    radio.setOptions({"One", "Two", "Three"}).setSelected(1);
    Gauge gauge;
    gauge.setRange(0, 100).setZones(60, 85).setValue(70).setLabel("Gauge");
    Sparkline spark;
    for (int i = 0; i < 80; ++i) spark.push(50 + 40 * std::sin(i / 6.0));
    StatusBar status;

    auto step = [&](int d) {
        int n = static_cast<int>(themes.size());
        list.selected = ((list.selected + d) % n + n) % n;
        list.ensureVisible();
        app.setTheme(themes[static_cast<size_t>(list.selected)]);
    };
    app.bindKey('t', [&]() { step(1); });
    app.bindKey('T', [&]() { step(-1); });
    app.bindKey('q', [&]() { app.quit(); });
    app.bindKey(gfx::terminal::KeyEscape, [&]() { app.quit(); });

    app.setLayout(column()
                      .add(row()
                               .gap(1)
                               .add(list, fixed(18))
                               .add(framed(colorsBox, Layout(swatches).padding(1, 2, 0, 2)), fixed(36))
                               .add(framed(samplesBox, column()
                                                           .padding(1, 2, 1, 2)
                                                           .gap(1)
                                                           .add(rich, fixed(1))
                                                           .add(row().gap(2).add(button, fit()).add(toggle, fit()), fixed(1))
                                                           .add(slider, fixed(1))
                                                           .add(progress, fixed(1))
                                                           .add(radio, fixed(1))
                                                           .add(row().add(gauge, fixed(22)).add(spark, flex()), flex())),
                                    flex()),
                           flex())
                      .add(status, fixed(1)));
    app.focus(list);

    app.run(30, [&]() {
        status.clear();
        status.addLeft(app.theme().name, app.theme().accentText, app.theme().accent);
        status.addRight("↑/↓ or t/T change theme   q quit");
    });
    return 0;
}
