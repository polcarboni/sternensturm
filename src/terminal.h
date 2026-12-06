// Terminal setup: raw mode, kitty keyboard protocol, reading input.
#pragma once
#include <chrono>
#include <string>

// True when the terminal reports key presses and releases (held-key mode).
extern bool g_kittyKeys;

void enableRawMode();         // also restores the terminal automatically on exit
bool detectKittyKeyboard();   // does the terminal support held-key reporting?
void enableKittyKeyboard();
bool terminalIsBigEnough();

// Wait for input, but not past `until`. Appends what arrived to `buf`.
// Returns false if the terminal closed.
bool readInput(std::string& buf, std::chrono::steady_clock::time_point until, bool& gotInput);
