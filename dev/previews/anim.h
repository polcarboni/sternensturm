// Animated boss previews: entrance animation, then movement patterns, with
// the boss launching its small ships and firing from its guns. A player ship
// drifts along the bottom for scale (the Watcher's eye follows it).
// The bosses are in the game now (src/enemies.cpp); this is the showcase.
#pragma once
#include <algorithm>
#include <chrono>
#include <cmath>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

#include "designs.h"

namespace anim {

constexpr int FW = 78, FH = 24;  // the field (needs an 80x28 terminal)
constexpr int TICK_MS = 30;      // same update rate as the game
constexpr double PI = 3.14159265358979;

// ---------------------------------------------------------------------------
// What a show is made of
// ---------------------------------------------------------------------------

enum class Entrance {
    Descend,     // comes down from above the top edge
    SlideLeft,   // comes in from the left side, in bursts
    SlideRight,  // comes in slowly from the right side
    Dissolve,    // fades in cell by cell; eyes open at the end
    Swarm,       // dots fly in from everywhere and form the boss
    Stomp,       // comes down in heavy steps, shaking the screen
    Swoop,       // swings in along a curve from the top-left corner
    Crawl,       // crawls in from the left, segment by segment (with Pattern::Snake)
    Grow,        // a point of light grows into the boss, from the middle out
};

enum class Pattern {
    Sweep,     // side to side across the top, gently bobbing; lights blink
    Scuttle,   // sideways in bursts with pauses, sometimes lunges down
    Teleport,  // hovers, fades out, fades in somewhere else; eye follows you
    Drift,     // barely moves; ships come out of its hangars (o)
    Figure8,   // weaves in a figure 8
    Stomper,   // nearly still, stomps forward now and then
    Glide,     // wide glides, with dives toward the player
    Snake,     // the body follows the head across the screen, turning down at the sides
    Spin,      // a spinning ring that pulls the player toward it (gravity)
};

enum class MinionMove { Straight, Zigzag, Homing, Orbit };  // Orbit: circle the boss, then home in

struct Phase {
    const Design* look;
    Pattern pattern;
    double speed;     // pattern speed (1 = normal)
    int launchEvery;  // ticks between small ships (0 = none)
    int shootEvery;   // ticks between volleys from its guns (0 = none)
    const char* text;
};


// ---------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------

struct Canvas {
    char ch[FH][FW];
    char col[FH][FW];
    int shake = 0;  // sideways offset of the whole field (screen shake)

    void clear() {
        std::memset(ch, ' ', sizeof ch);
        std::memset(col, 'k', sizeof col);
        shake = 0;
    }
    void put(int x, int y, char c, char color) {
        x += shake;
        if (x < 0 || x >= FW || y < 0 || y >= FH) return;
        ch[y][x] = c;
        col[y][x] = color;
    }
};

using Rows = std::vector<std::string>;

inline Rows rowsOf(const Design& d) { return Rows(d.rows.begin(), d.rows.end()); }
inline int widthOf(const Rows& r) {
    size_t w = 0;
    for (const auto& s : r) w = std::max(w, s.size());
    return static_cast<int>(w);
}

// Same number for the same cell every time (for dissolves and swarms).
inline double cellHash(int a, int b, int salt = 0) {
    unsigned h = static_cast<unsigned>(a) * 73856093u ^ static_cast<unsigned>(b) * 19349663u ^
                 static_cast<unsigned>(salt) * 83492791u;
    h ^= h >> 13; h *= 0x5bd1e995; h ^= h >> 15;
    return (h % 10000) / 10000.0;
}

// The same character seen in a mirror (for things that turn around).
inline char mirrorChar(char c) {
    switch (c) {
        case '/': return '\\'; case '\\': return '/';
        case '(': return ')'; case ')': return '(';
        case '<': return '>'; case '>': return '<';
        case '[': return ']'; case ']': return '[';
        default: return c;
    }
}

// An eye with a lid (optional): the lid's inside is lidRow, columns
// lidFrom..lidTo; the eye's inside is eyeRow, columns eyeFrom..eyeTo.
struct Eye {
    int lidRow = -1, lidFrom = 0, lidTo = 0;
    int eyeRow = 0, eyeFrom = 0, eyeTo = 0;
};

// Lid state: 0 = open, 1 = half shut (lid edge over the top), 2 = shut.
inline void setLid(Rows& rows, const Eye& e, int state) {
    if (e.lidRow < 0 || state == 0) return;
    auto fill = [&](int row, int from, int to, char c) {
        if (row < 0 || row >= static_cast<int>(rows.size())) return;
        for (int x = from; x <= to && x < static_cast<int>(rows[row].size()); ++x) rows[row][x] = c;
    };
    fill(e.lidRow, e.lidFrom, e.lidTo, state == 1 ? '-' : '=');
    if (state == 2) fill(e.eyeRow, e.eyeFrom, e.eyeTo, '-');
}

// Tentacles (optional), drawn as chains of segments instead of the design's
// rows from `row` down (those show them at rest, for the static previews).
// Each hangs from (anchor column, row) and is lengths[phase][i] long (0 = torn
// off). Segments: '|' straight down, '/' or '\\' when the next one is a cell
// to the left or right.
struct Tentacles {
    int row = -1;
    std::vector<int> anchors;
    std::vector<std::vector<int>> lengths;  // per phase
};

// How the tentacles move: a slow wave running down each one (each a bit out
// of step), plus `drag`: when the body moves sideways they trail the other
// way, most at the tips. Same formula as the resting pose in designs.h.
inline void drawTentacles(Canvas& cv, const Design& d, const Tentacles& tn, const std::vector<int>& lengths,
                          double bx, double by, double drag, double visible, bool white, int t) {
    int ix = static_cast<int>(std::lround(bx)), iy = static_cast<int>(std::lround(by));
    for (size_t i = 0; i < tn.anchors.size() && i < lengths.size(); ++i) {
        int L = lengths[i], prev = 0;
        for (int k = 1; k <= L; ++k) {
            double f = k / static_cast<double>(L);
            double x = 1.4 * std::sin(t * 0.05 + i * 1.3 - k * 0.45) * f + drag * std::pow(f, 1.5);
            int xi = std::clamp(static_cast<int>(std::lround(x)), prev - 1, prev + 1);  // stay connected
            char c = xi < prev ? '/' : xi > prev ? '\\' : '|';
            if (cellHash(static_cast<int>(i) * 31 + k, 5, 9) < visible)
                cv.put(ix + tn.anchors[i] + xi, iy + tn.row + k - 1, c, white ? 'w' : d.body);
            prev = xi;
        }
    }
}

struct Show {
    const char* title;
    Entrance entrance;
    const char* entranceText;
    std::vector<Phase> phases;           // intact, damaged, wrecked (the look changes with each)
    std::vector<const Design*> minions;  // launched in turn
    MinionMove minionMove;
    bool finalBoss = false;
    // A mouth (optional): when shut, the upper teeth sit on row `mouthRow`
    // (columns mouthFrom..mouthTo), right on top of the lower teeth. Around
    // each launch the upper teeth move up a row, leaving an empty line the
    // small ships come out of (in front of the boss).
    int mouthRow = -1, mouthFrom = 0, mouthTo = 0;
    Eye eye{};             // a lid that blinks (and shuts while teleporting)
    Tentacles tentacles{};  // hanging tentacles that wave and trail behind
};



// Draw rows at (x, y). Cells with cellHash >= visible are hidden (dissolve);
// `white` draws everything white (hit flash / phase change).
inline void drawRows(Canvas& cv, const Design& d, const Rows& rows, double x, double y,
                     double visible = 1.0, bool white = false, int t = 0) {
    int ix = static_cast<int>(std::lround(x)), iy = static_cast<int>(std::lround(y));
    for (int ry = 0; ry < static_cast<int>(rows.size()); ++ry)
        for (int rx = 0; rx < static_cast<int>(rows[ry].size()); ++rx) {
            char c = rows[ry][rx];
            if (c == ' ' || cellHash(rx, ry) >= visible) continue;
            char color = colorFor(d, c);
            c = animateDamage(c, rx, ry, t, color);  // exposed machinery moves
            cv.put(ix + rx, iy + ry, c, white ? 'w' : color);
        }
}

// Move the eye ('@' or "(@)") one cell toward the player, if there's room.
inline void lookAt(Rows& rows, int bossX, double playerX) {
    for (auto& r : rows) {
        size_t at = r.find('@');
        if (at == std::string::npos) continue;
        size_t a = at, b = at;  // the eye: "@" or "(@)"
        if (at > 0 && at + 1 < r.size() && r[at - 1] == '(' && r[at + 1] == ')') a = at - 1, b = at + 1;
        int dir = playerX + 1 < bossX + static_cast<int>(at) - 2 ? -1
                : playerX + 1 > bossX + static_cast<int>(at) + 2 ? 1 : 0;
        if (dir < 0 && a > 0 && r[a - 1] == ' ') { r.erase(a - 1, 1); r.insert(b, " "); }
        if (dir > 0 && b + 1 < r.size() && r[b + 1] == ' ') { r.erase(b + 1, 1); r.insert(a, " "); }
        return;
    }
}

// Eyes closed: '@' and 'O' become '-'.
inline void closeEyes(Rows& rows) {
    for (auto& r : rows)
        for (char& c : r)
            if (c == '@' || c == 'O') c = '-';
}


inline double easeOut(double p) { return 1 - (1 - p) * (1 - p); }
inline double lerp(double a, double b, double p) { return a + (b - a) * p; }

// ---------------------------------------------------------------------------
// Terminal
// ---------------------------------------------------------------------------

inline void restoreTerminal() { std::fputs("\x1b[0m\x1b[?25h\x1b[?1049l", stdout); std::fflush(stdout); }
inline void onSignal(int) { restoreTerminal(); std::_Exit(0); }

inline void present(const Canvas& cv, const std::string& top, const std::string& info) {
    std::string out = "\x1b[H\x1b[0m\x1b[1;97m" + top + "\x1b[K\n";
    out += "\x1b[0;90m+" + std::string(FW, '-') + "+\n";
    for (int y = 0; y < FH; ++y) {
        out += "\x1b[0;90m|";
        char last = 0;
        for (int x = 0; x < FW; ++x) {
            if (cv.col[y][x] != last) { out += "\x1b[0m"; out += colorCode(cv.col[y][x]); last = cv.col[y][x]; }
            out += cv.ch[y][x];
        }
        out += "\x1b[0;90m|\n";
    }
    out += "\x1b[0;90m+" + std::string(FW, '-') + "+\n";
    out += "\x1b[0;97m" + info + "\x1b[K\n\x1b[0;90mCtrl+C = quit\x1b[K";
    std::fputs(out.c_str(), stdout);
    std::fflush(stdout);
}

// ---------------------------------------------------------------------------
// Running a show
// ---------------------------------------------------------------------------

struct Minion { const Design* d; double x, y, baseX, vx; int age; double angle = PI / 2; };

// A snake-like boss: every column of the design follows the head's path.
struct Snake {
    struct Point { int x, y; bool left; };
    std::vector<Point> trail;  // where the head has been, newest last
    double acc = 0;            // part of a step still to take
    int dir = 1, vdir = 1;     // moving right / left, turning down / up
    int dropLeft = 0;          // rows still to go down (up) in a turn

    void start(int y) {
        trail.clear();
        for (int x = -60; x <= -1; ++x) trail.push_back({x, y, false});
    }
    // Move the head `speed` cells (on average) this tick. At a side it turns
    // down (or up) `turnRows` rows and comes back the other way.
    void move(double speed, int turnRows) {
        acc += speed;
        while (acc >= 1) {
            acc -= 1;
            Point p = trail.back();
            if (dropLeft > 0) {
                p.y += vdir;
                if (--dropLeft == 0) dir = -dir;
            } else {
                p.x += dir;
                if ((dir > 0 && p.x >= FW - 2) || (dir < 0 && p.x <= 1)) {
                    if (p.y + vdir * turnRows > FH - 10 || p.y + vdir * turnRows < 1) vdir = -vdir;
                    dropLeft = turnRows;
                }
            }
            p.left = dir < 0;
            trail.push_back(p);
        }
        if (trail.size() > 400) trail.erase(trail.begin(), trail.end() - 200);
    }
    // Where column `lag` (0 = the head) is.
    const Point& at(int lag) const { return trail[trail.size() - 1 - std::min<size_t>(lag, trail.size() - 1)]; }
};

// Draw a snake: column w-1-k of the design sits where the head was k steps
// ago, mirrored where it was moving left. The legs (first and last row)
// wiggle.
inline void drawSnake(Canvas& cv, const Design& d, Rows rows, const Snake& sn, bool white, int t) {
    if ((t / 4) % 2)
        for (size_t r : {size_t(0), rows.size() - 1})
            for (char& c : rows[r]) c = mirrorChar(c);
    int w = widthOf(rows);
    for (int k = 0; k < w; ++k) {
        const Snake::Point& p = sn.at(k);
        int col = w - 1 - k;
        for (int r = 0; r < static_cast<int>(rows.size()); ++r) {
            if (col >= static_cast<int>(rows[r].size())) continue;
            char c = rows[r][col];
            if (c == ' ') continue;
            if (p.left) c = mirrorChar(c);
            char color = colorFor(d, c);
            c = animateDamage(c, col, r, t, color);
            cv.put(p.x, p.y + r, c, white ? 'w' : color);
        }
    }
}
struct Shot { double x, y; };

inline void runShow(const Show& s) {
    const int entranceTicks = s.finalBoss ? 130 : 100;
    const int phaseTicks = s.finalBoss ? 260 : 200;
    const int total = entranceTicks + phaseTicks * static_cast<int>(s.phases.size()) + 20;

    Canvas cv;
    std::vector<Minion> minions;
    std::vector<Shot> shots;
    size_t nextMinion = 0, nextHangar = 0;
    double bx = 0, by = 0;              // boss top-left
    double blendX = 0, blendY = 0;      // where the boss was when a phase started
    std::vector<SmokePuff> smoke;       // from burning parts (heavily damaged)
    double prevBx = 0, vx = 0, drag = 0, dragV = 0;  // for the tentacles
    Snake snake;
    const bool isSnake = s.entrance == Entrance::Crawl;
    if (isSnake) snake.start(2);

    for (int t = 0; t < total; ++t) {
        cv.clear();
        double px = (FW - 3) / 2.0 + std::sin(t * 0.03) * (FW / 3.0);  // the player drifts
        const int py = FH - 3;

        const Phase& first = s.phases[0];
        const Design* look = first.look;
        Rows rows = rowsOf(*look);
        int w = widthOf(rows), h = static_cast<int>(rows.size());
        double hx = (FW - w) / 2.0, hy = 2;
        double visible = 1.0;
        bool white = false;
        std::string top, info;
        const Phase* ph = nullptr;
        int st = 0;  // ticks into the phase

        if (t < entranceTicks) {
            // ---- Entrance ----
            double p = t / static_cast<double>(entranceTicks - 1);
            bx = hx, by = hy;
            switch (s.entrance) {
                case Entrance::Descend: by = lerp(-h, hy, easeOut(p)); break;
                case Entrance::SlideLeft: {
                    double steps = std::floor(p * 8) + std::min(1.0, std::fmod(p * 8, 1.0) * 2);
                    bx = lerp(-w, hx, steps / 8);  // in bursts: move, pause, move...
                    break;
                }
                case Entrance::SlideRight: bx = lerp(FW, hx, easeOut(p)); break;
                case Entrance::Dissolve:
                    visible = p * 1.15;
                    if (s.eye.lidRow >= 0) setLid(rows, s.eye, p < 0.85 ? 2 : p < 0.93 ? 1 : 0);
                    else if (p < 0.85) closeEyes(rows);
                    break;
                case Entrance::Swarm: break;  // drawn below
                case Entrance::Stomp: {
                    int step = std::min(3, static_cast<int>(p * 4));          // 4 heavy steps
                    double within = std::fmod(p * 4, 1.0);
                    double from = lerp(-h, hy, step / 4.0), to = lerp(-h, hy, (step + 1) / 4.0);
                    by = lerp(from, to, std::min(1.0, within * 4));           // quick drop, then wait
                    if (within > 0.25 && within < 0.4) cv.shake = (t % 2) ? 1 : -1;  // landing
                    break;
                }
                case Entrance::Crawl: {
                    snake.move(0.5, h);
                    const Snake::Point& mid = snake.at(w / 2);
                    bx = mid.x - w / 2, by = mid.y;
                    break;
                }
                case Entrance::Grow: {
                    // Cells appear from the middle out (cells are tall: count
                    // sideways distance half).
                    double cx = (w - 1) / 2.0, cy = (h - 1) / 2.0, maxD = std::hypot(cx / 2, cy);
                    for (int ry = 0; ry < h; ++ry)
                        for (int rx = 0; rx < static_cast<int>(rows[ry].size()); ++rx)
                            if (std::hypot((rx - cx) / 2, ry - cy) > (p * 1.4 - 0.2) * maxD) rows[ry][rx] = ' ';
                    if (p < 0.6)  // the point of light
                        cv.put(static_cast<int>(std::lround(hx) + std::lround(cx)),
                               static_cast<int>(std::lround(hy) + std::lround(cy)), '*', (t / 3) % 2 ? 'w' : 'y');
                    break;
                }
                case Entrance::Swoop: {
                    double q = easeOut(p);  // curve: top-left -> low on the right -> home
                    double cx = FW * 0.85, cy = FH * 0.55;
                    bx = (1 - q) * (1 - q) * (-w) + 2 * (1 - q) * q * cx + q * q * hx;
                    by = (1 - q) * (1 - q) * (-h) + 2 * (1 - q) * q * cy + q * q * hy;
                    break;
                }
            }
            bool blink = (t / 8) % 2 == 0;
            top = s.finalBoss ? (blink ? "!!  FINAL BOSS: " : "    FINAL BOSS: ") + std::string(s.title)
                              : (blink ? "!!  WARNING: " : "    WARNING: ") + std::string(s.title) + " approaching";
            info = std::string("Entrance: ") + s.entranceText;
            if (s.entrance == Entrance::Swarm) {
                // Every cell flies in from its own spot on the edge of the field.
                for (int ry = 0; ry < h; ++ry)
                    for (int rx = 0; rx < static_cast<int>(rows[ry].size()); ++rx) {
                        char c = rows[ry][rx];
                        if (c == ' ') continue;
                        double arrive = 0.45 + 0.5 * cellHash(rx, ry, 7);
                        double q = std::min(1.0, p / arrive);
                        double edge = cellHash(rx, ry, 3) * 2 * (FW + FH);
                        double sx = edge < FW ? edge : edge < FW + FH ? FW : edge < 2 * FW + FH ? edge - FW - FH : -1;
                        double sy = edge < FW ? -1 : edge < FW + FH ? edge - FW : edge < 2 * FW + FH ? FH : edge - 2 * FW - FH;
                        double x = lerp(sx, hx + rx, easeOut(q)), y = lerp(sy, hy + ry, easeOut(q));
                        cv.put(static_cast<int>(std::lround(x)), static_cast<int>(std::lround(y)),
                               q < 1 ? '.' : c, q < 1 ? look->body : colorFor(*look, c));
                    }
            }
            blendX = bx, blendY = by;
        } else {
            // ---- Movement patterns, one phase after another ----
            int u = t - entranceTicks;
            int pi = std::min(static_cast<int>(s.phases.size()) - 1, u / phaseTicks);
            ph = &s.phases[pi];
            st = std::min(u - pi * phaseTicks, phaseTicks - 1);
            if (st == 0) blendX = bx, blendY = by;
            look = ph->look;
            rows = rowsOf(*look);
            w = widthOf(rows), h = static_cast<int>(rows.size());
            hx = (FW - w) / 2.0;
            double A = (FW - w) / 2.0 - 1;  // how far it can go sideways
            double k = ph->speed, sk = st * k;
            double x = hx, y = hy;
            switch (ph->pattern) {
                case Pattern::Sweep:
                    x = hx + A * std::sin(sk * 0.02);
                    y = hy + 0.6 * std::sin(sk * 0.07);
                    if ((st / 10) % 2)  // lights blink
                        for (auto& r : rows) std::replace(r.begin(), r.end(), 'o', '*');
                    break;
                case Pattern::Scuttle: {
                    double seg = sk / 50, q = std::floor(seg), f = seg - q;
                    x = hx + A * std::sin((q + std::min(1.0, f * 2)) * 1.1);  // burst, pause
                    if (static_cast<int>(q) % 4 == 3) y = hy + 5 * std::sin(PI * f);  // lunge
                    break;
                }
                case Pattern::Teleport: {
                    double period = 110, q = std::floor(sk / period), f = std::fmod(sk, period);
                    x = hx + A * 0.8 * std::sin(q * 2.4 + 1);
                    y = hy + 0.5 * std::sin(sk * 0.08);
                    if (f < 15 && q > 0) visible = f / 15 * 1.15;           // fading in
                    if (f > period - 15) visible = (period - f) / 15 * 1.15;  // fading out
                    break;
                }
                case Pattern::Drift:
                    x = hx + A * 0.5 * std::sin(sk * 0.008);
                    y = hy + 0.4 * std::sin(sk * 0.05);
                    break;
                case Pattern::Figure8:
                    x = hx + A * 0.9 * std::sin(sk * 0.025);
                    y = hy + 2 + 2 * std::sin(sk * 0.05);
                    break;
                case Pattern::Stomper: {
                    double period = 160, f = std::fmod(sk, period);
                    x = hx + 4 * std::sin(sk * 0.01);
                    double down = f < 100 ? 0 : f < 105 ? (f - 100) / 5 * 3 : f < 140 ? 3 : 3 * (1 - (f - 140) / 20);
                    y = hy + down;
                    if (f >= 105 && f < 112) cv.shake = (st % 2) ? 1 : -1;
                    break;
                }
                case Pattern::Glide: {
                    double period = 150, f = std::fmod(sk, period);
                    x = hx + A * std::sin(sk * 0.015);
                    if (f > 100) y = hy + 9 * std::sin(PI * (f - 100) / 50);  // dive
                    break;
                }
                case Pattern::Snake: {
                    snake.move(0.45 * k, h);
                    const Snake::Point& mid = snake.at(w / 2);
                    x = mid.x - w / 2.0, y = mid.y;
                    break;
                }
                case Pattern::Spin: {
                    x = hx + A * 0.3 * std::sin(sk * 0.006);
                    y = hy + 1 + 0.5 * std::sin(sk * 0.04);
                    if (static_cast<int>(sk / 5) % 2)  // the ring turns
                        for (auto& r : rows)
                            for (char& c : r) c = c == '-' ? '=' : c == '=' ? '-' : c;
                    // Gravity: dots stream into the middle...
                    double cx = x + w / 2.0, cy = y + h / 2.0;
                    for (int i = 0; i < 10; ++i) {
                        double a = i * 2 * PI / 10 + sk * 0.01;
                        double r = 16 * (1 - std::fmod(sk * 0.012 + i * 0.37, 1.0));
                        if (r > 4)
                            cv.put(static_cast<int>(std::lround(cx + 2 * r * std::cos(a))),
                                   static_cast<int>(std::lround(cy + r * std::sin(a))), '.', 'p');
                    }
                    // ...and the player's ship is pulled toward it.
                    px += (cx - 1.5 - px) * 0.3;
                    break;
                }
            }
            if (ph->pattern == Pattern::Teleport || s.eye.lidRow >= 0) lookAt(rows, static_cast<int>(x), px);
            // The eye blinks now and then, and is shut while fading out / in.
            if (s.eye.lidRow >= 0) {
                int m = st % 100, lid = m < 3 ? 1 : m < 9 ? 2 : m < 12 ? 1 : 0;
                if (visible < 1) lid = 2;
                else if (visible < 1.15 && ph->pattern == Pattern::Teleport) {
                    double f = std::fmod(sk, 110.0);
                    if (f < 22 || f > 110 - 22) lid = std::max(lid, 1);  // just before / after a jump
                }
                setLid(rows, s.eye, lid);
            }

            // The mouth opens around each launch: the upper teeth move up a
            // row, leaving an empty line (with a glowing throat).
            if (s.mouthRow > 0 && s.mouthRow < h && ph->launchEvery > 0) {
                int L = ph->launchEvery;
                int m = ((st - L / 2) % L + L) % L;
                if (std::min(m, L - m) <= 12) {  // within 12 ticks of a launch
                    std::string &up = rows[s.mouthRow - 1], &mid = rows[s.mouthRow];
                    for (int c = s.mouthFrom; c <= s.mouthTo && c < static_cast<int>(mid.size()); ++c) {
                        if (c < static_cast<int>(up.size())) up[c] = mid[c];
                        mid[c] = (c == (s.mouthFrom + s.mouthTo) / 2 && (st / 3) % 2) ? 'o' : ' ';
                    }
                }
            }

            // Ease from where the last phase left off (a snake just keeps going).
            double b = isSnake ? 1.0 : std::min(1.0, st / 20.0);
            bx = lerp(blendX, x, b), by = lerp(blendY, y, b);

            // A new phase starts with a white flash and a shake.
            if (pi > 0 && st < 12) {
                white = st % 4 < 2;
                cv.shake = (st % 2) ? 1 : -1;
            }

            // Small ships.
            if (ph->launchEvery > 0 && st % ph->launchEvery == ph->launchEvery / 2 && !s.minions.empty() &&
                visible >= 1) {
                const Design* m = s.minions[nextMinion++ % s.minions.size()];
                int mw = widthOf(rowsOf(*m));
                double mx = bx + w / 2.0 - mw / 2.0, my = by + h;
                if (s.mouthRow >= 0) {  // out of the mouth (drawn behind the jaws)
                    mx = bx + (s.mouthFrom + s.mouthTo) / 2.0 - mw / 2.0, my = by + s.mouthRow;
                } else if (ph->pattern == Pattern::Drift) {  // out of a hangar
                    std::vector<std::pair<int, int>> hangars;
                    for (int ry = 0; ry < h; ++ry)
                        for (int rx = 0; rx < static_cast<int>(rows[ry].size()); ++rx)
                            if (rows[ry][rx] == 'o') hangars.push_back({rx, ry});
                    if (!hangars.empty()) {
                        auto [hx2, hy2] = hangars[nextHangar++ % hangars.size()];
                        mx = bx + hx2 - mw / 2.0, my = by + hy2 + 1;
                    }
                }
                minions.push_back({m, mx, my, mx, 0, 0});
            }
            // Volleys from every gun.
            if (ph->shootEvery > 0 && st % ph->shootEvery == 0 && visible >= 1)
                for (int ry = 0; ry < h; ++ry)
                    for (int rx = 0; rx < static_cast<int>(rows[ry].size()); ++rx)
                        if (std::strchr("Vv!'", rows[ry][rx])) shots.push_back({bx + rx, by + ry + 1});

            // Health bar: as it drops, the boss looks more and more damaged.
            int hpTotal = phaseTicks * static_cast<int>(s.phases.size());
            int hp = std::max(0, 20 - 20 * u / hpTotal);
            top = std::string(s.title) + "   HP [" + std::string(hp, '#') + std::string(20 - hp, ' ') +
                  "]   phase " + std::to_string(pi + 1) + " of " + std::to_string(s.phases.size());
            info = ph->text;
        }

        // Small ships and shots move.
        double bossCX = bx + widthOf(rowsOf(*look)) / 2.0, bossCY = by + look->rows.size() / 2.0;
        for (Minion& m : minions) {
            ++m.age;
            if (s.minionMove == MinionMove::Orbit && m.age < 120) {
                // Circle the boss a couple of times...
                m.angle += 0.07;
                double rx = widthOf(rowsOf(*look)) / 2.0 + 4, ry = look->rows.size() / 2.0 + 2;
                m.x = bossCX + rx * std::cos(m.angle) - widthOf(rowsOf(*m.d)) / 2.0;
                m.y = bossCY + ry * std::sin(m.angle);
                continue;
            }
            // ...then break away toward the player.
            if (s.minionMove == MinionMove::Orbit) {
                m.vx = std::clamp(m.vx + (px - m.x > 0 ? 0.03 : -0.03), -0.5, 0.5);
                m.x += m.vx;
                m.y += 0.3;
                continue;
            }
            m.y += 0.2;
            if (s.minionMove == MinionMove::Zigzag) m.x = m.baseX + 6 * std::sin(m.age * 0.08);
            if (s.minionMove == MinionMove::Homing) {
                m.vx = std::clamp(m.vx + (px - m.x > 0 ? 0.02 : -0.02), -0.4, 0.4);
                m.x += m.vx;
            }
        }
        minions.erase(std::remove_if(minions.begin(), minions.end(), [](const Minion& m) { return m.y > FH; }),
                      minions.end());
        // Tentacles: how fast the body moves sideways (teleport jumps don't
        // count) drives a springy drag, so they trail behind and swing back.
        double rawVx = bx - prevBx;
        prevBx = bx;
        if (std::abs(rawVx) > 2) rawVx = 0;
        vx = vx * 0.8 + rawVx * 0.2;
        dragV += (std::clamp(-vx * 14, -4.0, 4.0) - drag) * 0.06;
        dragV *= 0.88;
        drag += dragV;
        int tentaclePhase = t < entranceTicks ? 0 : std::min<int>(s.phases.size() - 1, (t - entranceTicks) / phaseTicks);
        bool hasTentacles = s.tentacles.row >= 0 && s.tentacles.row < static_cast<int>(rows.size());
        if (hasTentacles) rows.resize(s.tentacles.row);  // drawn as chains instead

        // Burning parts smoke (heavily damaged looks have & and ~ cells).
        if (t >= entranceTicks) {
            if (isSnake) {
                int w2 = widthOf(rows);
                for (int k = 0; k < w2; ++k)
                    for (int r = 0; r < static_cast<int>(rows.size()); ++r)
                        if (w2 - 1 - k < static_cast<int>(rows[r].size()) && smokes(rows[r][w2 - 1 - k]))
                            emitSmoke(smoke, snake.at(k).x, snake.at(k).y + r);
            } else {
                for (int r = 0; r < static_cast<int>(rows.size()); ++r)
                    for (int c = 0; c < static_cast<int>(rows[r].size()); ++c)
                        if (smokes(rows[r][c])) emitSmoke(smoke, std::lround(bx) + c, std::lround(by) + r);
            }
        }
        moveSmoke(smoke);
        for (Shot& sh : shots) sh.y += 0.5;
        shots.erase(std::remove_if(shots.begin(), shots.end(), [](const Shot& sh) { return sh.y > FH; }),
                    shots.end());

        // Draw: smoke, small ships, shots, boss, player.
        for (const SmokePuff& p : smoke) {
            char color, c = smokeLook(p, color);
            cv.put(static_cast<int>(std::lround(p.x)), static_cast<int>(std::lround(p.y)), c, color);
        }
        // Ships from a mouth come out in front of the boss; others from behind it.
        if (s.mouthRow < 0)
            for (const Minion& m : minions) drawRows(cv, *m.d, rowsOf(*m.d), m.x, m.y);
        for (const Shot& sh : shots)
            cv.put(static_cast<int>(std::lround(sh.x)), static_cast<int>(std::lround(sh.y)), ':', 'o');
        if (hasTentacles && tentaclePhase < static_cast<int>(s.tentacles.lengths.size()))
            drawTentacles(cv, *look, s.tentacles, s.tentacles.lengths[tentaclePhase], bx, by, drag, visible, white, t);
        if (isSnake) drawSnake(cv, *look, rows, snake, white, t);
        else if (!(t < entranceTicks && s.entrance == Entrance::Swarm)) drawRows(cv, *look, rows, bx, by, visible, white, t);
        if (s.mouthRow >= 0)
            for (const Minion& m : minions) drawRows(cv, *m.d, rowsOf(*m.d), m.x, m.y);
        drawRows(cv, PLAYER, rowsOf(PLAYER), px, py);

        present(cv, top, info);
        std::this_thread::sleep_for(std::chrono::milliseconds(TICK_MS));
    }
}

// Usage: <program>     all shows once
//        <program> N   show N over and over (Ctrl+C to quit)
inline int runShows(const std::vector<Show>& shows, int argc, char** argv) {
    int only = argc > 1 ? std::atoi(argv[1]) : 0;
    if (argc > 1 && (only < 1 || only > static_cast<int>(shows.size()))) {
        std::fprintf(stderr, "Pick a number from 1 to %zu:\n", shows.size());
        for (size_t i = 0; i < shows.size(); ++i) std::fprintf(stderr, "  %zu  %s\n", i + 1, shows[i].title);
        return 1;
    }
    std::signal(SIGINT, onSignal);
    std::signal(SIGTERM, onSignal);
    std::fputs("\x1b[?1049h\x1b[?25l\x1b[2J", stdout);
    if (only) {
        for (;;) runShow(shows[only - 1]);
    }
    for (const Show& s : shows) runShow(s);
    restoreTerminal();
    return 0;
}

}  // namespace anim
