// ============================================================================
//  Graphicx - draw pictures, animations, video and user interfaces in a
//  text terminal.  C++11.  https://github.com/solariun/Graphicx
//  SPDX-License-Identifier: MIT
// ----------------------------------------------------------------------------
//  File:   examples/ui-main-loop.cpp
//
//  What this file does
//  -------------------
//  For programs that already have a main loop (a game, an audio callback,
//  a network poller): instead of app.run(), the program owns the loop and
//  calls the App's two halves itself:
//
//      session.readEvent(e, timeout)  ->  app.dispatch(e)    input
//      app.frame(out)                 ->  session.write(out) output
//
//  The "work" here is a long job (counting primes) done in small slices
//  between frames, with a ProgressBar, a Spinner, a Cancel button and a
//  log of results, so the interface never freezes.
//
//      ./bin/example-ui-main-loop [256]   (256: xterm-256 colours)
//
//  Keys: Enter / click Start, c or Cancel stops, q / Esc / Ctrl+C quit.
//
//  How it fits in
//  --------------
//  App::run() is exactly this loop with a fixed frame rate.  Write your own
//  when the program must decide when to draw (only when something
//  changed, after each audio block ...).  Display sends only the cells
//  that changed, so frequent frames are cheap.
// ============================================================================
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

#include <graphicx/tui.h>

using namespace gfx::ui;
namespace key = gfx::terminal;

static double seconds() {
    using namespace std::chrono;
    return duration_cast<duration<double> >(steady_clock::now().time_since_epoch()).count();
}

static bool isPrime(long n) {
    if (n < 2) return false;
    for (long d = 2; d * d <= n; ++d)
        if (n % d == 0) return false;
    return true;
}

int main(int argc, char** argv) {
    key::Session session;      // full screen until main() returns
    session.enableMouse(true);
    App app(gfx::theme("orange"));
    if (argc > 1 && std::strcmp(argv[1], "256") == 0) app.setColorMode(gfx::ColorMode::Palette256);

    // ---- the job's state
    const long limit = 20000000;
    long next = 0, found = 0;
    bool running = false;
    double started = 0;

    Label title("Counting the primes below 20,000,000 in slices of 10 ms");
    title.setAttrs(Bold);
    ProgressBar progress;
    progress.label = "Progress";
    Spinner spinner;
    spinner.label = "idle";
    spinner.active = false;
    Button start("Start"), cancel("Cancel"), quit("Quit");
    TextView log("Results");
    StatusBar status;

    auto stop = [&](const std::string& why) {
        running = false;
        spinner.active = false;
        spinner.label = "idle";
        log.appendLine(why);
    };
    start.onPress = [&]() {
        if (running) return;
        next = found = 0;
        running = true;
        started = seconds();
        spinner.active = true;
        spinner.label = "working";
        log.appendLine("[accent]started[/]");
    };
    cancel.onPress = [&]() {
        if (running) stop("[warn]cancelled[/] at " + std::to_string(next));
    };
    quit.onPress = [&]() { app.quit(); };
    app.bindKey('c', cancel.onPress);
    app.bindKey('q', [&]() { app.quit(); });
    app.bindKey(key::KeyEscape, [&]() { app.quit(); });

    app.setLayout(column()
                      .padding(1, 2, 0, 2)
                      .gap(1)
                      .add(title, fixed(1))
                      .add(progress, fixed(1))
                      .add(row().gap(1).add(start, fit()).add(cancel, fit()).add(quit, fit()).add(spinner, flex()), fixed(1))
                      .add(log, flex())
                      .add(status, fixed(1)));
    app.focus(start);

    // ---- the loop: work, input, output.
    std::string out;
    double nextFrame = 0;
    while (!app.quitting() && !key::Session::interrupted()) {
        // 1. Work: one slice of at most 10 ms, only while running.
        if (running) {
            double sliceEnd = seconds() + 0.010;
            while (next < limit && seconds() < sliceEnd) {
                for (int k = 0; k < 200 && next < limit; ++k, ++next)
                    if (isPrime(next)) ++found;
            }
            progress.setValue(static_cast<double>(next) / limit);
            if (next >= limit) {
                char b[96];
                std::snprintf(b, sizeof(b), "[good]done[/]: %ld primes in %.1f s", found, seconds() - started);
                stop(b);
                app.notify("finished", 3, Tone::Good);
            }
        }

        // 2. Input: wait for an event only when idle (no busy loop); while
        //    working just take what is there.
        key::Event e;
        int wait = running ? 0 : 50;  // milliseconds
        while (session.readEvent(e, wait)) {
            app.dispatch(e);
            wait = 0;
        }

        // 3. Output: at most 30 frames a second.
        double now = seconds();
        if (now >= nextFrame) {
            nextFrame = now + 1.0 / 30;
            status.clear();
            status.addLeft(std::to_string(found) + " primes so far");
            status.addRight("Enter start   c cancel   q quit");
            out.clear();
            app.frame(out);  // timers and notices run here too
            session.write(out);
        }
    }
    return 0;  // ~Session restores the terminal
}
