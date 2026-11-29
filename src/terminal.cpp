// ============================================================================
//  Graphicx - draw pictures, animations and video in a text terminal.
//  C++11, no dependencies (the optional image loader bundles stb_image).
//  https://github.com/solariun/Graphicx
// ----------------------------------------------------------------------------
//  File:   src/terminal.cpp
//  Layer:  Terminal helpers (optional part of the library, POSIX: macOS/Linux)
//
//  What this file does
//  -------------------
//  Implementation of include/graphicx/terminal.h with termios (input mode),
//  ioctl(TIOCGWINSZ) (size), poll() (key timeouts) and signal handlers
//  (resize and interrupt flags).
//
//  How it fits in
//  --------------
//  Used by tools/ and examples/.  The saved terminal settings are restored
//  by the Session destructor, so return normally (don't call exit()) to
//  leave the terminal in a good state.
//
//  Terminal notes
//  --------------
//  Arrow keys arrive as "ESC [ A" .. "ESC [ D" (or "ESC O A" .. in
//  application cursor mode); other escape sequences are consumed and
//  ignored.
//
//  Contributing
//  ------------
//  Only async-signal-safe work in the signal handlers (setting a flag).
//  parseEvent() reads untrusted bytes (anything can be typed or pasted):
//  no recursion, numbers saturate, every index is checked against the
//  buffer, and invalid UTF-8 becomes U+FFFD (never a control code point).
// ============================================================================
#include "graphicx/terminal.h"

#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

#include <algorithm>
#include <cstdint>
#include <vector>

namespace gfx {
namespace terminal {

namespace {

volatile sig_atomic_t gResized = 0;
volatile sig_atomic_t gInterrupted = 0;
termios gSaved;

void onResize(int) { gResized = 1; }
void onInterrupt(int) { gInterrupted = 1; }

// Reads whatever is available within timeoutMs.
void readAvailable(std::string& into, int timeoutMs) {
    pollfd pfd;
    pfd.fd = STDIN_FILENO;
    pfd.events = POLLIN;
    pfd.revents = 0;
    if (poll(&pfd, 1, timeoutMs) <= 0 || !(pfd.revents & POLLIN)) return;
    char buf[256];
    ssize_t n = ::read(STDIN_FILENO, buf, sizeof(buf));
    if (n > 0) into.append(buf, static_cast<size_t>(n));
}

}  // namespace

void makeRaw(termios& t) {
    // Keys one by one, unseen; Ctrl+V / Ctrl+O not swallowed (IEXTEN).
    t.c_lflag &= static_cast<tcflag_t>(~(ICANON | ECHO | IEXTEN));
    // No XON/XOFF: Ctrl+S / Ctrl+Q are keys, and Ctrl+S can't freeze the
    // output.  Enter arrives as CR (no CR/NL translation), all 8 bits kept.
    t.c_iflag &= static_cast<tcflag_t>(~(IXON | IXOFF | ICRNL | INLCR | IGNCR | ISTRIP));
    t.c_cc[VMIN] = 0;
    t.c_cc[VTIME] = 0;
}

Size size() {
    Size s = {80, 24};
    winsize ws;
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0 && ws.ws_row > 0) {
        s.columns = ws.ws_col;
        s.rows = ws.ws_row;
    }
    return s;
}

bool isTerminal() { return isatty(STDOUT_FILENO) != 0; }

Event::Event()
    : type(EventType::None),
      key(KeyNone),
      shift(false),
      alt(false),
      ctrl(false),
      button(MouseButton::None),
      action(MouseAction::Press),
      x(0),
      y(0) {}

Session::Session(bool alternateScreen) : alternateScreen_(alternateScreen), restoreInput_(false), mouse_(false) {
    if (isatty(STDIN_FILENO) && tcgetattr(STDIN_FILENO, &gSaved) == 0) {
        termios raw = gSaved;
        makeRaw(raw);
        tcsetattr(STDIN_FILENO, TCSANOW, &raw);
        restoreInput_ = true;
    }
    struct sigaction sa;
    sa.sa_flags = 0;
    sigemptyset(&sa.sa_mask);
    sa.sa_handler = onResize;
    sigaction(SIGWINCH, &sa, 0);
    sa.sa_handler = onInterrupt;
    sigaction(SIGINT, &sa, 0);
    sigaction(SIGTERM, &sa, 0);
    sigaction(SIGHUP, &sa, 0);
    write(std::string(alternateScreen_ ? "\x1b[?1049h" : "") + "\x1b[?25l\x1b[?7l\x1b[0m\x1b[2J\x1b[H");
}

Session::~Session() {
    if (mouse_) enableMouse(false);
    write(std::string("\x1b[0m\x1b[?7h\x1b[?25h") + (alternateScreen_ ? "\x1b[?1049l" : "\r\n"));
    if (restoreInput_) tcsetattr(STDIN_FILENO, TCSANOW, &gSaved);
}

void Session::write(const std::string& bytes) {
    const char* p = bytes.data();
    size_t left = bytes.size();
    while (left > 0) {
        ssize_t n = ::write(STDOUT_FILENO, p, left);
        if (n < 0) {
            if (errno == EINTR || errno == EAGAIN) continue;
            return;
        }
        p += n;
        left -= static_cast<size_t>(n);
    }
}

int Session::readKey(int timeoutMs) {
    if (pending_.empty()) readAvailable(pending_, timeoutMs);
    if (pending_.empty()) return KeyNone;

    unsigned char c = static_cast<unsigned char>(pending_[0]);
    if (c != 0x1B) {
        pending_.erase(0, 1);
        return c == '\n' ? KeyEnter : static_cast<int>(c);
    }
    if (pending_.size() == 1) readAvailable(pending_, 30);  // Esc key or a sequence?
    if (pending_.size() == 1 || (pending_[1] != '[' && pending_[1] != 'O')) {
        pending_.erase(0, 1);
        return KeyEscape;
    }
    // CSI / SS3 sequence: parameters until a final byte 0x40-0x7E.
    size_t end = 2;
    while (end < pending_.size() && (pending_[end] < 0x40 || pending_[end] > 0x7E)) ++end;
    if (end >= pending_.size()) {
        pending_.clear();  // incomplete: drop it
        return KeyNone;
    }
    char final = pending_[end];
    pending_.erase(0, end + 1);
    switch (final) {
        case 'A': return KeyUp;
        case 'B': return KeyDown;
        case 'C': return KeyRight;
        case 'D': return KeyLeft;
        default: return KeyNone;
    }
}

// ------------------------------------------------------------------ events --

void Session::enableMouse(bool on, bool motion) {
    enableMouse(on);
    if (on && motion) write("\x1b[?1003h");  // any-motion tracking
    else if (!on) write("\x1b[?1003l");
}

void Session::enableMouse(bool on) {
    // 1000: clicks, 1002: drags (motion with a button held), 1006: SGR
    // coordinates (no 223-column limit).
    write(on ? "\x1b[?1000h\x1b[?1002h\x1b[?1006h" : "\x1b[?1006l\x1b[?1002l\x1b[?1000l");
    mouse_ = on;
}

namespace {

// Modifier parameter of xterm sequences: 1 + (shift 1 | alt 2 | ctrl 4).
void applyModifier(Event& e, int param) {
    if (param < 2) return;
    int bits = param - 1;
    e.shift = (bits & 1) != 0;
    e.alt = (bits & 2) != 0;
    e.ctrl = (bits & 4) != 0;
}

// Splits "a;b;c" into integers (missing values = 0).  Values saturate at
// kMaxParam and at most 16 are kept: long digit runs from a hostile paste
// can't overflow an int or grow the list.
const int kMaxParam = 1000000;
std::vector<int> splitParams(const std::string& text) {
    std::vector<int> values(1, 0);
    for (size_t i = 0; i < text.size(); ++i) {
        char c = text[i];
        if (c == ';' || c == ':') {
            if (values.size() >= 16) break;
            values.push_back(0);
        } else if (c >= '0' && c <= '9') {
            int& v = values.back();
            v = v >= kMaxParam / 10 ? kMaxParam : v * 10 + (c - '0');
        }
    }
    return values;
}

// Strict UTF-8 (RFC 3629) at the front of `s`: sets cp and n (bytes).
// Returns 1 = done, 0 = need more bytes, -1 = invalid (cp = U+FFFD, n = 1).
int decodeUtf8(const std::string& s, std::uint32_t& cp, size_t& n) {
    const unsigned char c = static_cast<unsigned char>(s[0]);
    cp = 0xFFFD;
    n = 1;
    if (c < 0x80) {
        cp = c;
        return 1;
    }
    size_t len;
    unsigned char lo = 0x80, hi = 0xBF;
    if (c >= 0xC2 && c <= 0xDF) {
        len = 2;
    } else if (c >= 0xE0 && c <= 0xEF) {
        len = 3;
        if (c == 0xE0) lo = 0xA0;
        if (c == 0xED) hi = 0x9F;
    } else if (c >= 0xF0 && c <= 0xF4) {
        len = 4;
        if (c == 0xF0) lo = 0x90;
        if (c == 0xF4) hi = 0x8F;
    } else {
        return -1;  // stray continuation, overlong lead (C0 / C1) or F5..FF
    }
    std::uint32_t v = c & (0x7F >> len);
    for (size_t i = 1; i < len; ++i) {
        if (i >= s.size()) return 0;  // the rest has not arrived yet
        const unsigned char d = static_cast<unsigned char>(s[i]);
        if (i == 1 ? (d < lo || d > hi) : (d & 0xC0) != 0x80) return -1;
        v = (v << 6) | (d & 0x3F);
    }
    cp = v;
    n = len;
    return 1;
}

// One step of parseEvent: an event (1), not enough bytes yet (0), or
// something consumed and ignored (-1: unknown sequence).  Never recurses.
int parseStep(std::string& pending_, Event& e) {
    e = Event();
    const unsigned char c = static_cast<unsigned char>(pending_[0]);

    if (c != 0x1B) {
        std::uint32_t cp;
        size_t n;
        const int r = decodeUtf8(pending_, cp, n);
        if (r == 0) return 0;  // wait for the rest
        e.type = EventType::Key;
        if (n > 1 || r < 0) {
            e.key = static_cast<int>(cp);
        } else if (c == '\r' || c == '\n') {
            e.key = KeyEnter;
        } else if (c == '\t') {
            e.key = KeyTab;
        } else if (c == 127 || c == 8) {
            e.key = KeyBackspace;
        } else if (c == 0) {
            e.key = ' ';
            e.ctrl = true;
        } else if (c < 32) {
            e.key = 'a' + c - 1;  // Ctrl+A = 1 ... Ctrl+Z = 26
            e.ctrl = true;
        } else {
            e.key = c;
        }
        pending_.erase(0, n);
        return 1;
    }

    // CSI ( "Esc [" ) or SS3 ( "Esc O" ): parameters, then a final byte.
    // (The caller handled a lone Esc and Alt+key; anything else is dropped.)
    if (pending_.size() < 2 || (pending_[1] != '[' && pending_[1] != 'O')) {
        pending_.erase(0, 1);
        return -1;
    }
    // An unterminated run longer than any real key (a hostile paste) is
    // dropped instead of waited for; terminated ones parse whatever their
    // length (splitParams is bounded).
    const size_t kMaxPending = 4096;
    size_t end = 2;
    while (end < pending_.size()) {
        const unsigned char b = static_cast<unsigned char>(pending_[end]);
        if (b >= 0x40 && b <= 0x7E) break;  // final byte
        if (b < 0x20) {
            // A control byte (a new Esc ...) cuts it: drop what came so far.
            pending_.erase(0, end);
            return -1;
        }
        ++end;
    }
    if (end >= pending_.size() && end > kMaxPending) {
        pending_.erase(0, end);
        return -1;
    }
    if (end >= pending_.size()) return 0;  // incomplete
    std::string params = pending_.substr(2, end - 2);
    char final = pending_[end];
    pending_.erase(0, end + 1);

    e.type = EventType::Key;
    if (!params.empty() && params[0] == '<' && (final == 'M' || final == 'm')) {
        // SGR mouse: "<b;x;y" + M (press / motion) or m (release).
        std::vector<int> v = splitParams(params.substr(1));
        if (v.size() < 3) return -1;
        int b = v[0];
        e.type = EventType::Mouse;
        // 1-based on the wire; kept in 0 .. 32767 whatever was sent.
        e.x = std::max(0, std::min(v[1] - 1, 32767));
        e.y = std::max(0, std::min(v[2] - 1, 32767));
        e.shift = (b & 4) != 0;
        e.alt = (b & 8) != 0;
        e.ctrl = (b & 16) != 0;
        if (b & 64) {
            e.button = (b & 1) ? MouseButton::WheelDown : MouseButton::WheelUp;
            e.action = MouseAction::Press;
        } else {
            int which = b & 3;
            e.button = which == 0 ? MouseButton::Left : which == 1 ? MouseButton::Middle : which == 2 ? MouseButton::Right : MouseButton::None;
            if (b & 32) e.action = e.button == MouseButton::None ? MouseAction::Move : MouseAction::Drag;
            else e.action = final == 'M' ? MouseAction::Press : MouseAction::Release;
        }
        return 1;
    }

    std::vector<int> v = splitParams(params);
    if (v.size() >= 2) applyModifier(e, v[1]);
    switch (final) {
        case 'A': e.key = KeyUp; return 1;
        case 'B': e.key = KeyDown; return 1;
        case 'C': e.key = KeyRight; return 1;
        case 'D': e.key = KeyLeft; return 1;
        case 'H': e.key = KeyHome; return 1;
        case 'F': e.key = KeyEnd; return 1;
        case 'Z': e.key = KeyBackTab; e.shift = true; return 1;
        case 'P': e.key = KeyF1; return 1;
        case 'Q': e.key = KeyF2; return 1;
        case 'R': e.key = KeyF3; return 1;
        case 'S': e.key = KeyF4; return 1;
        case 'u':  // kitty keyboard protocol: code;modifiers u
            if (v[0] == 13) e.key = KeyEnter;
            else if (v[0] == 9) e.key = KeyTab;
            else if (v[0] == 27) e.key = KeyEscape;
            else if (v[0] == 127 || v[0] == 8) e.key = KeyBackspace;
            else if (v[0] < 32 || (v[0] >= 0x7F && v[0] < 0xA0) || (v[0] >= 0xD800 && v[0] <= 0xDFFF) || v[0] > 0x10FFFF) return -1;
            else e.key = v[0];
            return 1;
        case '~':
            switch (v[0]) {
                case 1: case 7: e.key = KeyHome; return 1;
                case 4: case 8: e.key = KeyEnd; return 1;
                case 2: e.key = KeyInsert; return 1;
                case 3: e.key = KeyDelete; return 1;
                case 5: e.key = KeyPageUp; return 1;
                case 6: e.key = KeyPageDown; return 1;
                case 11: case 12: case 13: case 14: case 15: e.key = KeyF1 + (v[0] - 11); return 1;
                case 17: case 18: case 19: case 20: case 21: e.key = KeyF6 + (v[0] - 17); return 1;
                case 23: case 24: e.key = KeyF11 + (v[0] - 23); return 1;
                default: break;
            }
            break;
        default: break;
    }
    // Something we don't handle (focus, paste brackets, reports): skip it.
    return -1;
}

}  // namespace

bool parseEvent(std::string& pending_, Event& e) {
    for (;;) {  // unknown sequences are skipped: a loop, never recursion
        e = Event();
        if (pending_.empty()) return false;
        if (pending_[0] == 0x1B) {
            if (pending_.size() == 1) {
                e.type = EventType::Key;
                e.key = KeyEscape;
                pending_.erase(0, 1);
                return true;
            }
            // Alt+key: Esc(s) followed by the key.
            size_t escapes = 0;
            while (pending_.size() >= 2 && pending_[0] == 0x1B && pending_[1] != '[' && pending_[1] != 'O') {
                pending_.erase(0, 1);
                ++escapes;
            }
            if (escapes > 0) {
                int r = -1;
                while (r < 0 && !pending_.empty()) {
                    if (pending_[0] == 0x1B && (pending_.size() == 1 || (pending_[1] != '[' && pending_[1] != 'O'))) {
                        e = Event();
                        e.type = EventType::Key;
                        e.key = KeyEscape;
                        pending_.erase(0, 1);
                        r = 1;
                        break;
                    }
                    r = parseStep(pending_, e);
                }
                if (r <= 0) {  // nothing complete after the Esc: the Esc key itself
                    e = Event();
                    e.type = EventType::Key;
                    e.key = KeyEscape;
                    e.alt = escapes > 1;
                    return true;
                }
                e.alt = true;
                return true;
            }
        }
        const int r = parseStep(pending_, e);
        if (r > 0) return true;
        if (r == 0) {
            e = Event();
            return false;
        }
    }
}

bool Session::readEvent(Event& event, int timeoutMs) {
    event = Event();
    if (resized()) {
        event.type = EventType::Resize;
        return true;
    }
    if (pending_.empty()) readAvailable(pending_, timeoutMs);
    if (pending_.empty()) return false;
    // A lone Esc, or a sequence cut by the read: wait briefly for the rest.
    if (pending_[0] == 0x1B && pending_.size() == 1) readAvailable(pending_, 30);
    if (parseEvent(pending_, event)) return true;
    if (!pending_.empty()) {
        readAvailable(pending_, 30);
        if (parseEvent(pending_, event)) return true;
        pending_.clear();  // garbage: drop it
    }
    return false;
}

std::string keyName(const Event& e) {
    std::string name;
    if (e.ctrl) name += "Ctrl+";
    if (e.alt) name += "Alt+";
    if (e.shift && e.key >= KeyUp) name += "Shift+";
    static const char* const special[] = {"Up", "Down", "Left", "Right", "Home", "End", "PgUp", "PgDn",
                                          "Ins", "Del", "Shift+Tab", "F1", "F2", "F3", "F4", "F5",
                                          "F6", "F7", "F8", "F9", "F10", "F11", "F12"};
    if (e.key >= KeyUp && e.key <= KeyF12) return name + special[e.key - KeyUp];
    switch (e.key) {
        case KeyEnter: return name + "Enter";
        case KeyTab: return name + "Tab";
        case KeyEscape: return name + "Esc";
        case KeyBackspace: return name + "Backspace";
        case ' ': return name + "Space";
        default: break;
    }
    // Code point -> UTF-8.
    int cp = e.key;
    // Never a control character or an invalid code point in a name.
    if (cp < 0x20 || (cp >= 0x7F && cp < 0xA0) || (cp >= 0xD800 && cp <= 0xDFFF) || cp > 0x10FFFF) return name + "?";
    if (cp < 0x80) {
        name.push_back(static_cast<char>(cp));
    } else if (cp < 0x800) {
        name.push_back(static_cast<char>(0xC0 | (cp >> 6)));
        name.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp < 0x10000) {
        name.push_back(static_cast<char>(0xE0 | (cp >> 12)));
        name.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        name.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else {
        name.push_back(static_cast<char>(0xF0 | (cp >> 18)));
        name.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
        name.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        name.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
    return name;
}

bool Session::resized() {
    if (!gResized) return false;
    gResized = 0;
    return true;
}

bool Session::interrupted() { return gInterrupted != 0; }

}  // namespace terminal
}  // namespace gfx
