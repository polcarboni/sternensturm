// All the tuning values of the game in one place: sizes, speeds, shapes,
// colors and timings. Color letters are explained in render.cpp (colorCode).
#pragma once
#include <chrono>
#include <vector>

#include "designs.h"
#include "entities.h"

// Fixed size of the play field, independent of the terminal window.
// Two builds: the normal one (make) and the web one (make web, which
// defines WEB_BUILD). In a web page there's nothing to quit to: no EXIT in
// the menus and no quit keys (Q, Ctrl+C).
#ifdef WEB_BUILD
constexpr bool CAN_QUIT = false;
#else
constexpr bool CAN_QUIT = true;
#endif

constexpr int WIDTH = 100;
constexpr int HEIGHT = 30;

// Wrap a coordinate into 0..size-1 (works for negative values too).
inline int wrap(int v, int size) { return ((v % size) + size) % size; }

// Shooting mode:
//   Normal: only one bullet on screen at a time, and at most one shot every
//           NORMAL_COOLDOWN (so firing at close range isn't rapid fire).
//   Auto:   rapid fire, a new bullet every SHOT_COOLDOWN.
enum class ShotMode { Normal, Auto };
constexpr ShotMode SHOT_MODE = ShotMode::Normal;

// Timing.
using Clock = std::chrono::steady_clock;
using ms = std::chrono::milliseconds;
constexpr auto TICK = ms(25);            // one game update; bullets move 1 cell per update (was 30)
constexpr auto SHOT_COOLDOWN = ms(133);    // min time between shots (Auto mode / autofire); scaled with TICK
constexpr auto NORMAL_COOLDOWN = ms(375);  // min time between shots (Normal mode); scaled with TICK
// Movement speed: the ship moves once every this many updates (higher = slower).
constexpr int MOVE_X_EVERY = 2;  // left/right while A or D is held
constexpr int MOVE_Y_EVERY = 5;  // up/down while W or S is held
// After moving left/right the ship keeps drifting that way, slowly.
// One press of the opposite direction stops the drift.
constexpr int DRIFT_EVERY = 8;

// Bullets. Their look shows which powerup was active when they were fired.
const char BULLET_NORMAL = '|', BULLET_NORMAL_COLOR = 'r';
const char BULLET_AUTO   = ':', BULLET_AUTO_COLOR   = 'g';  // autofire
const char BULLET_PIERCE = '!', BULLET_PIERCE_COLOR = 'm';  // pierce (also with autofire)
const char BULLET_HEAVY  = '#', BULLET_HEAVY_COLOR  = 'y';  // heavy (magenta when it also pierces)
constexpr int HEAVY_DAMAGE = 3;  // hp a heavy bullet takes off what it hits

// Powerups: a letter in a box falling quickly from above the top edge.
// Fly into any part of it to pick it up; it lasts POWERUP_DURATION (time
// left shown top right).
// Picking up the same kind again restarts its timer.
// The aura frames are 5x4: one cell around the 3x2 ship.
inline const PowerupType POWERUP_TYPES[] = {
    // Rapid fire, many bullets on screen. Aura: sparks flickering at the wings.
    {Power::Autofire, 'F', 'g', "AUTOFIRE",
     {{"     ",
       "*   *",
       "     ",
       " ' ' "},
      {"     ",
       "'   '",
       "     ",
       " . . "}}},
    // Bullets go through, damaging each thing once. Aura: a pointed shield.
    {Power::Pierce, 'P', 'm', "PIERCE",
     {{"  .  ",
       " / \\ ",
       "(   )",
       "     "},
      {"     ",
       " / \\ ",
       "(   )",
       "     "}}},
    // A shield in front of the ship: whatever touches it is destroyed
    // (except bosses). It covers the aura's top row (see SHIELD_*).
    {Power::Shield, 'S', 'u', "SHIELD",
     {{".===.",
       "     ",
       "     ",
       "     "},
      {".=-=.",
       "     ",
       "     ",
       "     "}}},
    // Heavy bullets: HEAVY_DAMAGE times the damage. Aura: weights on the wings.
    {Power::Heavy, 'X', 'y', "HEAVY",
     {{"     ",
       "[   ]",
       "     ",
       "     "},
      {"     ",
       "|   |",
       "     ",
       "     "}}},
};
constexpr int AURA_FRAME_EVERY = 4;  // updates per aura frame
constexpr int POWERUP_WARN = 60;     // last ~2 s: the aura blinks (about to run out)

// Powerups that don't come during a particular boss's fight (from its
// entrance until it blows up): {index into BOSSES or SUPER_BOSSES, is it a
// final boss, the powerup}.
struct PowerupBan { int design; bool isFinal; Power power; };
inline const PowerupBan POWERUP_BANS[] = {
    {8, false, Power::Autofire},  // Singularity
};

// Pickup: a burst around the box, in the powerup's color. Frames centered on
// the letter; '$' = the letter, spaces transparent.
inline const std::vector<std::vector<const char*>> PICKUP_BURST = {
    {"\\ | /",
     "-[$]-",
     "/ | \\"},
    {"\\  '  /",
     "-  $  -",
     "/  ,  \\"},
    {".   '   .",
     "         ",
     "'   ,   '"},
};
constexpr int PICKUP_FRAME_EVERY = 3;  // updates per frame (~0.1 s)
// The box around the letter, in the powerup's color: any size, '*' marks
// where the letter goes, spaces are transparent. Cells are about twice as
// tall as wide, so boxes look square when about twice as wide as tall.
// Other options: {"[ * ]"},
// {"╭───╮", "│ * │", "╰───╯"}, {"▗▄▄▄▖", "▐ * ▌", "▝▀▀▀▘"}.
inline const std::vector<const char*> POWERUP_BOX = {"[*]"};
constexpr int POWERUP_DURATION = 300;   // updates (~9 s)
// Falling boxes flash white twice, then pause: white for POWERUP_FLASH
// updates at the start of each cycle and again POWERUP_FLASH_GAP later.
constexpr int POWERUP_BLINK_CYCLE = 70;  // ~2.1 s
constexpr int POWERUP_FLASH = 8;         // ~0.25 s each flash
constexpr int POWERUP_FLASH_GAP = 16;    // second flash starts 0.5 s after the first
// ... and leave a faint trail of dust that dissolves.
constexpr int POWERUP_DUST_MIN = 0, POWERUP_DUST_MAX = 2;   // specks per row fallen
constexpr int POWERUP_DUST_LIFE_MIN = 25, POWERUP_DUST_LIFE_MAX = 60;  // updates
constexpr char POWERUP_DUST_COLOR = 'k';
// Small ships with engines (not the creatures) leave the same trail: on
// average one speck per TRAIL_EVERY cells flown.
inline const std::vector<const char*> TRAIL_SHIPS = {"Saucer", "Crab", "Spinner", "Bomber", "Beetle", "Moth"};
constexpr double TRAIL_EVERY = 1.5;
// The player's ship: exhaust under it only while thrusting (W, or moving
// up): a chance of a speck per update; they fall away and vanish quickly.
constexpr double EXHAUST_CHANCE = 0.7;
constexpr double EXHAUST_FALL = 0.2;                       // rows per update
constexpr int EXHAUST_LIFE_MIN = 6, EXHAUST_LIFE_MAX = 14; // updates (~0.2-0.4 s)
constexpr int POWERUP_EVERY = 5;        // falls 1 row every 5 updates (~4.5 s top to bottom)
constexpr int POWERUP_MIN_WAIT = 250;   // updates between powerups (~7.5 s ...
constexpr int POWERUP_MAX_WAIT = 500;   // ... to ~15 s)

// Rocks fall from the top of the screen toward the ship (see ROCK_PATHS),
// wrapping around the left/right edges. When they leave through the bottom
// (or are destroyed) they come back later, entering from above the top edge.
// There are two kinds: small particles (one hit) and big asteroids (several hits).
// In shapes, spaces are transparent.

inline const std::vector<RockType> PARTICLE_TYPES = {
    {{"o"}, 1, 1, 0},
    {{"@"}, 1, 1, 0},
    {{"(@)"}, 1, 2, 0},
};

inline const std::vector<RockType> ASTEROID_TYPES = {
    {{" /#\\ ",
      "(#%#)",
      " \\#/ "}, 2, 5, 3, 0,
     {{" //\\ ",    // 1 hit: one more and it breaks
       "(/%#)",
       " \\#/ "}}},
    {{" /#%#\\ ",
      "(%###%)",
      " \\#%#/ "}, 3, 10, 5, 0,
     {{" /#/#\\ ",  // 1 hit
       "(%/##%)",
       " \\#%#/ "},
      {" /#/#\\ ",  // 2 hits: one more and it breaks
       "(%/#\\%)",
       " \\/%\\/ "}}},
};

// Huge asteroid: when destroyed it splits into 2 big asteroids (the last of
// ASTEROID_TYPES) flying apart diagonally; those break into particles as usual.
inline const std::vector<RockType> HUGE_TYPES = {
    {{"   /#%#%#\\   ",
      " /#%(o)##%#\\ ",
      "(##%###%(@)#)",
      " \\#(o)%##%#/ ",
      "   \\#%#%#/   "}, 6, 25, 0, 2,
     // Cracks, growing along the line where it will split in two.
     {{"   /#%#%#\\   ",   // 1-2 hits
       " /#%(o)/#%#\\ ",
       "(##%##/%(@)#)",
       " \\#(o)%##%#/ ",
       "   \\#%#%#/   "},
      {"   /#%#/#\\   ",   // 3-4 hits
       " /#%(o)/#%#\\ ",
       "(##%##/\\(@)#)",
       " \\#(o)%/#%#/ ",
       "   \\#%#%#/   "},
      {"   /#%#/#\\   ",   // 5 hits: one more and it breaks
       " /#\\(o)/#%#\\ ",
       "(##%##/\\(@)/)",
       " \\#(o)\\/#%#/ ",
       "   \\#%/%#/   "}}},
};
constexpr char CRACK_COLOR = 'k';
constexpr char FLASH_ON_WHITE = 'r';  // hit flash of white enemies (the Manta and its Moths)  // gray: cracks on a damaged rock

constexpr char ROCK_COLOR = 'b';

// Huge asteroid breaking: when destroyed it cracks (white flash), the two
// halves drift apart in a puff of dust, then the big asteroids fly off.
// Frames are centered on the huge asteroid; spaces are transparent. The big
// asteroids start where the halves are in the last frame. While breaking it
// can't be hit and doesn't hurt the ship.
inline const std::vector<ExplosionFrame> HUGE_BREAK = {
    {{"   /#%#%#\\   ",
      " /#%(o)##%#\\ ",
      "(##%##/\\(@)#)",
      " \\#(o)%/#%#/ ",
      "   \\#%#%#/   "}, 'w'},
    {{"   /#%# %#\\   ",
      " /#%(o)'##%#\\ ",
      "(##%##/ \\(@)#)",
      " \\#(o)%./#%#/ ",
      "   \\#%# %#/   "}, 'w'},
    {{"   /#%# . %#\\   ",
      " /#%(o)   ##%#\\ ",
      "(##%##/' .\\(@)#)",
      " \\#(o)%   /#%#/ ",
      "   \\#%# ' %#/   "}, ROCK_COLOR},
};
constexpr int HUGE_BREAK_FRAME_EVERY = 4;  // updates per frame (~0.12 s)

// How rocks (particles and asteroids) fly: down toward the ship.
// Each path is {sideways, down} steps plus how likely it is; for paths with
// a sideways part, left or right is picked at random.
// Their speed is picked separately (the *_MIN_EVERY / *_MAX_EVERY ranges).
inline const Path ROCK_PATHS[] = {
    {0, 1, 75},  // straight down (most of them)
    {1, 1, 25},  // diagonal
};

// Fragments: particles flying out of a destroyed asteroid, in one of 16
// directions: straight (W A S D), diagonal, and the in-between ones that go
// 2 steps one way for every 1 step the other. They vanish off-screen.
inline const int FRAGMENT_DIRS[16][2] = {
    { 1, 0}, {-1, 0}, { 0, 1}, { 0,-1},                       // straight
    { 1, 1}, { 1,-1}, {-1, 1}, {-1,-1},                       // diagonal
    { 2, 1}, { 2,-1}, {-2, 1}, {-2,-1},                       // 2 across, 1 down/up
    { 1, 2}, { 1,-2}, {-1, 2}, {-1,-2},                       // 1 across, 2 down/up
};
inline const char FRAGMENT_SHAPES[] = {'o', '@'};
constexpr int FRAGMENT_MIN_EVERY = 3, FRAGMENT_MAX_EVERY = 5;  // speed range
constexpr int FRAGMENT_POINTS = 1;

constexpr int PARTICLE_COUNT = 5;   // rocks at stage 1 (each comes back after it's gone)
constexpr int ASTEROID_COUNT = 2;
constexpr int HUGE_COUNT = 1;
// More rocks as the game goes on: the counts above (and BOSS_FIGHT_ROCKS)
// times 1 + ROCKS_GROWTH per stage past the first (x2.1 at stage 12), up to
// ROCKS_MAX_GROWTH in later rounds. Huge ones round down (a 2nd at stage 12).
constexpr double ROCKS_GROWTH = 0.1;
constexpr double ROCKS_MAX_GROWTH = 3.0;
// Speed: a rock moves once every N updates, N picked at random in a range.
constexpr int PARTICLE_MIN_EVERY = 3, PARTICLE_MAX_EVERY = 10;
constexpr int ASTEROID_MIN_EVERY = 6, ASTEROID_MAX_EVERY = 14;  // big = slower
constexpr int HUGE_MIN_EVERY = 12, HUGE_MAX_EVERY = 20;         // huge = slowest
// A game starts with an empty field: the rocks come in from above, one by
// one, each after a random wait in these ranges (updates; 33 = ~1 s).
constexpr int PARTICLE_FIRST_MIN = 10, PARTICLE_FIRST_MAX = 90;
constexpr int ASTEROID_FIRST_MIN = 60, ASTEROID_FIRST_MAX = 160;
constexpr int HUGE_FIRST_MIN = 200, HUGE_FIRST_MAX = 300;
constexpr int RESPAWN_DELAY = 40;        // updates before a destroyed rock comes back
constexpr int HUGE_RESPAWN_DELAY = 250;  // the huge one takes longer (~7.5 s)
constexpr int HIT_FLASH = 3;       // updates a rock flashes white when hit
constexpr int DESTROY_FLASH = 5;   // updates a destroyed particle/asteroid shows white
                                   // before vanishing / breaking into fragments

// Ship explosion: frames shown one after another, centered on the ship.
// Spaces are transparent. The game-over box appears when it finishes.
inline const std::vector<ExplosionFrame> EXPLOSION = {
    {{" * ",
      "*@*",
      " * "}, 'w'},
    {{"\\ | /",
      "-=*=-",
      "/ | \\"}, 'y'},
    {{".  '  .",
      " \\ | / ",
      "'-   -'",
      " / | \\ ",
      ".  ,  ."}, 'o'},
    {{"*   .   *",
      "         ",
      ".       .",
      "         ",
      "*   '   *"}, 'd'},
};
constexpr int EXPLOSION_FRAME_EVERY = 6;  // updates per frame (~0.18 s)

// The spaceship sprite. Spaces are transparent (the dots show through).
// It may use Unicode characters; SHIP_W counts characters, not bytes.
constexpr int SHIP_W = 3;
constexpr int SHIP_H = 2;
inline const char* const SHIP[SHIP_H] = {
    " ^ ",
    "<A>",
};

// The shield powerup: the row just above the ship, from one cell left of it to one
// cell right of it (the shield aura's top row).
constexpr int SHIELD_LEFT = -1, SHIELD_RIGHT = SHIP_W;

// Color of each sprite character, same layout as SHIP:
//   y = yellow, c = cyan, w = bright white, r = red
inline const char* const SHIP_COLORS[SHIP_H] = {
    " y ",
    "cwc",
};

// Clouds: dim colored dots on empty cells (anything in the game draws over
// them) that thicken stage by stage: entry n is how the sky looks at stage
// n+1 (after n bosses). `cover` is the share of the sky in clouds,
// `strength` how many dots they have where densest (times CLOUD_DOTS),
// (r, g, b) the dots' color. It fades from one to the
// next over a few seconds as a stage starts. Rounds after the first keep
// the last one.
struct CloudStage { double cover, strength; int r, g, b; };
inline const CloudStage CLOUD_STAGES[] = {
    {0.00, 0.00, 40, 50, 70},    // 1: clear
    {0.15, 0.40, 40, 50, 70},    // blue-gray wisps
    {0.20, 0.50, 40, 50, 75},
    {0.25, 0.58, 45, 50, 80},
    {0.30, 0.65, 50, 45, 85},    // 5: turning violet
    {0.34, 0.71, 55, 40, 85},
    {0.38, 0.77, 60, 38, 85},
    {0.42, 0.82, 65, 35, 80},
    {0.46, 0.87, 72, 30, 65},    // 9: turning crimson
    {0.50, 0.91, 80, 27, 50},
    {0.54, 0.95, 85, 24, 40},
    {0.58, 1.00, 90, 22, 32},    // 12: thick, dark red
};
constexpr double CLOUD_SCALE_X = 16, CLOUD_SCALE_Y = 6;  // size of the cloud shapes (cells)
constexpr double CLOUD_SOFT = 0.12;    // how soft their edges are
constexpr double CLOUD_DOTS = 0.55;    // share of cells with a dot, where densest at strength 1
constexpr char CLOUD_DOT = '.';
constexpr double CLOUD_DRIFT = 0.02;   // rows per update they drift down (flying through them), at stage 1
constexpr double CLOUD_DRIFT_GROWTH = 0.07;  // ... plus this much of it per stage (x1.8 at stage 12)
constexpr double CLOUD_FADE = 0.01;    // stages per update when thickening (~3 s per stage)
constexpr double CLOUD_FADE_OUT = 0.06;  // stages per update when clearing (menu sky -> game start)
constexpr int MENU_CLOUDS_MIN = 2;     // the menus show a random sky: stage 3 to 12 look

// What empty space looks like: " " for plain black, "." for a dot grid.
inline const char* const BACKGROUND = " ";

// ---- Enemies ----
// A game is 12 stages: three bosses, then a final boss, three times. The
// order is shuffled at the start of every game (each boss and final boss
// comes once). Every stage starts with a wave of the boss's own small ships
// (before a final boss: those of the three bosses just beaten); after
// WAVE_KILLS of them are shot down the boss arrives. During a boss fight
// fewer rocks come (BOSS_FIGHT_ROCKS, no huge ones); rocks touching the boss
// shatter without hurting it. After the 12th stage it starts again,
// reshuffled.
// Teleport pattern: how far the jumps reach in each phase (share of the
// screen), short at first and longer as it gets damaged.
constexpr double TELEPORT_REACH[] = {0.35, 0.6, 0.8};

// Spider legs (BossType::legs): just for show, they can't be hit and don't
// hurt. Now and then (one stay between teleports in SPIDER_LEGS_EVERY, at
// random) they unfold outward, the boss walks a step sideways on them
// (toward the side with more room), and they fold back before it fades.
//
// Each leg (left side; the right is the mirror image) is an arch with its
// foot, as cells from the boss's top-left, plus the row it joins the body
// on and the body's edge there: '_' fills the gap between them. While it
// walks the legs step sideways as a whole (the join stretches or shrinks),
// all the same way on screen: forward, back, forward..., the inner ones a
// beat after the outer ones.
struct LegCell { int x, y; char c; };
struct SpiderLeg { std::vector<LegCell> arch; int hipY, bodyEdge; };
inline const std::vector<SpiderLeg> SPIDER_LEG_SET = {
    {{{-6, -2, '_'}, {-5, -2, '_'}, {-4, -2, '_'}, {-3, -2, '_'},  // outer: the top of its knee,
      {-7, -1, '/'}, {-2, -1, '\\'}, {-8, 0, '/'}, {-1, 0, '\\'},   // its sides,
      {-9, 1, '/'}, {-10, 2, '/'}, {-11, 3, '/'}},                 // down to its foot
     0, 2},
    {{{-4, 1, '_'}, {-3, 1, '_'},                                    // inner
      {-5, 2, '/'}, {-2, 2, '\\'},
      {-6, 3, '/'}, {-7, 4, '/'}, {-8, 5, '/'}},
     2, 0},
};
constexpr int SPIDER_LEGS_REACH = 14;  // columns out from the body they can go (for unfolding)
constexpr int SPIDER_SWING = 2;        // columns a leg moves forward / back while walking
constexpr double SPIDER_GAIT = 9;      // pattern time per pose (forward, middle, back, middle)
constexpr int SPIDER_LEGS_EVERY = 5;   // about one stay in 5
constexpr double SPIDER_STEP = 8;      // columns it walks on them
constexpr double SPIDER_LEGS_UNFOLD = 14;  // how long unfolding / folding takes (pattern time)

constexpr int BOSSES_PER_FINAL = 3;
// A boss comes in as soon as its wave is done. From then on no new rocks
// come until its entrance is over (the ones left fall away behind it);
// then they come back one by one, ROCKS_RETURN_MIN..MAX updates apart.
constexpr int ROCKS_RETURN_MIN = 20, ROCKS_RETURN_MAX = 200;
constexpr int BOSS_FIGHT_ROCKS = 3;  // most rocks on screen during a boss fight at stage 1 (grows: ROCKS_GROWTH)

// Small ships, same order as MINIONS: hits needed, points.
struct MinionStats { int hp, points; };
inline const MinionStats MINION_STATS[] = {
    {1, 10},  // Saucer
    {1, 10},  // Crab
    {1, 10},  // Spinner
    {2, 20},  // Bomber
    {1, 10},  // Wasp
    {2, 20},  // Beetle
    {1, 10},  // Moth
    {1, 10},  // Larva
    {1, 10},  // Orbiter
};

constexpr int WAVE_KILLS = 10;          // small ships to shoot down before a boss
constexpr int FINAL_WAVE_KILLS = 15;    // ... before a final boss
constexpr int WAVE_MAX_ALIVE = 4;       // wave ships on screen at once
constexpr int WAVE_FIRST_WAIT = 120;    // updates before the first wave ship of a stage
constexpr int WAVE_SPAWN_MIN = 35, WAVE_SPAWN_MAX = 80;  // updates between wave ships
constexpr int BOSS_MAX_MINIONS = 8;     // small ships a boss can have out at once
constexpr double ENEMY_SPEED = 0.15;    // rows per update (straight / zigzag / homing)
constexpr double ENEMY_SHOT_SPEED = 0.4;
constexpr int ENEMY_SHOOT_MIN = 60, ENEMY_SHOOT_MAX = 150;  // updates between a small ship's shots
const char ENEMY_SHOT = ':', ENEMY_SHOT_COLOR = 'o';

constexpr int BOSS_HP = 30, BOSS_POINTS = 200;
constexpr int FINAL_HP = 60, FINAL_POINTS = 500;
constexpr int BOSS_TOP = 2;                 // row a boss hovers at (row 0 is its health bar)
constexpr int BOSS_ENTRANCE = 100;          // updates its entrance takes
constexpr int FINAL_ENTRANCE = 130;
constexpr int BOSS_DEATH = 70;              // updates it keeps blowing up
constexpr int STAGE_CLEAR_PAUSE = 90;       // updates between a boss's death and the next wave
constexpr int SPIN_PULL_EVERY = 8;          // Spin pattern: pulls the ship 1 cell sideways every N updates
constexpr int SPIN_PULL_UP_EVERY = 30;      // ... and 1 row up every N updates (holding S beats it)
// Spin pattern: dust streaming into its middle from all around, spiralling
// as it falls in. Cells are about twice as tall as wide, so the area is an
// ellipse twice as wide as tall.
constexpr int SPIN_DUST = 32;               // specks at a time
constexpr double SPIN_DUST_RADIUS = 20;     // rows from the middle where they start
constexpr double SPIN_DUST_SPEED = 0.008;   // share of the way in per update
const char SPIN_DUST_COLOR = 'p';
// Tentacles: hits on one don't hurt the boss, they shorten it by a segment
// every TENTACLE_HITS hits, down to 2 or 3 segments (picked at random for
// each). From then on, hits on that tentacle hurt the boss.
constexpr int TENTACLE_HITS = 2;
constexpr int TENTACLE_MIN_SHORTEST = 2, TENTACLE_MIN_LONGEST = 3;
// Heavy shells (BossPhase::heavyEvery): the hangar door blinks for
// HANGAR_GLOW updates, then the shell slides out from behind the hull.
// '@' is drawn yellow, the rest in HEAVY_SHELL_COLOR.
// Smoke from a damaged boss: burning parts (& fire, ~ smoke, in the wrecked
// looks) release a puff this often, damage marks (x cracks, % wiring, from
// the damaged look on) a light trickle. Percent chance per cell per update.
constexpr unsigned SMOKE_BURNING = 10;
constexpr unsigned SMOKE_DAMAGED = 2;
// Lightning (BossType::lightning): one character per update, '#' = the
// whole screen flashes white (everything on it shows black), '.' = normal.
inline const char* const LIGHTNING = "##..#....###.#";
constexpr int HANGAR_GLOW = 15;
// Launch::Sides: the side glows and the arm flaps for SIDE_OPEN updates
// before a launch (and a few after); the ship pops out at POP_SPEED
// cells per update, slowing down.
constexpr int SIDE_OPEN = 12;
constexpr double POP_SPEED = 0.8;
inline const std::vector<const char*> HEAVY_SHELL = {" : ",
                                                     "(@)"};
const char HEAVY_SHELL_COLOR = 'o';
constexpr double HEAVY_SHELL_SPEED = 0.3;  // rows per update
constexpr int HEAVY_SHELL_HP = 3;          // hits to shoot one down
constexpr int HEAVY_SHELL_POINTS = 5;
constexpr int MOUTH_OPEN = 12;              // jaws stay open this many updates before and after a launch
// Snake pattern: the head moves SNAKE_SPEED cells per update (times the
// phase speed) and turns at most SNAKE_TURN radians per update (times the
// phase speed, so its curves stay as wide). It stays with its head above
// SNAKE_LOWEST; in its last phase it can go down to SNAKE_LOWEST_WRECKED.
constexpr double SNAKE_SPEED = 0.25;
constexpr double SNAKE_TURN = 0.05;
constexpr int SNAKE_LOWEST = 12;
constexpr int SNAKE_SEGMENT = 4;  // columns per body segment: "(#)=" (they follow the head as a unit)
constexpr int SNAKE_LOWEST_WRECKED = HEIGHT - 6;

// A boss's three phases: the same pattern, faster each time, launching more
// small ships and firing more often.
inline std::vector<BossPhase> bossPhases(Pattern pattern, int launchEvery, int shootEvery, int heavyEvery = 0) {
    auto faster = [](int every, double k) { return every > 0 ? static_cast<int>(every / k) : 0; };
    return {{pattern, 1.0, launchEvery, shootEvery, heavyEvery},
            {pattern, 1.3, faster(launchEvery, 1.4), faster(shootEvery, 1.4), faster(heavyEvery, 1.4)},
            {pattern, 1.7, faster(launchEvery, 2.0), faster(shootEvery, 2.0), faster(heavyEvery, 2.0)}};
}

// Progress bar in the top left corner: one mark per stage, the same width
// before and after (so nothing shifts). `center`, if set, is drawn in
// `centerColor` on a medal.
struct ProgressMark { const char* text; char center, centerColor; };
inline const ProgressMark PROGRESS_BOSS = {".", 0, 0};
inline const ProgressMark PROGRESS_FINAL = {" O ", 0, 0};
inline const ProgressMark PROGRESS_BOSS_MEDAL = {"o", 0, 0};            // small medal
inline const ProgressMark PROGRESS_FINAL_MEDAL = {"(@)", '@', 'w'};     // big medal, shining middle
// Medal colors, one per group (3 bosses + their final boss): bronze, silver, gold.
inline const char PROGRESS_MEDAL_COLORS[] = {'b', 's', 'y'};

// Same order as BOSSES / MINIONS.
inline const std::vector<BossType> BOSS_TYPES = {
    {0, false, bossPhases(Pattern::Sweep, 70, 0), MinionMove::Zigzag, BOSS_HP, BOSS_POINTS,
     Entrance::Descend},  // Mothership
    {1, false, bossPhases(Pattern::Scuttle, 90, 60), MinionMove::Straight, BOSS_HP, BOSS_POINTS,
     Entrance::SlideLeft},  // Crab Dreadnought
    {2, false, bossPhases(Pattern::Teleport, 80, 0), MinionMove::Homing, BOSS_HP, BOSS_POINTS,
     Entrance::Dissolve, Launch::Below, {}, {}, false, true},  // Watcher (spider legs)
    {3, false, bossPhases(Pattern::Drift, 40, 0, 90), MinionMove::Straight, BOSS_HP, BOSS_POINTS,
     Entrance::SlideRight, Launch::Top, {}, {}, true},  // Carrier (heavy shells from its hangars, lightning)
    {4, false, bossPhases(Pattern::Figure8, 45, 0), MinionMove::Zigzag, BOSS_HP, BOSS_POINTS,
     Entrance::Swarm, Launch::Sides},  // Hive Queen (wasps pop out of its sides)
    {5, false, bossPhases(Pattern::Stomper, 120, 35, 100), MinionMove::Straight, BOSS_HP, BOSS_POINTS,
     Entrance::Stomp, Launch::Top},  // Fortress (heavy shells from its towers)
    {6, false, bossPhases(Pattern::Glide, 75, 0), MinionMove::Homing, BOSS_HP, BOSS_POINTS,
     Entrance::Swoop},  // Manta
    {7, false, {{Pattern::Snake, 1.0, 60, 0}, {Pattern::Snake, 1.6, 42, 0}, {Pattern::Snake, 2.4, 30, 0}},
     MinionMove::Straight, BOSS_HP, BOSS_POINTS,
     Entrance::Crawl},  // Centipede
    {8, false, bossPhases(Pattern::Spin, 70, 0), MinionMove::Orbit, BOSS_HP, BOSS_POINTS,
     Entrance::Grow},  // Singularity
};

// Same order as SUPER_BOSSES. They launch the small ships of the bosses
// beaten just before them.
inline const std::vector<BossType> FINAL_TYPES = {
    {0, true, {{Pattern::Sweep, 0.7, 0, 40}, {Pattern::Stomper, 1.3, 70, 25}, {Pattern::Scuttle, 1.8, 45, 15}},
     MinionMove::Zigzag, FINAL_HP, FINAL_POINTS, Entrance::Stomp},  // Overlord
    {1, true, {{Pattern::Glide, 0.8, 90, 0}, {Pattern::Figure8, 1.2, 60, 0}, {Pattern::Glide, 2.0, 35, 0}},
     MinionMove::Homing, FINAL_HP, FINAL_POINTS, Entrance::Swoop, Launch::Mouth},  // Leviathan
    {2, true, {{Pattern::Teleport, 0.8, 0, 0}, {Pattern::Sweep, 1.0, 60, 0}, {Pattern::Teleport, 2.2, 35, 0}},
     MinionMove::Homing, FINAL_HP, FINAL_POINTS, Entrance::Dissolve, Launch::Below,
     // Five tentacles below its underside (row 6); an eye that blinks.
     {6, {5, 9, 13, 17, 21}, {5, 6, 7, 6, 5}}, {"/       \\", "(   (@)   )"}},  // Overseer
};
