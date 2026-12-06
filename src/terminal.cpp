// Terminal setup: raw mode, kitty keyboard protocol, reading input.
#include "terminal.h"

#include <algorithm>
#include <cctype>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <poll.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

#include "config.h"

static termios g_original;
bool g_kittyKeys = false;

// Restore the terminal to how it was before the game started.
static void restoreTerminal() {
    if (g_kittyKeys) {
        // Turn off the keyboard protocol and focus reporting.
        std::fputs("\x1b[<u\x1b[?1004l", stdout);
    }
    // Reset colors, show cursor, leave alternate screen.
    std::fputs("\x1b[0m\x1b[?25h\x1b[?1049l", stdout);
    std::fflush(stdout);
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &g_original);
}

static void onSignal(int) {
    restoreTerminal();
    std::_Exit(0);
}

// Put the terminal in "raw" mode: keys arrive immediately, without Enter,
// and are not echoed on screen.
void enableRawMode() {
    tcgetattr(STDIN_FILENO, &g_original);
    std::atexit(restoreTerminal);
    std::signal(SIGINT, onSignal);
    std::signal(SIGTERM, onSignal);

    termios raw = g_original;
    raw.c_lflag &= ~(ECHO | ICANON);
    raw.c_cc[VMIN] = 1;
    raw.c_cc[VTIME] = 0;
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw);

    // Enter alternate screen (like vim/less) and hide the cursor.
    std::fputs("\x1b[?1049h\x1b[?25l", stdout);
    std::fflush(stdout);
}

// Ask the terminal whether it supports the kitty keyboard protocol.
// We send two queries: "which keyboard flags are on?" (only answered by
// terminals with the protocol) and "who are you?" (answered by every
// terminal). If the first answer arrives before the second, it's supported.
bool detectKittyKeyboard() {
    std::fputs("\x1b[?u\x1b[c", stdout);
    std::fflush(stdout);

    std::string reply;
    auto deadline = Clock::now() + ms(500);
    while (Clock::now() < deadline) {
        int left = std::chrono::duration_cast<ms>(deadline - Clock::now()).count();
        pollfd pfd{STDIN_FILENO, POLLIN, 0};
        if (poll(&pfd, 1, std::max(left, 0)) <= 0) break;
        char buf[64];
        ssize_t n = read(STDIN_FILENO, buf, sizeof buf);
        if (n <= 0) break;
        reply.append(buf, n);

        // Look for "ESC [ ? <digits> u" (keyboard flags) and
        // "ESC [ ? ... c" (device attributes, always last).
        bool sawFlags = false;
        for (size_t i = reply.find("\x1b[?"); i != std::string::npos;
             i = reply.find("\x1b[?", i + 1)) {
            size_t j = i + 3;
            while (j < reply.size() &&
                   (std::isdigit(static_cast<unsigned char>(reply[j])) || reply[j] == ';'))
                ++j;
            if (j >= reply.size()) break;  // incomplete, wait for more
            if (reply[j] == 'u') sawFlags = true;
            if (reply[j] == 'c') return sawFlags;
        }
    }
    return false;
}

void enableKittyKeyboard() {
    // Flags: 1 = disambiguate keys, 2 = report press/repeat/release,
    //        8 = report every key (letters too) as an escape code.
    // Also turn on focus reporting, so keys can be released when the window
    // loses focus (otherwise a key held while switching away would get stuck).
    std::fputs("\x1b[>11u\x1b[?1004h", stdout);
    std::fflush(stdout);
    g_kittyKeys = true;
}

bool terminalIsBigEnough() {
    winsize ws{};
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) != 0 || ws.ws_col == 0) return true;
    return ws.ws_col >= WIDTH && ws.ws_row >= HEIGHT + 1;  // +1 for status line
}

// Wait for input, but not past `until`. Appends what arrived to `buf`.
// Returns false if the terminal closed.
bool readInput(std::string& buf, Clock::time_point until, bool& gotInput) {
    auto wait = std::chrono::duration_cast<ms>(until - Clock::now());
    if (g_kittyKeys) wait = std::min(wait, ms(5));  // keep held-key movement smooth
    pollfd pfd{STDIN_FILENO, POLLIN, 0};
    gotInput = poll(&pfd, 1, std::max<int>(0, wait.count())) > 0;
    if (!gotInput) return true;
    char bytes[256];
    ssize_t n = read(STDIN_FILENO, bytes, sizeof bytes);
    if (n <= 0) return false;
    buf.append(bytes, n);
    return true;
}
