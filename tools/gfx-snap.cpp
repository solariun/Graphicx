// ============================================================================
//  Graphicx - draw pictures, animations and video in a text terminal.
//  C++11, no dependencies (the optional image loader bundles stb_image).
//  https://github.com/solariun/Graphicx
// ----------------------------------------------------------------------------
//  File:   tools/gfx-snap.cpp
//  Layer:  Tools
//
//  What this file does
//  -------------------
//  Takes a screenshot of any terminal program, without a terminal window:
//
//      gfx-snap -o shot.png -- bin/example-ui-hello
//      gfx-snap -w 100 -h 30 -t 2.5 -k 1:t -o themes.png -- bin/example-ui-themes
//
//  The program runs in a pseudo-terminal of the given size; what it writes
//  goes through a small terminal emulator into a gfx::ui::Surface, and
//  gfx::screenshot() of that surface is saved as PNG — at the given time, or
//  when the program ends if that is sooner.  Then the program is asked to
//  quit (`q`), and ended (SIGTERM, then SIGKILL) if it does not.
//
//  The emulator understands what terminal programs commonly send: UTF-8
//  text (every character one column wide, as Graphicx assumes), CR LF BS TAB,
//  cursor moves (CUP, CUU/CUD/CUF/CUB, CHA, VPA), erase (ED, EL), scrolling
//  at the bottom, auto-wrap (DECAWM), the alternate screen (1049) and SGR:
//  bold, dim, italic, underline, blink, reverse, strike, the 16 colours,
//  256-colour and 24-bit colours.  Everything else is read and ignored.
//
//  Options
//  -------
//      -w N        columns (default 120)
//      -h N        rows (default 36)
//      -t S        seconds before the screenshot (default 2)
//      -k S:TEXT   type TEXT at S seconds (repeatable; \e \r \n \t \\ escapes)
//      -o FILE     the PNG to write (required)
//      --cell WxH  pixels per cell (default 8x16)
//      --trim      leave out the empty rows at the bottom and the empty
//                  columns on the right (for programs that print and end)
//      --max-rows N  at most the first N rows in the picture
// ============================================================================
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

#include "graphicx/export.h"
#include "graphicx/graphicx.h"
#include "graphicx/png.h"
#include "graphicx/ui.h"

namespace {

using gfx::Rgb;
using gfx::ui::Cell;
using gfx::ui::Surface;

const int kDefaultColumns = 120;
const int kDefaultRows = 36;
const double kDefaultSeconds = 2.0;
const int kMaxSide = 1000;               // columns or rows
const double kQuitWaitSeconds = 0.5;     // after `q`, before SIGTERM
const double kTermWaitSeconds = 0.5;     // after SIGTERM, before SIGKILL
const int kPollMs = 20;
const std::size_t kReadChunk = 65536;
const std::size_t kMaxParams = 32;
const Rgb kDefaultForeground = gfx::rgb(230, 226, 217);
const Rgb kDefaultBackground = gfx::rgb(14, 14, 18);

// The 16 standard colours (xterm's).
const Rgb kAnsi16[16] = {gfx::rgb(0, 0, 0),       gfx::rgb(205, 0, 0),     gfx::rgb(0, 205, 0),
                         gfx::rgb(205, 205, 0),   gfx::rgb(0, 0, 238),     gfx::rgb(205, 0, 205),
                         gfx::rgb(0, 205, 205),   gfx::rgb(229, 229, 229), gfx::rgb(127, 127, 127),
                         gfx::rgb(255, 0, 0),     gfx::rgb(0, 255, 0),     gfx::rgb(255, 255, 0),
                         gfx::rgb(92, 92, 255),   gfx::rgb(255, 0, 255),   gfx::rgb(0, 255, 255),
                         gfx::rgb(255, 255, 255)};

Rgb indexed(int n) {
    if (n < 0) n = 0;
    if (n > 255) n = 255;
    return n < 16 ? kAnsi16[n] : gfx::paletteColor(n);
}

// ------------------------------------------------------------- emulator --

class Emulator {
public:
    Emulator(int w, int h) : w_(w), h_(h), x_(0), y_(0), wrapPending_(false), autoWrap_(true), alt_(false),
                             state_(Ground), utf8Need_(0), utf8Cp_(0) {
        resetPen();
        main_.resize(w, h, kDefaultBackground);
        other_.resize(w, h, kDefaultBackground);
        clearAll(main_);
        clearAll(other_);
    }

    const Surface& screen() const { return alt_ ? other_ : main_; }

    void feed(const char* data, std::size_t n) {
        for (std::size_t i = 0; i < n; ++i) byte(static_cast<unsigned char>(data[i]));
    }

private:
    enum State { Ground, Escape, Csi, Osc, OscEscape, Charset };

    Surface& cur() { return alt_ ? other_ : main_; }

    void resetPen() {
        fg_ = kDefaultForeground;
        bg_ = kDefaultBackground;
        attrs_ = 0;
    }

    Cell blank() const {
        Cell c;
        c.ch = ' ';
        c.fg = fg_;
        c.bg = bg_;
        c.attrs = 0;
        return c;
    }

    void clearAll(Surface& s) {
        const Cell b = blank();
        for (int y = 0; y < h_; ++y)
            for (int x = 0; x < w_; ++x) s.at(x, y) = b;
    }

    void clearRange(int y, int x0, int x1) {
        const Cell b = blank();
        for (int x = std::max(0, x0); x < std::min(w_, x1); ++x) cur().at(x, y) = b;
    }

    void scrollUp() {
        Surface& s = cur();
        for (int y = 1; y < h_; ++y)
            for (int x = 0; x < w_; ++x) s.at(x, y - 1) = s.at(x, y);
        clearRange(h_ - 1, 0, w_);
    }

    void lineFeed() {
        if (y_ + 1 >= h_) scrollUp();
        else ++y_;
        wrapPending_ = false;
    }

    void put(std::uint32_t cp) {
        if (wrapPending_) {
            if (autoWrap_) {
                x_ = 0;
                lineFeed();
            }
            wrapPending_ = false;
        }
        Cell c;
        c.ch = gfx::ui::safeCodePoint(cp);
        c.fg = fg_;
        c.bg = bg_;
        c.attrs = attrs_;
        if ((attrs_ & gfx::ui::Reverse) != 0) {
            std::swap(c.fg, c.bg);
            c.attrs = static_cast<std::uint8_t>(attrs_ & ~gfx::ui::Reverse);
        }
        cur().at(x_, y_) = c;
        if (x_ + 1 >= w_) wrapPending_ = true;
        else ++x_;
    }

    void byte(unsigned char b) {
        switch (state_) {
            case Ground: ground(b); return;
            case Escape: escape(b); return;
            case Csi: csi(b); return;
            case Osc:
                if (b == 0x07) state_ = Ground;
                else if (b == 0x1b) state_ = OscEscape;
                return;
            case OscEscape: state_ = Ground; return;  // ESC \ ends an OSC
            case Charset: state_ = Ground; return;     // ESC ( B and the like
        }
    }

    void ground(unsigned char b) {
        if (utf8Need_ > 0) {
            if ((b & 0xC0) == 0x80) {
                utf8Cp_ = (utf8Cp_ << 6) | (b & 0x3F);
                if (--utf8Need_ == 0) put(utf8Cp_);
                return;
            }
            utf8Need_ = 0;
            put(0xFFFD);
        }
        if (b == 0x1b) {
            state_ = Escape;
            return;
        }
        if (b < 0x20 || b == 0x7f) {
            control(b);
            return;
        }
        if (b < 0x80) put(b);
        else if ((b & 0xE0) == 0xC0) start(b & 0x1F, 1);
        else if ((b & 0xF0) == 0xE0) start(b & 0x0F, 2);
        else if ((b & 0xF8) == 0xF0) start(b & 0x07, 3);
        else put(0xFFFD);
    }

    void start(std::uint32_t bits, int need) {
        utf8Cp_ = bits;
        utf8Need_ = need;
    }

    void control(unsigned char b) {
        switch (b) {
            case '\r': x_ = 0; wrapPending_ = false; break;
            case '\n': case 0x0b: case 0x0c: lineFeed(); break;
            case '\b': if (x_ > 0) --x_; wrapPending_ = false; break;
            case '\t': x_ = std::min(w_ - 1, (x_ / 8 + 1) * 8); break;
            default: break;
        }
    }

    void escape(unsigned char b) {
        state_ = Ground;
        if (b == '[') {
            state_ = Csi;
            params_.clear();
            num_ = -1;
            priv_ = 0;
        } else if (b == ']') {
            state_ = Osc;
        } else if (b == '(' || b == ')') {
            state_ = Charset;
        } else if (b == 'c') {
            resetPen();
            clearAll(cur());
            x_ = y_ = 0;
        } else if (b == 'M') {
            if (y_ > 0) --y_;
        }
    }

    void csi(unsigned char b) {
        if (b >= '0' && b <= '9') {
            num_ = (num_ < 0 ? 0 : num_);
            if (num_ < 100000) num_ = num_ * 10 + (b - '0');
            return;
        }
        if (b == ';' || b == ':') {
            if (params_.size() < kMaxParams) params_.push_back(num_);
            num_ = -1;
            return;
        }
        if (b == '?' || b == '>' || b == '<' || b == '=') {
            priv_ = b;
            return;
        }
        if (b < 0x40 || b > 0x7e) return;  // intermediates: ignored
        if (params_.size() < kMaxParams) params_.push_back(num_);
        state_ = Ground;
        if (priv_ == '?') mode(b == 'h');
        else if (priv_ == 0) command(b);
    }

    int param(std::size_t i, int def) const { return i < params_.size() && params_[i] >= 0 ? params_[i] : def; }

    void mode(bool on) {
        if (params_.empty()) return;
        for (std::size_t i = 0; i < params_.size(); ++i) {
            const int m = params_[i];
            if (m == 7) autoWrap_ = on;
            else if (m == 1049 || m == 1047 || m == 47) {
                if (on == alt_) continue;
                alt_ = on;
                if (on) {
                    savedX_ = x_;
                    savedY_ = y_;
                    clearAll(other_);
                } else {
                    x_ = savedX_;
                    y_ = savedY_;
                }
                wrapPending_ = false;
            }
        }
    }

    void moveTo(int x, int y) {
        x_ = std::max(0, std::min(w_ - 1, x));
        y_ = std::max(0, std::min(h_ - 1, y));
        wrapPending_ = false;
    }

    void command(unsigned char b) {
        switch (b) {
            case 'H': case 'f': moveTo(param(1, 1) - 1, param(0, 1) - 1); break;
            case 'A': moveTo(x_, y_ - std::max(1, param(0, 1))); break;
            case 'B': moveTo(x_, y_ + std::max(1, param(0, 1))); break;
            case 'C': moveTo(x_ + std::max(1, param(0, 1)), y_); break;
            case 'D': moveTo(x_ - std::max(1, param(0, 1)), y_); break;
            case 'E': moveTo(0, y_ + std::max(1, param(0, 1))); break;
            case 'F': moveTo(0, y_ - std::max(1, param(0, 1))); break;
            case 'G': case '`': moveTo(param(0, 1) - 1, y_); break;
            case 'd': moveTo(x_, param(0, 1) - 1); break;
            case 'J': eraseDisplay(param(0, 0)); break;
            case 'K': eraseLine(param(0, 0)); break;
            case 'm': sgr(); break;
            case 's': savedX_ = x_; savedY_ = y_; break;
            case 'u': moveTo(savedX_, savedY_); break;
            default: break;
        }
    }

    void eraseDisplay(int how) {
        if (how == 0) {
            clearRange(y_, x_, w_);
            for (int y = y_ + 1; y < h_; ++y) clearRange(y, 0, w_);
        } else if (how == 1) {
            for (int y = 0; y < y_; ++y) clearRange(y, 0, w_);
            clearRange(y_, 0, x_ + 1);
        } else {
            for (int y = 0; y < h_; ++y) clearRange(y, 0, w_);
        }
    }

    void eraseLine(int how) {
        if (how == 0) clearRange(y_, x_, w_);
        else if (how == 1) clearRange(y_, 0, x_ + 1);
        else clearRange(y_, 0, w_);
    }

    // 38;5;n / 38;2;r;g;b (and 48): the colour, and how many parameters it used.
    std::size_t extended(std::size_t i, Rgb& out) const {
        const int kind = param(i + 1, -1);
        if (kind == 5) {
            out = indexed(param(i + 2, 0));
            return 2;
        }
        if (kind == 2) {
            out = gfx::rgb(param(i + 2, 0) & 0xff, param(i + 3, 0) & 0xff, param(i + 4, 0) & 0xff);
            return 4;
        }
        return 0;
    }

    void sgr() {
        for (std::size_t i = 0; i < params_.size(); ++i) {
            const int p = params_[i] < 0 ? 0 : params_[i];
            if (p == 0) resetPen();
            else if (p == 1) attrs_ |= gfx::ui::Bold;
            else if (p == 2) attrs_ |= gfx::ui::Dim;
            else if (p == 3) attrs_ |= gfx::ui::Italic;
            else if (p == 4) attrs_ |= gfx::ui::Underline;
            else if (p == 5) attrs_ |= gfx::ui::Blink;
            else if (p == 7) attrs_ |= gfx::ui::Reverse;
            else if (p == 9) attrs_ |= gfx::ui::Strike;
            else if (p == 22) attrs_ &= static_cast<std::uint8_t>(~(gfx::ui::Bold | gfx::ui::Dim));
            else if (p == 23) attrs_ &= static_cast<std::uint8_t>(~gfx::ui::Italic);
            else if (p == 24) attrs_ &= static_cast<std::uint8_t>(~gfx::ui::Underline);
            else if (p == 25) attrs_ &= static_cast<std::uint8_t>(~gfx::ui::Blink);
            else if (p == 27) attrs_ &= static_cast<std::uint8_t>(~gfx::ui::Reverse);
            else if (p == 29) attrs_ &= static_cast<std::uint8_t>(~gfx::ui::Strike);
            else if (p >= 30 && p <= 37) fg_ = kAnsi16[p - 30];
            else if (p == 38) i += extended(i, fg_);
            else if (p == 39) fg_ = kDefaultForeground;
            else if (p >= 40 && p <= 47) bg_ = kAnsi16[p - 40];
            else if (p == 48) i += extended(i, bg_);
            else if (p == 49) bg_ = kDefaultBackground;
            else if (p >= 90 && p <= 97) fg_ = kAnsi16[p - 90 + 8];
            else if (p >= 100 && p <= 107) bg_ = kAnsi16[p - 100 + 8];
        }
    }

    int w_, h_;
    Surface main_, other_;
    int x_, y_, savedX_ = 0, savedY_ = 0;
    bool wrapPending_, autoWrap_, alt_;
    Rgb fg_, bg_;
    std::uint8_t attrs_;
    State state_;
    std::vector<int> params_;
    int num_ = -1;
    unsigned char priv_ = 0;
    int utf8Need_;
    std::uint32_t utf8Cp_;
};

// ------------------------------------------------------------- the child --

struct Key {
    double at;
    std::string text;
};

std::string unescape(const std::string& s) {
    std::string out;
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] != '\\' || i + 1 >= s.size()) {
            out += s[i];
            continue;
        }
        const char c = s[++i];
        if (c == 'e') out += '\x1b';
        else if (c == 'r') out += '\r';
        else if (c == 'n') out += '\n';
        else if (c == 't') out += '\t';
        else out += c;
    }
    return out;
}

double seconds(std::chrono::steady_clock::time_point since) {
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - since).count();
}

// Opens a pseudo-terminal pair; the master end, and the slave's path.
int openPty(std::string& slavePath) {
    const int fd = posix_openpt(O_RDWR | O_NOCTTY);
    if (fd < 0) return -1;
    if (grantpt(fd) != 0 || unlockpt(fd) != 0) {
        ::close(fd);
        return -1;
    }
    const char* name = ptsname(fd);
    if (!name) {
        ::close(fd);
        return -1;
    }
    slavePath = name;
    return fd;
}

void writeAll(int fd, const std::string& s) {
    std::size_t done = 0;
    while (done < s.size()) {
        const ssize_t n = ::write(fd, s.data() + done, s.size() - done);
        if (n <= 0) return;
        done += static_cast<std::size_t>(n);
    }
}

// Reads whatever the child wrote within `ms` milliseconds; false at end of
// output (the child closed the terminal).
bool pump(int master, Emulator& emu, int ms) {
    pollfd p = {master, POLLIN, 0};
    if (::poll(&p, 1, ms) <= 0) return true;
    char buf[kReadChunk];
    const ssize_t n = ::read(master, buf, sizeof buf);
    if (n <= 0) return false;
    emu.feed(buf, static_cast<std::size_t>(n));
    return true;
}

bool waitExit(pid_t pid, int master, Emulator& emu, double secondsToWait) {
    const std::chrono::steady_clock::time_point t0 = std::chrono::steady_clock::now();
    while (seconds(t0) < secondsToWait) {
        int status = 0;
        if (::waitpid(pid, &status, WNOHANG) == pid) return true;
        pump(master, emu, kPollMs);
    }
    return false;
}

bool blankCell(const Cell& c) { return (c.ch == ' ' || c.ch == 0) && c.bg == kDefaultBackground; }

// The cells holding anything, from the top-left corner (at least 1 x 1).
gfx::Rect usedArea(const Surface& s) {
    int w = 1, h = 1;
    for (int y = 0; y < s.height(); ++y)
        for (int x = 0; x < s.width(); ++x)
            if (!blankCell(s.at(x, y))) {
                w = std::max(w, x + 1);
                h = std::max(h, y + 1);
            }
    gfx::Rect r = {0, 0, w, h};
    return r;
}

int usage() {
    std::cerr << "gfx-snap - a terminal program's screen as a PNG\n\n"
                 "usage: gfx-snap [-w COLS] [-h ROWS] [-t SECONDS] [-k SECONDS:TEXT]... [--cell WxH] [--trim] [--max-rows N]\n"
                 "                -o FILE.png -- PROGRAM [ARGS...]\n";
    return 2;
}

}  // namespace

int main(int argc, char** argv) {
    int columns = kDefaultColumns, rows = kDefaultRows;
    double at = kDefaultSeconds;
    std::vector<Key> keys;
    std::string out;
    bool trim = false;
    int maxRows = 0;  // 0 = all
    gfx::ui::ScreenshotOptions shotOptions;
    int i = 1;
    for (; i < argc; ++i) {
        const std::string a = argv[i];
        const bool has = i + 1 < argc;
        if (a == "--") {
            ++i;
            break;
        } else if (a == "-w" && has) columns = std::atoi(argv[++i]);
        else if (a == "-h" && has) rows = std::atoi(argv[++i]);
        else if (a == "-t" && has) at = std::atof(argv[++i]);
        else if (a == "-o" && has) out = argv[++i];
        else if (a == "-k" && has) {
            const std::string v = argv[++i];
            const std::size_t colon = v.find(':');
            if (colon == std::string::npos) return usage();
            Key k = {std::atof(v.substr(0, colon).c_str()), unescape(v.substr(colon + 1))};
            keys.push_back(k);
        } else if (a == "--max-rows" && has) {
            maxRows = std::atoi(argv[++i]);
            if (maxRows < 1) return usage();
        } else if (a == "--trim") {
            trim = true;
        } else if (a == "--cell" && has) {
            if (std::sscanf(argv[++i], "%dx%d", &shotOptions.cellWidth, &shotOptions.cellHeight) != 2) return usage();
        } else return usage();
    }
    if (i >= argc || out.empty() || columns < 1 || rows < 1 || columns > kMaxSide || rows > kMaxSide || !(at >= 0))
        return usage();

    std::string slavePath;
    const int master = openPty(slavePath);
    if (master < 0) {
        std::perror("gfx-snap: pseudo-terminal");
        return 1;
    }
    struct winsize ws;
    std::memset(&ws, 0, sizeof ws);
    ws.ws_col = static_cast<unsigned short>(columns);
    ws.ws_row = static_cast<unsigned short>(rows);

    const pid_t pid = ::fork();
    if (pid < 0) {
        std::perror("gfx-snap: fork");
        return 1;
    }
    if (pid == 0) {
        ::setsid();
        const int slave = ::open(slavePath.c_str(), O_RDWR);
        if (slave < 0) _exit(127);
        ::ioctl(slave, TIOCSCTTY, 0);
        ::ioctl(slave, TIOCSWINSZ, &ws);
        ::dup2(slave, 0);
        ::dup2(slave, 1);
        ::dup2(slave, 2);
        if (slave > 2) ::close(slave);
        ::close(master);
        ::setenv("TERM", "xterm-256color", 1);
        ::setenv("COLORTERM", "truecolor", 1);
        ::setenv("COLUMNS", std::to_string(columns).c_str(), 1);
        ::setenv("LINES", std::to_string(rows).c_str(), 1);
        ::execvp(argv[i], argv + i);
        std::perror("gfx-snap: exec");
        _exit(127);
    }

    Emulator emu(columns, rows);
    const std::chrono::steady_clock::time_point t0 = std::chrono::steady_clock::now();
    std::size_t nextKey = 0;
    bool exited = false;
    int status = 0;
    while (seconds(t0) < at) {
        while (nextKey < keys.size() && keys[nextKey].at <= seconds(t0)) writeAll(master, keys[nextKey++].text);
        if (!pump(master, emu, kPollMs)) {  // the program closed its terminal
            exited = true;
            break;
        }
        if (::waitpid(pid, &status, WNOHANG) == pid) {
            while (pump(master, emu, kPollMs) && seconds(t0) < at + kQuitWaitSeconds) {
            }
            exited = true;
            break;
        }
    }
    // The picture: the screen as it is now (the program still running, or
    // just ended).
    gfx::Rect area = trim ? usedArea(emu.screen()) : gfx::Rect{0, 0, columns, rows};
    if (maxRows > 0) area.height = std::min(area.height, maxRows);
    const gfx::Image shot = gfx::ui::screenshot(emu.screen(), area, shotOptions);
    if (!exited) {
        writeAll(master, "q");
        if (!waitExit(pid, master, emu, kQuitWaitSeconds)) {
            ::kill(pid, SIGTERM);
            if (!waitExit(pid, master, emu, kTermWaitSeconds)) {
                ::kill(pid, SIGKILL);
                ::waitpid(pid, &status, 0);
            }
        }
    } else {
        ::waitpid(pid, &status, WNOHANG);
    }
    ::close(master);

    std::string error;
    if (!gfx::savePng(out, shot, error)) {
        std::cerr << "gfx-snap: " << out << ": " << error << "\n";
        return 1;
    }
    std::cerr << out << ": " << area.width << "x" << area.height << " cells, " << shot.width() << "x" << shot.height()
              << " pixels" << (exited ? " (the program ended)" : "") << "\n";
    return 0;
}
