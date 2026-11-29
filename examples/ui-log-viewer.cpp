// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   examples/ui-log-viewer.cpp
//
//  What this file does
//  -------------------
//  A live log viewer: a timer makes up log lines (as a server would write
//  them) and a TextView shows them in colour with RichText markup, following
//  the newest line.  Type in the filter box to show only matching lines;
//  the level buttons hide debug / info lines; Pause stops the feed.
//
//      ./bin/example-ui-log-viewer
//
//  Keys: / focuses the filter (Esc there clears it and goes back to the
//  log), in the log ↑/↓/PgUp/PgDn scroll (the view stops following) and End
//  follows again; p pauses, c clears, q / Esc / Ctrl+C quit.  The wheel and
//  the scroll bar work too.
//
//  How it fits in
//  --------------
//  TextView (views.h) keeps and wraps the text; RichText (richtext.h)
//  colours it: "[good]OK[/]", "[warn]...[/]", "[#ff8800]...[/]".  Text from
//  outside goes through escapeRich() so a "[" in a message is shown as is.
//  The feed is an App::every timer, so nothing blocks the interface.
// ============================================================================
#include <cctype>
#include <cstdio>
#include <ctime>
#include <random>
#include <string>
#include <vector>

#include <graphicx/tui.h>

using namespace gfx::ui;

// One stored log line: its level and its plain text.
struct Line {
    int level;  // 0 debug, 1 info, 2 warning, 3 error
    std::string text;
};

static const char* levelNames[] = {"DEBUG", "INFO ", "WARN ", "ERROR"};

// The same line as RichText markup: time dim, level coloured, the message
// escaped (it may contain "[" which must not be taken as a tag).
static std::string markup(const Line& l) {
    static const char* tags[] = {"[dim]", "[accent]", "[warn]", "[b][bad]"};
    static const char* ends[] = {"[/]", "[/]", "[/]", "[/][/b]"};
    return "[dim]" + l.text.substr(0, 8) + "[/] " + tags[l.level] + levelNames[l.level] + ends[l.level] + " " +
           escapeRich(l.text.substr(9));
}

static bool contains(const std::string& haystack, const std::string& needle) {
    if (needle.empty()) return true;
    std::string h = haystack, n = needle;
    for (size_t i = 0; i < h.size(); ++i) h[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(h[i])));
    for (size_t i = 0; i < n.size(); ++i) n[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(n[i])));
    return h.find(n) != std::string::npos;
}

int main() {
    App app(gfx::theme("amber"));

    std::vector<Line> lines;  // everything received (the view shows a filtered copy)
    bool paused = false;

    TextView log("Log");
    log.setMaxLines(2000).setPlaceholder("waiting for log lines...");
    TextInput filter("type to filter, Esc clears");
    filter.label = "Filter /";
    RadioGroup level;  // the lowest level shown
    level.setOptions({"Debug", "Info", "Warn", "Error"}).setSelected(0);
    Button pause("Pause (p)"), clear("Clear (c)"), quit("Quit (q)");
    StatusBar status;

    auto shown = [&](const Line& l) { return l.level >= level.selected && contains(l.text, filter.text); };

    // Rebuild the view from the stored lines (after the filter changed).
    auto rebuild = [&]() {
        std::string all;
        for (size_t i = 0; i < lines.size(); ++i)
            if (shown(lines[i])) all += markup(lines[i]) + "\n";
        log.setText(all);  // also follows the end again
    };
    filter.onChange = [&](const std::string&) { rebuild(); };
    filter.onCancel = [&]() {  // Esc in the filter: clear it, back to the log
        filter.setText("");
        rebuild();
        app.focus(log);
    };
    filter.onSubmit = [&](const std::string&) { app.focus(log); };
    level.onChange = [&](int) { rebuild(); };

    // ---- the feed: a few made-up lines every 0.3 s.
    std::mt19937 rng(42);
    const char* messages[] = {"GET /index.html 200 (3 ms)", "GET /api/stations 200 (12 ms)", "user [admin] logged in",
                              "cache hit ratio 0.93", "POST /api/tune 201 (40 ms)", "slow query: 812 ms",
                              "disk 91% full on /var", "connection reset by peer", "GET /missing 404",
                              "worker 3 restarted", "config reloaded", "temperature 71 C"};
    const int levels[] = {1, 1, 1, 0, 1, 2, 2, 3, 2, 3, 1, 0};
    app.every(0.3, [&]() {
        if (paused) return;
        int n = 1 + static_cast<int>(rng() % 3);
        for (int k = 0; k < n; ++k) {
            size_t i = rng() % 12;
            std::time_t now = std::time(0);
            char hms[16];
            std::strftime(hms, sizeof(hms), "%H:%M:%S", std::localtime(&now));
            Line l = {levels[i], std::string(hms) + " " + messages[i]};
            lines.push_back(l);
            if (lines.size() > 5000) lines.erase(lines.begin());
            if (shown(l)) log.appendLine(markup(l));  // just add it: cheap
        }
    });

    auto togglePause = [&]() {
        paused = !paused;
        pause.label = paused ? "Resume (p)" : "Pause (p)";
        app.notify(paused ? "paused" : "resumed", 2, paused ? Tone::Warn : Tone::Good);
    };
    auto clearAll = [&]() {
        lines.clear();
        log.clear();
    };
    pause.onPress = togglePause;
    clear.onPress = clearAll;
    quit.onPress = [&]() { app.quit(); };

    app.actions().add("pause", "Pause", togglePause).key('p');
    app.actions().add("clear", "Clear", clearAll).key('c');
    app.actions().add("filter", "Filter", [&]() { app.focus(filter); }).key('/');
    app.actions().add("quit", "Quit", [&]() { app.quit(); }).key('q').key(gfx::terminal::KeyEscape);

    app.setLayout(column()
                      .add(row().gap(2).add(filter, flex()).add(level, fit()), fixed(1))
                      .add(log, flex())
                      .add(row().gap(1).add(pause, fit()).add(clear, fit()).add(quit, fit()).add(status, flex()), fixed(1)));
    app.focus(log);

    app.run(30, [&]() {
        status.clear();
        status.addRight(std::to_string(lines.size()) + " lines  " + (log.following() ? "following" : "scrolled (End follows)"));
    });
    return 0;
}
