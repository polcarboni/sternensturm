// Key events: turning terminal bytes into keys, and which keys are held.
#pragma once
#include <algorithm>
#include <iterator>
#include <string>
#include <vector>

enum class KeyEvent { Press, Repeat, Release, FocusLost };

struct Key {
    int code;  // lowercase character code, e.g. 'w', ' ', or one of KEY_*
    bool ctrl;
    KeyEvent event;
};

// Key codes for keys that aren't plain characters.
constexpr int KEY_ENTER = 13;
constexpr int KEY_ESC = 27;
constexpr int KEY_BACKSPACE = 127;
constexpr int KEY_UP = 1001;
constexpr int KEY_DOWN = 1002;

// Turn raw bytes from the terminal into key events. Incomplete escape
// sequences stay in `buf`; a lone ESC at the end counts as the Esc key only
// when `flushEsc` is set.
std::vector<Key> parseInput(std::string& buf, bool flushEsc);

// Which keys are down (held-key mode only).
struct InputState {
    bool held[128] = {};
    // A press that stopped the drift is "used up": holding that key does
    // not move the ship until it is released and pressed again.
    bool usedUp[128] = {};

    bool isHeld(int code) const { return code >= 0 && code < 128 && held[code]; }
    bool drives(int code) const { return isHeld(code) && !usedUp[code]; }
    void clear() {
        std::fill(std::begin(held), std::end(held), false);
        std::fill(std::begin(usedUp), std::end(usedUp), false);
    }
};

// A "press" of a key that is still held down is really a repeat (Ghostty).
Key normalizeKey(const InputState& in, Key k);
