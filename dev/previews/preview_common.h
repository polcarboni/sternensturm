// Shared drawing code for the design previews: shows designs side by side,
// in color, on an empty background (spaces are transparent).
#pragma once
#include <algorithm>
#include <cmath>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <thread>
#include <cstdio>
#include <string>
#include <vector>

#include "../../src/designs.h"

// Color letters, same as the game: y yellow, c cyan, w white, r red, g green,
// m magenta, o orange, d dark red, b brown, k gray, u blue, t teal, l lime,
// s stone gray, p violet.
inline const char* colorCode(char c) {
    switch (c) {
        case 'y': return "\x1b[1;93m";
        case 'c': return "\x1b[1;96m";
        case 'w': return "\x1b[1;97m";
        case 'r': return "\x1b[1;91m";
        case 'g': return "\x1b[1;92m";
        case 'm': return "\x1b[1;95m";
        case 'o': return "\x1b[1;38;5;208m";
        case 'd': return "\x1b[38;5;88m";
        case 'b': return "\x1b[38;5;137m";
        case 'u': return "\x1b[1;38;5;39m";   // blue
        case 't': return "\x1b[1;38;5;43m";   // teal
        case 'l': return "\x1b[1;38;5;148m";  // lime
        case 's': return "\x1b[38;5;250m";    // stone gray
        case 'p': return "\x1b[1;38;5;135m";  // violet
        default:  return "\x1b[90m";
    }
}


// Designs side by side, each in its own box on an empty background, names on
// top. With t >= 0 (animated) the damage moves and burning parts smoke, and
// there is extra room above each design for the smoke to rise.
inline void showDesigns(const std::vector<Design>& designs, int perRow, int t = -1) {
    size_t maxW = 0, maxH = 0;
    for (const Design& d : designs) {
        maxH = std::max(maxH, d.rows.size());
        for (const char* r : d.rows) maxW = std::max(maxW, std::string(r).size());
    }
    const int headroom = t >= 0 ? 4 : 1;  // rows above the design
    int cellW = static_cast<int>(std::max<size_t>(maxW + 6, 16));
    int cellH = static_cast<int>(maxH) + headroom + 1;
    static std::vector<std::vector<SmokePuff>> smoke;  // per design, kept between frames
    smoke.resize(designs.size());

    std::string out;
    for (size_t first = 0; first < designs.size(); first += perRow) {
        size_t last = std::min(first + perRow, designs.size());
        for (size_t i = first; i < last; ++i) {  // names
            std::string name = designs[i].name;
            name.resize(cellW, ' ');
            out += "\x1b[0m" + name + "  ";
        }
        out += "\n";
        // Each box as a grid of (char, color), so smoke can float over it.
        std::vector<std::vector<std::string>> boxes;
        for (size_t i = first; i < last; ++i) {
            const Design& d = designs[i];
            int h = static_cast<int>(d.rows.size());
            int w = 0;
            for (const char* r : d.rows) w = std::max(w, static_cast<int>(std::string(r).size()));
            int top = headroom + (static_cast<int>(maxH) - h) / 2, left = (cellW - w) / 2;
            std::vector<std::string> ch(cellH, std::string(cellW, ' ')), col(cellH, std::string(cellW, 'k'));
            for (int sy = 0; sy < h; ++sy)
                for (int sx = 0; d.rows[sy][sx]; ++sx) {
                    char c = d.rows[sy][sx];
                    if (c == ' ') continue;
                    if (t >= 0 && smokes(c)) emitSmoke(smoke[i], left + sx, top + sy);
                    char color = colorFor(d, c);
                    if (t >= 0) c = animateDamage(c, sx, sy, t, color);
                    ch[top + sy][left + sx] = c;
                    col[top + sy][left + sx] = color;
                }
            if (t >= 0) {
                moveSmoke(smoke[i]);
                for (const SmokePuff& p : smoke[i]) {
                    int x = static_cast<int>(std::lround(p.x)), y = static_cast<int>(std::lround(p.y));
                    if (x < 0 || x >= cellW || y < 0 || y >= cellH || ch[y][x] != ' ') continue;  // behind the ship
                    char color;
                    ch[y][x] = smokeLook(p, color);
                    col[y][x] = color;
                }
            }
            boxes.push_back(ch);
            boxes.push_back(col);
        }
        for (int y = 0; y < cellH; ++y) {
            for (size_t b = 0; b < boxes.size(); b += 2) {
                for (int x = 0; x < cellW; ++x) {
                    out += "\x1b[0m";
                    out += colorCode(boxes[b + 1][y][x]);
                    out += boxes[b][y][x];
                }
                out += "\x1b[0m  ";
            }
            out += "\n";
        }
        out += "\n";
    }
    std::fputs(out.c_str(), stdout);
}

// Like showDesigns, but redrawn every 30 ms so the damage is animated.
// Runs until Ctrl+C.
inline void showDesignsAnimated(const std::vector<Design>& designs, int perRow) {
    std::signal(SIGINT, [](int) { std::fputs("\x1b[0m\x1b[?25h\n", stdout); std::_Exit(0); });
    std::fputs("\x1b[2J\x1b[?25l", stdout);
    for (int t = 0;; ++t) {
        std::fputs("\x1b[H", stdout);
        showDesigns(designs, perRow, t);
        std::fputs("\x1b[0m\x1b[90mAnimated damage. Ctrl+C = quit\x1b[0m", stdout);
        std::fflush(stdout);
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
    }
}
