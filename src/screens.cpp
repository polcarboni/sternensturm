// The three screens (main menu, high scores, playing): keys and drawing.
#include "screens.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <iterator>

#include "clouds.h"
#include "config.h"
#include "render.h"
#include "version.h"
#include "terminal.h"

// Arrow menus: the main menu and the game over menu work the same way.
// EXIT is always last, and left out where the game can't quit (web build).
const char* const MENU_ITEMS[] = {"PLAY", "SCORES", "EXIT"};
constexpr int MENU_COUNT = CAN_QUIT ? 3 : 2;
const char* const GAME_OVER_ITEMS[] = {"PLAY AGAIN", "MENU", "EXIT"};
constexpr int GAME_OVER_COUNT = CAN_QUIT ? 3 : 2;
const char* const TEST_OVER_ITEMS[] = {"RETRY", "BOSS SELECT", "EXIT"};  // boss test
const char* const NAME_ITEMS[] = {"SAVE", "SKIP"};
constexpr int NAME_COUNT = 2;

// Option lines with "> " in front of the selected one, then the key hint.
// A `disabled` item is shown in gray (it can be selected but does nothing yet).
static void addMenuLines(std::vector<BoxLine>& lines, const char* const items[], int count,
                         int selected, const char* hint = "W/S or arrows, Enter = select",
                         int disabled = -1) {
    // Each option centered on its own, the arrow just before it. All lines
    // are as wide as the longest, so the box keeps them centered together.
    size_t width = 0;
    for (int k = 0; k < count; ++k) width = std::max(width, std::strlen(items[k]));
    for (int k = 0; k < count; ++k) {
        size_t len = std::strlen(items[k]), pad = (width - len) / 2;
        std::string line = std::string(pad, ' ') + (k == selected ? "> " : "  ") + items[k] +
                           std::string(width - len - pad + 2, ' ');  // +2: balances the arrow
        char color = k == disabled ? 'k' : k == selected ? 'y' : 'w';
        lines.push_back({line, color});
    }
    lines.push_back({"", 'w'});
    lines.push_back({hint, 'k'});
}

// Moves the arrow for up/down keys (also W/S unless `letters` is false, e.g.
// while typing a name). Returns true if the key was one of them.
static bool moveArrow(int& selected, int count, const Key& k, bool letters = true) {
    if (k.code == KEY_UP || (letters && k.code == 'w')) selected = (selected + count - 1) % count;
    else if (k.code == KEY_DOWN || (letters && k.code == 's')) selected = (selected + 1) % count;
    else return false;
    return true;
}

// Draw text-art centered on (cx, cy) in one color, wrapping at the sides.
// Spaces are transparent; '$' is replaced by `letter`.
static void drawCentered(Grid& grid, const std::vector<const char*>& rows, int cx, int cy,
                         char color, char letter = ' ') {
    grid.beginSprite();
    int h = static_cast<int>(rows.size());
    for (int y = 0; y < h; ++y) {
        int w = static_cast<int>(std::strlen(rows[y]));
        for (int x = 0; x < w; ++x) {
            char c = rows[y][x] == '$' ? letter : rows[y][x];
            if (c == ' ') continue;
            grid.put(wrap(cx - w / 2 + x, WIDTH), cy - h / 2 + y, asciiCell(c), colorCode(color));
        }
    }
    grid.endSprite();
}

// The color an enemy flashes when hit: white, or FLASH_ON_WHITE for white
// ones (white on white wouldn't show).
static char flashColor(const Design& d) { return d.body == 'w' ? FLASH_ON_WHITE : 'w'; }

// A design at (ox, oy): colors by character, damage marks animated, all
// white while flashing. Rows may be changed from the design's (blinking
// lights...); `show` can hide cells (fading).
template <typename Show>
static void drawDesign(Grid& grid, const Design& d, const std::vector<std::string>& rows, int ox, int oy,
                       bool white, int time, Show show) {
    grid.beginSprite();
    for (int ry = 0; ry < static_cast<int>(rows.size()); ++ry)
        for (int rx = 0; rx < static_cast<int>(rows[ry].size()); ++rx) {
            char c = rows[ry][rx];
            if (c == ' ' || !show(rx, ry)) continue;
            char color = colorFor(d, c);
            c = animateDamage(c, rx, ry, time, color);
            grid.put(ox + rx, oy + ry, asciiCell(c), colorCode(white ? flashColor(d) : color));
        }
    grid.endSprite();
}

// Small ships, the boss, their shots and explosions.
static void drawEnemies(Grid& grid, const Game& g) {
    auto all = [](int, int) { return true; };
    const Boss& b = g.boss;
    // Smoke from the boss's burning parts, behind everything (only on empty
    // space, so rocks show through).
    for (const SmokePuff& p : g.smoke) {
        int x = static_cast<int>(std::lround(p.x)), y = static_cast<int>(std::lround(p.y));
        if (x < 0 || x >= WIDTH || y < 0 || y >= HEIGHT || grid.chars[y * WIDTH + x] != BACKGROUND) continue;
        char color, c = smokeLook(p, color);
        grid.put(x, y, asciiCell(c), colorCode(color));
    }
    // Spin: dust pulled in from all around, drawn behind everything else.
    if (b.active && b.entering == 0 && b.dying == 0 && b.type->phases[b.phase].pattern == Pattern::Spin) {
        const Design& d = bossLook(b);
        int w = 0;
        for (const char* r : d.rows) w = std::max(w, static_cast<int>(std::strlen(r)));
        double cx = b.x + w / 2.0, cy = b.y + d.rows.size() / 2.0;
        double sk = b.phaseTime * b.type->phases[b.phase].speed;
        for (int i = 0; i < SPIN_DUST; ++i) {
            // Each speck starts at the edge at its own angle and time, and
            // turns faster as it gets closer.
            double f = std::fmod(sk * SPIN_DUST_SPEED + i * 0.618, 1.0);  // 0 = edge, 1 = middle
            double r = SPIN_DUST_RADIUS * (1 - f);
            double a = i * 2.399 + sk * 0.01 + 1.5 * f * f;
            if (r < 4) continue;  // swallowed by the ring
            char c = r > SPIN_DUST_RADIUS * 0.6 ? '.' : r > SPIN_DUST_RADIUS * 0.3 ? ':' : '*';
            grid.put(static_cast<int>(std::lround(cx + 2 * r * std::cos(a))),
                     static_cast<int>(std::lround(cy + r * std::sin(a))), asciiCell(c),
                     colorCode(SPIN_DUST_COLOR));
        }
    }
    auto drawEnemy = [&](const Enemy& e) {
        const Design& d = enemyLook(e);
        drawDesign(grid, d, {d.rows.begin(), d.rows.end()}, static_cast<int>(std::lround(e.x)),
                   static_cast<int>(std::lround(e.y)), e.flash > 0 || e.dying > 0, g.time, all);
    };
    auto drawShell = [&](const HeavyShell& sh) {
        grid.beginSprite();
        for (int ry = 0; ry < static_cast<int>(HEAVY_SHELL.size()); ++ry)
            for (int rx = 0; HEAVY_SHELL[ry][rx]; ++rx) {
                char c = HEAVY_SHELL[ry][rx];
                if (c == ' ') continue;
                char color = sh.flash > 0 ? 'w' : c == '@' ? 'y' : HEAVY_SHELL_COLOR;
                grid.put(static_cast<int>(std::lround(sh.x)) + rx, static_cast<int>(std::lround(sh.y)) + ry,
                         asciiCell(c), colorCode(color));
            }
        grid.endSprite();
    };
    // Spider legs: behind everything (only on empty space), not part of the
    // boss: shots go through them.
    grid.beginSprite();
    for (const SwarmCell& c : spiderLegCells(g))
        if (c.x >= 0 && c.x < WIDTH && c.y >= 0 && c.y < HEIGHT && grid.chars[c.y * WIDTH + c.x] == BACKGROUND)
            grid.put(c.x, c.y, asciiCell(c.c), colorCode(c.color));
    grid.endSprite();
    // Heavy shells coming out of a hangar are behind the boss until they're out.
    for (const HeavyShell& sh : g.heavyShells)
        if (sh.emerging) drawShell(sh);
    if (b.active) {
        bool white = b.flash > 0 || (b.phaseFlash > 0 && b.phaseFlash % 4 < 2) || (b.dying > 0 && (b.dying / 3) % 2);
        if (!b.bodyCells.empty()) {
            // A snake: its cells along the path it took.
            const Design& d = bossLook(b);
            int segment = -1;
            for (const BodyCell& c : b.bodyCells) {
                if (c.rx / SNAKE_SEGMENT != segment) segment = c.rx / SNAKE_SEGMENT, grid.beginSprite();
                char color = colorFor(d, c.c);
                char ch = animateDamage(c.c, c.rx, c.ry, g.time, color);
                grid.put(c.x, c.y, asciiCell(ch), colorCode(white ? flashColor(d) : color));
            }
            grid.endSprite();
        } else {
            drawDesign(grid, bossLook(b), bossRows(g), static_cast<int>(std::lround(b.x)),
                       static_cast<int>(std::lround(b.y)), white, g.time,
                       [&](int rx, int ry) { return bossCellVisible(b, rx, ry); });
        }
        // Tentacles, flashing white on their own when hit.
        grid.beginSprite();
        for (const TentacleCell& c : b.tentacleCells)
            grid.put(c.x, c.y, asciiCell(c.c),
                     colorCode(white || b.tentacleFlash[c.tentacle] > 0 ? flashColor(bossLook(b)) : bossLook(b).body));
        grid.endSprite();
        // Swarm entrance: its cells flying in as dots.
        for (const SwarmCell& c : swarmCells(g)) grid.put(c.x, c.y, asciiCell(c.c), colorCode(c.color));
        // Grow entrance: a point of light in the middle, before it grows.
        if (b.entering > 0 && b.type->entrance == Entrance::Grow && b.entranceP < 0.6) {
            const Design& d = bossLook(b);
            int w = 0;
            for (const char* r : d.rows) w = std::max(w, static_cast<int>(std::strlen(r)));
            grid.put(static_cast<int>(std::lround(b.x + (w - 1) / 2.0)),
                     static_cast<int>(std::lround(b.y + (d.rows.size() - 1) / 2.0)), asciiCell('*'),
                     colorCode((g.time / 3) % 2 ? 'w' : 'y'));
        }
    }
    for (const Enemy& e : g.enemies) drawEnemy(e);
    for (const HeavyShell& sh : g.heavyShells)
        if (!sh.emerging) drawShell(sh);
    for (const EnemyShot& s : g.enemyShots)
        grid.put(static_cast<int>(std::lround(s.x)), static_cast<int>(std::lround(s.y)), asciiCell(ENEMY_SHOT),
                 colorCode(ENEMY_SHOT_COLOR));
    for (const Blast& bl : g.blasts) {
        const ExplosionFrame& f = EXPLOSION[bl.time / EXPLOSION_FRAME_EVERY];
        drawCentered(grid, f.shape, bl.x, bl.y, f.color);
    }
}

// Top row: the boss's name and health bar, a warning while it comes in,
// or a message after it blew up.
static void drawBossBar(Grid& grid, const Game& g) {
    const Boss& b = g.boss;
    auto centered = [&](const std::string& s, char color) {
        grid.text((WIDTH - static_cast<int>(s.size())) / 2, 0, s, color);
    };
    if (g.part == StagePart::Clear) {
        centered(!g.test && g.stage + 1 == static_cast<int>(g.stages.size())
                     ? "ALL BOSSES BEATEN!  ROUND " + std::to_string(g.round + 1) + " NEXT"
                     : "BOSS DEFEATED!",
                 'y');
        return;
    }
    if (!b.active || b.dying > 0) return;
    if (b.entering > 0) {
        bool blink = (g.time / 8) % 2 == 0;
        std::string text = b.type->isFinal ? "FINAL BOSS APPROACHING" : "WARNING: BOSS APPROACHING";
        centered((blink ? "!!  " : "    ") + text + (blink ? "  !!" : "    "), b.type->isFinal ? 'r' : 'y');
        return;
    }
    // Centered, so it fits between the progress bar and the powerup timers.
    constexpr int BAR = 30;
    int filled = (b.hp * BAR + b.type->hp - 1) / b.type->hp;
    int left = (WIDTH - BAR - 2) / 2;
    grid.text(left, 0, "[", 'w');
    grid.text(left + 1, 0, std::string(filled, '#'), b.type->isFinal ? 'r' : 'o');
    grid.text(left + 1 + BAR, 0, "]", 'w');
}

// Top left: the round's progress. A dot for each boss and an O for each
// final boss still to come; beaten ones become medals (see PROGRESS_*).
// The next one blinks.
static void drawProgress(Grid& grid, const Game& g) {
    int x = 0;
    for (int i = 0; i < static_cast<int>(g.stages.size()); ++i) {
        const BossType* t = g.stages[i];
        bool beaten = i < g.stage || (i == g.stage && g.part == StagePart::Clear);
        bool next = i == g.stage && !beaten;
        const ProgressMark& m = t->isFinal ? (beaten ? PROGRESS_FINAL_MEDAL : PROGRESS_FINAL)
                                           : (beaten ? PROGRESS_BOSS_MEDAL : PROGRESS_BOSS);
        // Medals get the color of their group: the first final boss and the
        // bosses before it, then the next ones, ...
        int group = std::min<int>(i / (BOSSES_PER_FINAL + 1), std::size(PROGRESS_MEDAL_COLORS) - 1);
        char color = beaten ? PROGRESS_MEDAL_COLORS[group] : next && (g.time / 8) % 2 ? 'w' : 'k';
        for (int k = 0; m.text[k]; ++k) {
            char c = m.text[k];
            if (c != ' ') grid.put(x + k, 0, asciiCell(c), colorCode(beaten && c == m.center ? m.centerColor : color));
        }
        x += static_cast<int>(std::strlen(m.text));
        if (t->isFinal) ++x;  // a gap after each group
    }
}

// The game: rocks, bullets, ship, explosion, powerup timers, game over box.
static void drawGame(const Game& g) {
    Grid grid;
    // Later layers cover earlier ones: rocks, fragments, powerups, bullets, ship.
    for (const Rock& r : g.rocks) {
        if (!r.alive) continue;
        grid.beginSprite();
        if (r.breaking > 0) {
            // Breaking animation, centered on the huge asteroid.
            const ExplosionFrame& f = HUGE_BREAK[(r.breaking - 1) / HUGE_BREAK_FRAME_EVERY];
            int fw = static_cast<int>(std::string(f.shape[0]).size());
            int fx = r.x - (fw - r.w) / 2;
            for (int ry = 0; ry < static_cast<int>(f.shape.size()); ++ry)
                for (int rx = 0; f.shape[ry][rx]; ++rx)
                    if (f.shape[ry][rx] != ' ')
                        grid.put(wrap(fx + rx, WIDTH), r.y + ry, asciiCell(f.shape[ry][rx]),
                                 colorCode(f.color));
            grid.endSprite();
            continue;
        }
        bool white = r.flash > 0 || r.dying > 0;
        // Damaged: the cracked look for how many hits it has taken.
        const std::vector<const char*>* shape = &r.type->shape;
        int stages = static_cast<int>(r.type->cracked.size());
        int lost = r.type->hp - r.hp;
        if (stages > 0 && lost > 0) {
            int stage = std::min(stages, (lost * stages + r.type->hp - 1) / r.type->hp);
            shape = &r.type->cracked[stage - 1];
        }
        for (int ry = 0; ry < r.h; ++ry) {
            for (int rx = 0; rx < r.w; ++rx) {
                char c = (*shape)[ry][rx];
                if (c == ' ') continue;  // transparent
                bool crack = c != r.type->shape[ry][rx];
                char color = white ? 'w' : crack ? CRACK_COLOR : ROCK_COLOR;
                grid.put(wrap(r.x + rx, WIDTH), r.y + ry, asciiCell(c), colorCode(color));
            }
        }
        grid.endSprite();
    }
    for (const Fragment& f : g.fragments)
        grid.put(f.x, f.y, asciiCell(f.shape), colorCode(f.dying > 0 ? 'w' : ROCK_COLOR));
    drawEnemies(grid, g);
    const BoxShape& box = powerupBox();
    // Trails (powerups, small ships with engines): dust that thins out (':' then '.') and dissolves
    // speck by speck, only on empty space.
    for (const Dust& d : g.dust) {
        int x = static_cast<int>(std::lround(d.x)), y = static_cast<int>(std::lround(d.y));
        if (x < 0 || x >= WIDTH || y < 0 || y >= HEIGHT || grid.chars[y * WIDTH + x] != BACKGROUND) continue;
        double f = d.age / static_cast<double>(d.life);
        if (f > 0.6 && (damageHash(x, y, d.age / 4) % 100) < (f - 0.6) * 200) continue;  // dissolving
        grid.put(x, y, asciiCell(f < 0.3 ? ':' : '.'), colorCode(POWERUP_DUST_COLOR));
    }
    for (const Powerup& p : g.powerups) {
        // Double flash, then a pause (each box on its own beat).
        int beat = (g.time + p.x * 7) % POWERUP_BLINK_CYCLE;
        bool white = beat < POWERUP_FLASH || (beat >= POWERUP_FLASH_GAP && beat < POWERUP_FLASH_GAP + POWERUP_FLASH);
        grid.beginSprite();
        for (int by = 0; by < box.h; ++by)
            for (int bx = 0; bx < static_cast<int>(box.cells[by].size()); ++bx) {
                const std::string& c = box.cells[by][bx];
                if (c == " ") continue;  // transparent
                const char* cell = c == "*" ? asciiCell(p.type->glyph) : c.c_str();
                grid.put(wrap(p.x - box.letterX + bx, WIDTH), p.y - box.letterY + by, cell,
                         colorCode(white ? 'w' : p.type->color));
            }
        grid.endSprite();
    }
    for (const PickupEffect& e : g.pickups)
        drawCentered(grid, PICKUP_BURST[e.time / PICKUP_FRAME_EVERY], e.x, e.y, e.type->color,
                     e.type->glyph);
    // Effects around the ship for the active powerups (blinking near the end).
    if (g.explodeTime < 0) {
        for (const PowerupType& t : POWERUP_TYPES) {
            int left = powerLeft(g, t.power);
            if (left <= 0 || t.aura.empty()) continue;
            if (left < POWERUP_WARN && (left / AURA_FRAME_EVERY) % 2 == 0) continue;
            const auto& frame = t.aura[(g.time / AURA_FRAME_EVERY) % t.aura.size()];
            // Center of the frame on the center of the ship.
            drawCentered(grid, frame, g.px + SHIP_W / 2, g.py + SHIP_H / 2, t.color);
        }
    }
    for (const Bullet& b : g.bullets)
        grid.put(b.x, b.y, asciiCell(b.glyph), colorCode(b.color));

    // Near the left/right edge the ship is split: the part that sticks out
    // appears on the other side. Once it crashes it's gone.
    if (g.explodeTime < 0) {
        grid.beginSprite();
        for (int sy = 0; sy < SHIP_H; ++sy)
            for (int sx = 0; sx < SHIP_W; ++sx) {
                if (shipCells()[sy][sx] == " ") continue;  // transparent
                grid.put(wrap(g.px + sx, WIDTH), g.py + sy, shipCells()[sy][sx].c_str(),
                         colorCode(SHIP_COLORS[sy][sx]));
            }
        grid.endSprite();
    }

    // Explosion, centered on where the ship was.
    int frameIndex = g.explodeTime / EXPLOSION_FRAME_EVERY;
    if (g.explodeTime >= 0 && frameIndex < static_cast<int>(EXPLOSION.size())) {
        const ExplosionFrame& f = EXPLOSION[frameIndex];
        int h = static_cast<int>(f.shape.size());
        int w = static_cast<int>(std::string(f.shape[0]).size());
        int top = g.py + SHIP_H / 2 - h / 2;
        int left = g.px + SHIP_W / 2 - w / 2;
        grid.beginSprite();
        for (int ey = 0; ey < h; ++ey)
            for (int ex = 0; ex < w; ++ex) {
                char c = f.shape[ey][ex];
                if (c == ' ') continue;
                grid.put(wrap(left + ex, WIDTH), top + ey, asciiCell(c), colorCode(f.color));
            }
        grid.endSprite();
    }

    // The sky: on the empty space left (not inside sprites).
    drawClouds(grid, g.cloudLevel, g.cloudDrift);

    // Screen shake (stomps, a boss's new phase, a boss blowing up): the
    // field jolts a cell sideways. The top row and boxes stay put.
    if (int shake = g.paused ? 0 : screenShake(g)) {
        Grid shaken;
        for (int y = 0; y < HEIGHT; ++y)
            for (int x = 0; x < WIDTH; ++x)
                shaken.put(x + shake, y, grid.chars[y * WIDTH + x], grid.colors[y * WIDTH + x]);
        grid = shaken;
    }

    // Lightning: the whole field white, everything on it in black.
    if (!g.paused && !g.over && lightningFlash(g))
        std::fill(grid.colors.begin(), grid.colors.end(), colorCode('L'));

    drawBossBar(grid, g);
    if (!g.test) drawProgress(grid, g);

    // Active powerups with the time left, in the top right corner.
    int hudRow = 0;
    for (const PowerupType& t : POWERUP_TYPES) {
        int left = powerLeft(g, t.power);
        if (left <= 0) continue;
        char text[32];
        std::snprintf(text, sizeof text, "%s %4.1fs", t.name,
                      left * std::chrono::duration<double>(TICK).count());
        grid.text(WIDTH - static_cast<int>(std::strlen(text)), hudRow++, text, t.color);
    }

    // Game over: a box in the middle, asking for a name on a new high score.
    if (g.over) {
        // The frozen game in gray behind the box, like the pause.
        std::fill(grid.colors.begin(), grid.colors.end(), colorCode('k'));
        std::vector<BoxLine> lines = {{"GAME OVER", 'w'},
                                      {"Score: " + std::to_string(g.score), 'w'},
                                      {"", 'w'}};
        if (g.test) {
            lines.erase(lines.begin() + 1);  // no score in the boss test
            addMenuLines(lines, TEST_OVER_ITEMS, GAME_OVER_COUNT, g.overSelected);
        } else if (g.enteringName) {
            std::string shown = g.name + std::string(NAME_LEN - g.name.size(), '_');
            lines.push_back({"NEW HIGH SCORE!", 'y'});
            lines.push_back({"Your name: " + shown, 'y'});
            lines.push_back({"", 'w'});
            // SAVE stays gray until all the letters are typed.
            bool complete = static_cast<int>(g.name.size()) == NAME_LEN;
            addMenuLines(lines, NAME_ITEMS, NAME_COUNT, g.nameSelected,
                         "Arrows, Enter = select", complete ? -1 : 0);
        } else {
            if (g.saved) lines.push_back({"Saved as " + g.name, 'y'});
            addMenuLines(lines, GAME_OVER_ITEMS, GAME_OVER_COUNT, g.overSelected);
        }
        drawBox(grid, lines);
    }

    // Paused: the frozen game in gray behind a box.
    if (g.paused) {
        std::fill(grid.colors.begin(), grid.colors.end(), colorCode('k'));
        std::vector<BoxLine> lines = {{"PAUSED", 'y'}, {"", 'w'}, {"P = resume", 'w'}};
        if (g.test) lines.push_back({"B = boss select", 'w'});
        if (CAN_QUIT) lines.push_back({"Q = quit", 'k'});
        drawBox(grid, lines);
    }

    present(grid, g.test ? "BOSS TEST" : "");
}

// Main menu: three options, the selected one marked with an arrow.
void newMenuSky(App& app) {
    app.menuSky = randInt(MENU_CLOUDS_MIN, static_cast<int>(std::size(CLOUD_STAGES)) - 1);
}

static void drawMenu(const App& app) {
    int selected = app.menuSelected;
    Grid grid;
    std::vector<BoxLine> lines = {{"S T E R N E N S T U R M", 'c'}, {"", 'w'}};
    addMenuLines(lines, MENU_ITEMS, MENU_COUNT, selected);
    drawBox(grid, lines);

    // The ship, waiting below the menu.
    grid.beginSprite();
    for (int sy = 0; sy < SHIP_H; ++sy)
        for (int sx = 0; sx < SHIP_W; ++sx)
            if (shipCells()[sy][sx] != " ")
                grid.put((WIDTH - SHIP_W) / 2 + sx, HEIGHT - SHIP_H - 2 + sy,
                         shipCells()[sy][sx].c_str(), colorCode(SHIP_COLORS[sy][sx]));
    grid.endSprite();
    // The version, small in the bottom-right corner.
    std::string version = gameVersion();
    grid.text(WIDTH - 1 - static_cast<int>(version.size()), HEIGHT - 1, version, 'k');
    drawClouds(grid, app.menuSky, app.menuDrift);
    present(grid, "");
}

// High scores screen.
static void drawScores(const App& app) {
    const std::vector<ScoreEntry>& scores = app.scores;
    Grid grid;
    std::vector<BoxLine> lines = {{"HIGH SCORES", 'c'}, {"", 'w'}};
    if (scores.empty()) lines.push_back({"no scores yet", 'k'});
    for (size_t k = 0; k < scores.size(); ++k) {
        char text[64];
        std::snprintf(text, sizeof text, "%zu.  %-3s  %6d", k + 1, scores[k].name.c_str(),
                      scores[k].score);
        lines.push_back({text, k == 0 ? 'y' : 'w'});
    }
    lines.push_back({"", 'w'});
    lines.push_back({"Enter = back", 'k'});
    drawBox(grid, lines);
    drawClouds(grid, app.menuSky, app.menuDrift);
    present(grid, "");
}

// Boss test: every boss and final boss, then whether to fight the wave first.
static int bossCount() { return static_cast<int>(BOSS_TYPES.size() + FINAL_TYPES.size()); }
static const char* bossName(int i) {
    int regular = static_cast<int>(BOSS_TYPES.size());
    return i < regular ? BOSSES[BOSS_TYPES[i].design].name : SUPER_BOSSES[FINAL_TYPES[i - regular].design].name;
}

// The lines of the boss selection, top to bottom: the bosses (0, 1, ...),
// then the options. The asteroid option only shows with "boss only" (with
// the wave, rocks always fall).
constexpr int ITEM_START = -1, ITEM_ROCKS = -2, ITEM_EXIT = -3;
static std::vector<int> bossSelectItems(const App& app) {
    std::vector<int> items;
    for (int i = 0; i < bossCount(); ++i) items.push_back(i);
    items.push_back(ITEM_START);
    if (app.bossOnly) items.push_back(ITEM_ROCKS);
    if (CAN_QUIT) items.push_back(ITEM_EXIT);
    return items;
}

static void drawBossSelect(const App& app) {
    Grid grid;
    std::vector<BoxLine> lines = {{"BOSS TEST", 'c'}, {"", 'w'}};
    int regular = static_cast<int>(BOSS_TYPES.size());
    std::vector<int> items = bossSelectItems(app);
    for (int k = 0; k < static_cast<int>(items.size()); ++k) {
        int i = items[k];
        std::string item = i >= 0 ? std::string(bossName(i)) + (i >= regular ? "  (final)" : "")
                         : i == ITEM_START ? std::string("Start: ") + (app.bossOnly ? "BOSS ONLY" : "WAVE + BOSS")
                         : i == ITEM_ROCKS ? std::string("Asteroids: ") + (app.rocks ? "ON" : "OFF")
                                           : "EXIT";
        item.resize(26, ' ');
        if (i == ITEM_START) lines.push_back({"", 'w'});
        bool sel = k == app.bossSelected;
        bool option = i == ITEM_START || i == ITEM_ROCKS;
        lines.push_back({(sel ? "> " : "  ") + item, sel ? 'y' : option ? 'c' : 'w'});
    }
    lines.push_back({"", 'w'});
    lines.push_back({"W/S, Enter = fight / change", 'k'});
    drawBox(grid, lines);
    present(grid, "");
}

static void startTest(App& app) {
    startGame(app.game, app.input);
    startTestStage(app.game, bossSelectItems(app)[app.bossSelected], app.bossOnly, app.rocks);
    app.screen = Screen::Playing;
}

static void bossSelectKey(App& app, const Key& k, bool press) {
    std::vector<int> items = bossSelectItems(app);
    if (moveArrow(app.bossSelected, static_cast<int>(items.size()), k)) return;
    if (!press) return;
    int item = items[app.bossSelected];
    bool enter = k.code == KEY_ENTER || k.code == ' ';
    bool toggle = enter || k.code == 'a' || k.code == 'd';
    if (k.code == 'q' && CAN_QUIT) app.quit = true;
    else if (item >= 0 && enter) startTest(app);
    else if (item == ITEM_START && toggle) app.bossOnly = !app.bossOnly;  // the arrow stays on this line
    else if (item == ITEM_ROCKS && toggle) app.rocks = !app.rocks;
    else if (item == ITEM_EXIT && enter) app.quit = true;
}

static void menuKey(App& app, const Key& k, bool press) {
    if (moveArrow(app.menuSelected, MENU_COUNT, k)) return;
    if (press && k.code == 'q' && CAN_QUIT)
        app.quit = true;
    else if (press && k.code == KEY_ENTER) {
        if (app.menuSelected == 0) {
            startGame(app.game, app.input);
            app.game.cloudLevel = app.menuSky;  // the menu's sky clears away
            app.game.cloudDrift = app.menuDrift;
            app.screen = Screen::Playing;
        } else if (app.menuSelected == 1) {
            app.scores = loadScores();
            app.screen = Screen::Scores;
        } else if (CAN_QUIT) {
            app.quit = true;
        }
    }
}

static void scoresKey(App& app, const Key& k, bool press) {
    if (press && (k.code == KEY_ENTER || k.code == KEY_ESC || k.code == 'q' ||
                  k.code == KEY_BACKSPACE))
        app.screen = Screen::Menu;
}

// Typing a name for a new high score. Letters type (so W/S can't move the
// arrow here: only the arrow keys do). Esc is a shortcut for SKIP.
static void nameKey(App& app, const Key& k, bool press) {
    Game& g = app.game;
    if (moveArrow(g.nameSelected, NAME_COUNT, k, false)) return;
    if (!press) return;
    bool save = k.code == KEY_ENTER && g.nameSelected == 0;
    bool skip = (k.code == KEY_ENTER && g.nameSelected == 1) || k.code == KEY_ESC;
    if (k.code >= 0 && k.code < 128 && std::isalnum(k.code) &&
        static_cast<int>(g.name.size()) < NAME_LEN) {
        g.name += static_cast<char>(std::toupper(k.code));
    } else if (k.code == KEY_BACKSPACE && !g.name.empty()) {
        g.name.pop_back();
    } else if (save && static_cast<int>(g.name.size()) == NAME_LEN) {
        addScore(app.scores, g.name, g.score);
        g.enteringName = false;
        g.saved = true;
    } else if (skip) {
        g.enteringName = false;
    }
}

// Game over menu: arrow + Enter, or the shortcut keys R / M / Q.
static void gameOverKey(App& app, const Key& k, bool press) {
    if (moveArrow(app.game.overSelected, GAME_OVER_COUNT, k)) return;
    if (!press) return;
    int choice = -1;
    if (k.code == KEY_ENTER) choice = app.game.overSelected;
    else if (k.code == 'r') choice = 0;
    else if (k.code == 'm' || k.code == 'b') choice = 1;
    else if (k.code == 'q' && CAN_QUIT) choice = 2;
    bool test = app.game.test;
    if (choice == 0 && test) startTest(app);  // same boss again
    else if (choice == 0) {
        double level = app.game.cloudLevel, drift = app.game.cloudDrift;
        startGame(app.game, app.input);
        app.game.cloudLevel = level;  // the sky clears away
        app.game.cloudDrift = drift;
    } else if (choice == 1 && test) app.screen = Screen::BossSelect;
    else if (choice == 1) {
        newMenuSky(app);
        app.menuDrift = app.game.cloudDrift;
        app.screen = Screen::Menu;
    }
    else if (choice == 2 && CAN_QUIT) app.quit = true;
}

static void playingKey(App& app, const Key& k, bool press, Clock::time_point now) {
    Game& g = app.game;
    if (g.over && g.enteringName) nameKey(app, k, press);
    else if (g.over) gameOverKey(app, k, press);
    else if (press && k.code == 'q' && CAN_QUIT) app.quit = true;
    else if (press && k.code == 'b' && g.paused && g.test) app.screen = Screen::BossSelect;
    else if (press && k.code == 'p') {
        g.paused = !g.paused;
        // Keys held through the pause shouldn't start a drift when let go.
        if (!g.paused)
            for (int c : {'a', 'd'})
                if (app.input.held[c]) app.input.usedUp[c] = true;
    } else if (!g.paused) playerKey(g, k, press, now);
}

// Handle one key event from the terminal.
void handleKey(App& app, Key k, Clock::time_point now) {
    k = normalizeKey(app.input, k);
    if (k.event == KeyEvent::FocusLost) {
        app.input.clear();
        if (isFlying(app)) app.game.paused = true;  // left the window: pause (P resumes)
        return;
    }
    bool down = k.event != KeyEvent::Release;
    bool press = k.event == KeyEvent::Press;
    if (down && k.ctrl && k.code == 'c') {
        if (CAN_QUIT) app.quit = true;
        return;
    }

    // Track which keys are held (used for movement while playing).
    if (g_kittyKeys && k.code >= 0 && k.code < 128) {
        if (app.screen == Screen::Playing && !app.game.paused) trackDrift(app.game, app.input, k);
        app.input.held[k.code] = down;
    }
    if (!down) return;

    switch (app.screen) {
        case Screen::Menu: menuKey(app, k, press); break;
        case Screen::Scores: scoresKey(app, k, press); break;
        case Screen::Playing: playingKey(app, k, press, now); break;
        case Screen::BossSelect: bossSelectKey(app, k, press); break;
    }
}

bool isFlying(const App& app) {
    return app.screen == Screen::Playing && !app.game.over && !app.game.paused;
}

// Checked continuously: with autofire, holding Space keeps firing.
void holdActions(App& app, Clock::time_point now) {
    Game& g = app.game;
    if (isFlying(app) && g.explodeTime < 0 && g_kittyKeys && powerLeft(g, Power::Autofire) > 0 &&
        app.input.isHeld(' '))
        tryShoot(g, now);
}

// One update tick (every TICK).
void tick(App& app) {
    if (app.screen == Screen::Menu || app.screen == Screen::Scores) app.menuDrift += cloudSpeed(app.menuSky);
    // A terminal too small to show the field pauses the game.
    if (isFlying(app) && !terminalIsBigEnough()) app.game.paused = true;
    if (!isFlying(app)) return;
    updateGame(app.game, app.input);
    if (app.game.test && app.game.testDone) app.screen = Screen::BossSelect;  // beaten: pick the next
    if (app.game.over) app.game.enteringName = !app.game.test && isHighScore(app.scores, app.game.score);
}

void drawApp(const App& app) {
    switch (app.screen) {
        case Screen::Menu: drawMenu(app); break;
        case Screen::Scores: drawScores(app); break;
        case Screen::Playing: drawGame(app.game); break;
        case Screen::BossSelect: drawBossSelect(app); break;
    }
}
