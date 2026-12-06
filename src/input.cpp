// Turning terminal bytes into key events.
#include "input.h"

#include <cctype>
#include <cstdlib>

#include "terminal.h"

// Turn raw bytes from the terminal into key events.
// Incomplete escape sequences stay in `buf` until the rest arrives; a lone
// ESC at the end is only taken as the Esc key when `flushEsc` is set (no
// more bytes arrived, so it isn't the start of a sequence).
std::vector<Key> parseInput(std::string& buf, bool flushEsc) {
    std::vector<Key> keys;
    // "<x>;<modifiers>[:<event>]" -> ctrl flag and event type.
    auto modsAndEvent = [](const std::string& params, bool& ctrl, KeyEvent& ev) {
        int mods = 1, event = 1;
        size_t semi = params.find(';');
        if (semi != std::string::npos) {
            mods = std::atoi(params.c_str() + semi + 1);
            size_t colon = params.find(':', semi);
            size_t nextSemi = params.find(';', semi + 1);
            if (colon != std::string::npos && colon < nextSemi)
                event = std::atoi(params.c_str() + colon + 1);
        }
        ctrl = ((mods - 1) & 4) != 0;
        ev = event == 3 ? KeyEvent::Release : event == 2 ? KeyEvent::Repeat : KeyEvent::Press;
    };

    size_t i = 0;
    while (i < buf.size()) {
        if (buf[i] != '\x1b') {
            // Plain character (basic mode).
            int c = std::tolower(static_cast<unsigned char>(buf[i]));
            if (c == '\n' || c == '\r') c = KEY_ENTER;
            if (c == 8) c = KEY_BACKSPACE;
            keys.push_back({c, false, KeyEvent::Press});
            ++i;
            continue;
        }
        if (i + 1 >= buf.size()) {
            if (flushEsc) { keys.push_back({KEY_ESC, false, KeyEvent::Press}); ++i; }
            break;  // otherwise wait for more
        }
        if (buf[i + 1] == 'O') {
            // ESC O A / ESC O B: arrow keys in some terminals.
            if (i + 2 >= buf.size()) break;
            char f = buf[i + 2];
            if (f == 'A') keys.push_back({KEY_UP, false, KeyEvent::Press});
            if (f == 'B') keys.push_back({KEY_DOWN, false, KeyEvent::Press});
            i += 3;
            continue;
        }
        if (buf[i + 1] != '[') {
            keys.push_back({KEY_ESC, false, KeyEvent::Press});
            ++i;
            continue;
        }
        // Escape sequence: ESC [ <params> <final letter>
        size_t j = i + 2;
        while (j < buf.size() && !(buf[j] >= 0x40 && buf[j] <= 0x7E)) ++j;
        if (j >= buf.size()) break;  // incomplete, wait for more

        std::string params = buf.substr(i + 2, j - (i + 2));
        char final = buf[j];
        i = j + 1;

        bool ctrl = false;
        KeyEvent ev = KeyEvent::Press;
        if (final == 'O' && params.empty()) {  // window lost focus
            keys.push_back({0, false, KeyEvent::FocusLost});
        } else if (final == 'A' || final == 'B') {  // arrow up / down
            modsAndEvent(params, ctrl, ev);
            keys.push_back({final == 'A' ? KEY_UP : KEY_DOWN, ctrl, ev});
        } else if (final == 'u' && !params.empty() &&
                   std::isdigit(static_cast<unsigned char>(params[0]))) {
            // Kitty key: <code>[:alt...] [; <modifiers>[:<event>]] ...
            int code = std::atoi(params.c_str());
            modsAndEvent(params, ctrl, ev);
            if (code == 8) code = KEY_BACKSPACE;
            keys.push_back({code < 128 ? std::tolower(code) : code, ctrl, ev});
        }
        // Other sequences (left/right arrows, focus gained, ...) are ignored.
    }
    buf.erase(0, i);
    return keys;
}

// Some terminals (e.g. Ghostty) report auto-repeat as new presses.
// A "press" of a key that is still held down is really a repeat.
Key normalizeKey(const InputState& in, Key k) {
    if (g_kittyKeys && k.event == KeyEvent::Press && in.isHeld(k.code)) k.event = KeyEvent::Repeat;
    return k;
}
