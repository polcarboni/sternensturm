// Drawing: colors, the cell grid, boxes, and writing frames to the terminal.
#pragma once
#include <string>
#include <vector>

#include "config.h"

// ANSI escape codes for colors.
inline const char* const COLOR_RESET = "\x1b[0m";
inline const char* const COLOR_DOT = "\x1b[90m";  // dim gray (background, status line)

const char* colorCode(char c);  // color letter ('y', 'c', ...) -> escape code
const char* asciiCell(char c);  // a one-character string usable as a grid cell
std::vector<std::string> splitCells(const char* s);  // UTF-8 string -> one string per cell

// A picture of the field: one (character, color) per cell.
struct Grid {
    std::vector<const char*> chars, colors;
    // Which sprite drew each cell (0 = none), so the clouds can tell a
    // sprite's inside (its empty spaces) from open sky.
    std::vector<int> owner;
    int sprite = 0, sprites = 0;
    Grid() : chars(WIDTH * HEIGHT, BACKGROUND), colors(WIDTH * HEIGHT, COLOR_DOT), owner(WIDTH * HEIGHT, 0) {}
    void put(int x, int y, const char* ch, const char* color) {
        if (x < 0 || x >= WIDTH || y < 0 || y >= HEIGHT) return;
        chars[y * WIDTH + x] = ch;
        colors[y * WIDTH + x] = color;
        owner[y * WIDTH + x] = sprite;
    }
    // The cells put between these belong to one sprite.
    void beginSprite() { sprite = ++sprites; }
    void endSprite() { sprite = 0; }
    void text(int x, int y, const std::string& s, char color) {
        for (size_t k = 0; k < s.size(); ++k)
            put(x + static_cast<int>(k), y, asciiCell(s[k]), colorCode(color));
    }
};

// A framed box in the middle of the field, one line of text per entry.
struct BoxLine {
    std::string text;
    char color = 'w';
};
void drawBox(Grid& grid, const std::vector<BoxLine>& lines);

// Write the grid and a status line to the terminal in one go (no flicker).
void present(const Grid& grid, std::string status);

