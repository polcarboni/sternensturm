// The clouds behind the game: smooth noise (a few layers of blurred random
// values) drifting down; where it's above a threshold there are dim dots,
// more of them deeper inside. How many and their color come from
// CLOUD_STAGES, blended by the level (Game::cloudLevel, or the menus'
// App::menuSky). Drawn after everything else, on the cells still empty and
// not inside a sprite (Grid::owner).
#include "clouds.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include "colors.h"
#include "config.h"

// Random value at a whole-number point (the same every time).
static double lattice(int x, int y) { return (damageHash(x, y, 77) % 10000) / 10000.0; }

// Smoothly blended between the whole-number points around (x, y).
static double valueNoise(double x, double y) {
    int x0 = static_cast<int>(std::floor(x)), y0 = static_cast<int>(std::floor(y));
    double fx = x - x0, fy = y - y0;
    fx = fx * fx * (3 - 2 * fx), fy = fy * fy * (3 - 2 * fy);
    double a = lattice(x0, y0), b = lattice(x0 + 1, y0), c = lattice(x0, y0 + 1), d = lattice(x0 + 1, y0 + 1);
    return (a + (b - a) * fx) * (1 - fy) + (c + (d - c) * fx) * fy;
}

// Big shapes plus smaller detail: 0..1.
static double cloudNoise(double x, double y) {
    return 0.55 * valueNoise(x, y) + 0.3 * valueNoise(2 * x + 17.3, 2 * y + 5.1) +
           0.15 * valueNoise(4 * x + 3.7, 4 * y + 29.9);
}

// The noise value that `cover` of the sky is above (measured once).
static double threshold(double cover) {
    static const std::vector<double> sorted = [] {
        std::vector<double> v;
        for (int y = 0; y < 150; ++y)
            for (int x = 0; x < 150; ++x) v.push_back(cloudNoise(x * 0.37, y * 0.41));
        std::sort(v.begin(), v.end());
        return v;
    }();
    double q = std::clamp(1 - cover, 0.0, 1.0);
    return sorted[std::min(sorted.size() - 1, static_cast<size_t>(q * sorted.size()))];
}

double cloudTarget(const Game& g) {
    int last = static_cast<int>(std::size(CLOUD_STAGES)) - 1;
    return g.round > 1 ? last : std::min(g.stage, last);
}

double cloudSpeed(double level) { return CLOUD_DRIFT * (1 + CLOUD_DRIFT_GROWTH * std::max(0.0, level)); }

// The escape code for a cloud shade. The terminal game uses the exact color
// (true color). The web build uses only the colors pages that embed it
// understand (CONTRIBUTING.md, Output): the nearest of a few dim palette
// colors, from the game's color letters (colors.h).
static std::string shadeCode(int r, int g, int b) {
#ifdef WEB_BUILD
    struct Option { int r, g, b; char letter; };
    static const Option options[] = {
        {118, 118, 118, 'k'},  // gray (90)
        {135, 0, 0, 'd'},      // dark red (38;5;88)
        {175, 95, 255, 'p'},   // violet (38;5;135)
        {0, 175, 255, 'u'},    // blue (38;5;39)
        {175, 135, 95, 'b'},   // brown (38;5;137)
    };
    const Option* best = &options[0];
    long bestDist = -1;
    for (const Option& o : options) {
        long dr = r - o.r, dg = g - o.g, db = b - o.b;
        long dist = dr * dr + dg * dg + db * db;
        if (bestDist < 0 || dist < bestDist) best = &o, bestDist = dist;
    }
    return colorCode(best->letter);
#else
    return "\x1b[38;2;" + std::to_string(r) + ";" + std::to_string(g) + ";" + std::to_string(b) + "m";
#endif
}

void drawClouds(Grid& grid, double cloudLevel, double drift) {
    // The look between the two stages cloudLevel is between.
    int last = static_cast<int>(std::size(CLOUD_STAGES)) - 1;
    double level = std::clamp(cloudLevel, 0.0, static_cast<double>(last));
    int i = static_cast<int>(level);
    const CloudStage& a = CLOUD_STAGES[i];
    const CloudStage& b = CLOUD_STAGES[std::min(i + 1, last)];
    double f = level - i;
    auto mix = [f](double p, double q) { return p + (q - p) * f; };
    double cover = mix(a.cover, b.cover), strength = mix(a.strength, b.strength);
    if (cover <= 0 || strength <= 0) return;

    // Dot colors from the cloud edge (dimmer) to its middle.
    constexpr int SHADES = 6;
    static std::array<std::string, SHADES + 1> shade;
    for (int k = 1; k <= SHADES; ++k) {
        double s = 0.8 + 0.6 * k / SHADES;
        shade[k] = shadeCode(static_cast<int>(mix(a.r, b.r) * s), static_cast<int>(mix(a.g, b.g) * s),
                             static_cast<int>(mix(a.b, b.b) * s));
    }

    // Each dot belongs to a spot in the cloud (moving down with it a row at
    // a time), so the dots drift instead of flickering.
    // Inside a sprite (between two of its cells on a row, like the gaps in
    // a ship's outline): no dots. A gap wider than half the field is a
    // sprite wrapped around the edge, so not inside.
    std::vector<bool> inside(WIDTH * HEIGHT, false);
    std::vector<std::pair<int, int>> cells;  // (sprite, x) on one row
    for (int y = 0; y < HEIGHT; ++y) {
        cells.clear();
        for (int x = 0; x < WIDTH; ++x)
            if (int o = grid.owner[y * WIDTH + x]) cells.push_back({o, x});
        std::sort(cells.begin(), cells.end());
        for (size_t k = 1; k < cells.size(); ++k)
            if (cells[k].first == cells[k - 1].first && cells[k].second - cells[k - 1].second < WIDTH / 2)
                for (int x = cells[k - 1].second + 1; x < cells[k].second; ++x) inside[y * WIDTH + x] = true;
    }

    double t = threshold(cover);
    int shift = static_cast<int>(std::floor(drift));
    for (int y = 0; y < HEIGHT; ++y)
        for (int x = 0; x < WIDTH; ++x) {
            int i = y * WIDTH + x;
            if (grid.chars[i] != BACKGROUND || inside[i]) continue;
            double n = cloudNoise((x + shift * 0.3) / CLOUD_SCALE_X, (y - shift) / CLOUD_SCALE_Y);
            double d = std::clamp((n - t) / CLOUD_SOFT, 0.0, 1.0);
            if (d <= 0) continue;
            double chance = d * strength * CLOUD_DOTS;
            if ((damageHash(x, y - shift, 91) % 1000) / 1000.0 >= chance) continue;
            int k = std::max(1, static_cast<int>(std::lround(d * SHADES)));
            grid.chars[i] = asciiCell(CLOUD_DOT);
            grid.colors[i] = shade[k].c_str();
        }
}
