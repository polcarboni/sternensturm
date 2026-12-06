// The browser version of src/terminal.cpp: `make wasm` compiles this file in
// place of that one (every other source file is the same as in the terminal
// game). The page that runs the module provides what the terminal did; see
// "Web build" in README.md for the contract.
//
// What the terminal did, and what the page does instead:
//   - Output: the game writes ANSI frames to stdout. The module's stdout
//     (Module.stdout, set by the page) collects the bytes;
//     readInput() calls Module.sternFrame() to show the finished frame.
//   - Input: the page turns keydown / keyup into kitty keyboard protocol
//     sequences (the same bytes Ghostty sends), so held keys work. They
//     wait in Module.sternTakeInput() until the game reads them.
//   - Waiting: the game's main loop (src/run.cpp) never returns. Built with
//     ASYNCIFY, emscripten_sleep() hands control back to the browser while
//     the game waits for the next tick, so the page stays responsive.
#include "terminal.h"

#include <algorithm>
#include <emscripten.h>

#include "config.h"

bool g_kittyKeys = false;

// Show the frame the game just wrote.
EM_JS(void, sternFrame, (), {
  if (Module.sternFrame) Module.sternFrame();
});

// Copy waiting key bytes (ASCII escape sequences) into buf; returns how many.
EM_JS(int, sternTakeInput, (char* buf, int cap), {
  const s = Module.sternTakeInput ? Module.sternTakeInput(cap) : "";
  for (let i = 0; i < s.length; i++) HEAPU8[buf + i] = s.charCodeAt(i);
  return s.length;
});

void enableRawMode() {}                       // the page is always "raw"
bool detectKittyKeyboard() { return true; }   // the page sends press / repeat / release
void enableKittyKeyboard() { g_kittyKeys = true; }
bool terminalIsBigEnough() { return true; }   // the page scales the 100 x 31 field to fit

bool readInput(std::string& buf, Clock::time_point until, bool& gotInput) {
    sternFrame();
    // Like the terminal version in held-key mode: wait at most 5 ms.
    auto wait = std::chrono::duration_cast<ms>(until - Clock::now());
    wait = std::clamp(wait, ms(0), ms(5));
    emscripten_sleep(static_cast<unsigned>(wait.count()));  // 0 still yields to the browser
    char bytes[256];
    int n = sternTakeInput(bytes, sizeof bytes);
    gotInput = n > 0;
    buf.append(bytes, n);
    return true;
}
