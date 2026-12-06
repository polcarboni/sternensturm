// Drawing: colors, the cell grid, boxes, and writing frames to the terminal.
#include "render.h"

#include <algorithm>
#include <cstdio>

#include "terminal.h"

const char* colorCode(char c) {
    switch (c) {
        case 'y': return "\x1b[1;93m";  // bold yellow
        case 'c': return "\x1b[1;96m";  // bold cyan
        case 'w': return "\x1b[1;97m";  // bold white
        case 'r': return "\x1b[1;91m";  // bold red
        case 'g': return "\x1b[1;92m";  // bold green
        case 'm': return "\x1b[1;95m";  // bold magenta
        case 'k': return "\x1b[90m";    // gray
        case 'b': return "\x1b[38;5;137m";  // rocky brown
        case 'o': return "\x1b[1;38;5;208m";  // bold orange
        case 'd': return "\x1b[38;5;88m";   // dark red
        case 'u': return "\x1b[1;38;5;39m";   // blue
        case 't': return "\x1b[1;38;5;43m";   // teal
        case 'l': return "\x1b[1;38;5;148m";  // lime
        case 's': return "\x1b[38;5;250m";    // stone gray
        case 'p': return "\x1b[1;38;5;135m";  // violet
        case 'L': return "\x1b[30;107m";      // lightning: black on bright white
        default:  return COLOR_RESET;
    }
}

// Split a UTF-8 string into screen cells (one character each).
std::vector<std::string> splitCells(const char* s) {
    std::vector<std::string> out;
    for (; *s; ++s) {
        unsigned char c = static_cast<unsigned char>(*s);
        if ((c & 0xC0) != 0x80) out.emplace_back();  // start of a character
        out.back() += *s;
    }
    return out;
}

// A one-character string for an ASCII character, usable as a grid cell.
const char* asciiCell(char c) {
    static char table[128][2];
    unsigned char u = static_cast<unsigned char>(c) & 0x7F;
    table[u][0] = static_cast<char>(u);
    return table[u];
}

void drawBox(Grid& grid, const std::vector<BoxLine>& lines) {
    size_t inner = 28;
    for (const BoxLine& l : lines) inner = std::max(inner, l.text.size() + 4);
    int w = static_cast<int>(inner) + 2, h = static_cast<int>(lines.size()) + 2;
    int left = (WIDTH - w) / 2, top = (HEIGHT - h) / 2;
    std::string edge = "+" + std::string(inner, '-') + "+";
    grid.beginSprite();  // no clouds inside
    grid.text(left, top, edge, 'w');
    grid.text(left, top + h - 1, edge, 'w');
    for (size_t k = 0; k < lines.size(); ++k) {
        int y = top + 1 + static_cast<int>(k);
        grid.text(left, y, "|" + std::string(inner, ' ') + "|", 'w');
        int pad = (static_cast<int>(inner) - static_cast<int>(lines[k].text.size())) / 2;
        grid.text(left + 1 + pad, y, lines[k].text, lines[k].color);
    }
    grid.endSprite();
}

// Write the grid and a status line to the terminal in one go (no flicker).
void present(const Grid& grid, std::string status) {
    static int lastBigEnough = -1;
    bool bigEnough = terminalIsBigEnough();

    std::string frame;
    frame.reserve((WIDTH + 2) * HEIGHT + 1024);
    // Clear the screen only when switching between field and message,
    // otherwise just overwrite from the top-left (clearing every frame flickers).
    if (bigEnough != lastBigEnough) frame += "\x1b[2J";
    lastBigEnough = bigEnough;
    frame += "\x1b[H";

    if (!bigEnough) {
        frame += "Terminal too small: please resize to at least " +
                 std::to_string(WIDTH) + "x" + std::to_string(HEIGHT + 1);
    } else {
        const char* current = nullptr;  // color currently active
        for (int y = 0; y < HEIGHT; ++y) {
            for (int x = 0; x < WIDTH; ++x) {
                int i = y * WIDTH + x;
                // Only send a color code when the color changes.
                if (grid.colors[i] != current) {
                    frame += COLOR_RESET;
                    frame += grid.colors[i];
                    current = grid.colors[i];
                }
                frame += grid.chars[i];
            }
            frame += "\r\n";
        }
        // Status line under the field (padded to clear old text).
        status.resize(WIDTH, ' ');
        frame += COLOR_RESET;
        frame += COLOR_DOT;
        frame += status;
        frame += COLOR_RESET;
    }

    std::fwrite(frame.data(), 1, frame.size(), stdout);
    std::fflush(stdout);
}


