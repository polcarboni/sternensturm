// Movement and shape helpers for the things in the game.
#include "entities.h"

#include <algorithm>
#include <cstdlib>

#include "config.h"
#include "render.h"

// Move one step along a direction like (2, 1): always along the long axis,
// and along the short axis only when its share adds up (here: every 2nd step).
// `err` remembers the progress between steps.
void stepAlong(int& x, int& y, int dx, int dy, int& err) {
    int ax = std::abs(dx), ay = std::abs(dy);
    int sx = (dx > 0) - (dx < 0), sy = (dy > 0) - (dy < 0);
    int major = std::max(ax, ay), minor = std::min(ax, ay);
    err += minor;
    bool stepMinor = err >= major;
    if (stepMinor) err -= major;
    if (ax >= ay) { x += sx; if (stepMinor) y += sy; }
    else          { y += sy; if (stepMinor) x += sx; }
}

// Move a fragment one step along its direction.
void stepFragment(Fragment& f) { stepAlong(f.x, f.y, f.dx, f.dy, f.err); }

// Give a rock a shape (and the size that comes with it).
void setRockType(Rock& r, const RockType* type) {
    r.type = type;
    r.h = static_cast<int>(type->shape.size());
    r.w = static_cast<int>(std::string(type->shape[0]).size());
}

// Does this rock have a solid (non-space) cell at (x, y)?
bool rockCovers(const Rock& r, int x, int y) {
    if (!r.alive || r.dying > 0 || r.breaking > 0 || y < r.y || y >= r.y + r.h) return false;
    int dx = ((x - r.x) % WIDTH + WIDTH) % WIDTH;  // wrap-aware
    return dx >= 0 && dx < r.w && r.type->shape[y - r.y][dx] != ' ';
}

// The ship sprite split into screen cells (done once).
const std::vector<std::vector<std::string>>& shipCells() {
    static const std::vector<std::vector<std::string>> cells = [] {
        std::vector<std::vector<std::string>> rows;
        for (const char* row : SHIP) rows.push_back(splitCells(row));
        return rows;
    }();
    return cells;
}

// POWERUP_BOX split into cells (done once).
const BoxShape& powerupBox() {
    static const BoxShape box = [] {
        BoxShape b{{}, 0, 0, 0, 0};
        for (const char* row : POWERUP_BOX) b.cells.push_back(splitCells(row));
        b.h = static_cast<int>(b.cells.size());
        for (int y = 0; y < b.h; ++y) {
            b.w = std::max(b.w, static_cast<int>(b.cells[y].size()));
            for (int x = 0; x < static_cast<int>(b.cells[y].size()); ++x)
                if (b.cells[y][x] == "*") { b.letterX = x; b.letterY = y; }
        }
        return b;
    }();
    return box;
}
