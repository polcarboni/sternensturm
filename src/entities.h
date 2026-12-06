// The things in the game: types of rocks, powerups and explosion frames
// (their actual values are in config.h), and the objects that move around.
#pragma once
#include <string>
#include <vector>

// ---- Bullets ----
struct Bullet {
    int x, y;
    char glyph, color;
    bool pierce;           // flies through what it hits
    std::vector<int> hit;  // ids of things it already damaged (pierce only)
    int damage = 1;        // hp it takes off what it hits (HEAVY_DAMAGE with the heavy powerup)
};

// ---- Powerups ----
enum class Power { Autofire, Pierce, Shield, Heavy };
constexpr int POWER_COUNT = 4;

struct PowerupType {
    Power power;
    char glyph, color;
    const char* name;  // shown with the timer
    // Effect around the ship while active: frames shown in turn, centered on
    // the ship, in the powerup's color. Spaces are transparent; the ship is
    // drawn on top.
    std::vector<std::vector<const char*>> aura;
};

// Burst shown where a powerup was picked up.
struct PickupEffect {
    const PowerupType* type;
    int x, y;  // where the letter was
    int time;  // updates since the pickup
};

struct Powerup {
    const PowerupType* type;
    int x, y;  // the letter (its box is around it, see powerupBox())
    int counter;
};

// A speck of the dust trail behind a falling powerup.
struct Dust {
    double x, y, vx;
    int age, life;
    double vy = 0;  // the ship's exhaust falls away; the rest stays put
};

// ---- Rocks (particles, asteroids, the huge asteroid) ----
// In shapes, spaces are transparent.
struct RockType {
    std::vector<const char*> shape;  // rows, plain ASCII
    int hp;                          // hits needed to destroy it
    int points;                      // score for destroying it
    int fragments;                   // particles it breaks into when destroyed
    int splitInto = 0;               // big asteroids it splits into instead
    // Optional cracked looks, shown as it loses hp (same size as `shape`;
    // changed cells are drawn in CRACK_COLOR). Last = closest to breaking.
    std::vector<std::vector<const char*>> cracked = {};
};

// A flight path: {sideways, down} steps and how likely it is to be picked.
struct Path {
    int dx, dy, weight;
};

struct Rock {
    const std::vector<RockType>* types;  // the kind it is (PARTICLE_ or ASTEROID_TYPES)
    const RockType* type;                // which one of them right now
    int x, y;     // top-left corner
    int w, h;     // size in cells
    int dir;      // -1 = left, +1 = right
    int vy;       // vertical part of the path (0 = straight sideways)
    int vx;       // sideways part of the path (with dir as its sign)
    int err;      // path progress, see stepAlong
    int every;    // moves once every this many updates
    int minEvery, maxEvery;  // speed range; a new speed is picked on each spawn
    int counter;
    int hp;
    int flash;    // > 0 while flashing after a hit
    int id;       // unique per appearance, so a piercing bullet hits it only once
    int dying;    // > 0: destroyed, showing white for this many more updates
    int breaking; // > 0: huge asteroid breaking apart, updates since it started
    bool alive;
    bool temporary;   // created by a split: never comes back once gone
    bool keepType;    // first entry of the game: keep the type picked in resetGame
    int respawnDelay; // updates before it comes back after being destroyed
    int respawnIn;    // updates until it comes back (when not alive)
};

// Particles flying out of a destroyed asteroid.
struct Fragment {
    int x, y;
    int dx, dy;   // direction, one of FRAGMENT_DIRS
    int err;      // tracks when to take the step along the shorter axis
    int every;    // moves once every this many updates
    int counter;
    char shape;
    int id;       // unique, so a piercing bullet hits it only once
    int dying;    // > 0: hit, showing white for this many more updates
    bool gone;    // finished dying, to be removed
};

// ---- Animations (ship explosion, huge asteroid breaking) ----
struct ExplosionFrame {
    std::vector<const char*> shape;  // rows, plain ASCII, all the same width
    char color;
};

// ---- Helpers ----
void stepAlong(int& x, int& y, int dx, int dy, int& err);
void stepFragment(Fragment& f);
void setRockType(Rock& r, const RockType* type);
bool rockCovers(const Rock& r, int x, int y);
const std::vector<std::vector<std::string>>& shipCells();

// POWERUP_BOX split into screen cells, with its size and where the letter is.
struct BoxShape {
    std::vector<std::vector<std::string>> cells;  // "*" = the letter
    int w, h;
    int letterX, letterY;
};
const BoxShape& powerupBox();

// ---- Enemies (small ships, bosses, final bosses) ----
// Their looks are in designs.h; how they behave is in config.h.

// How a boss moves (see bossTarget in enemies.cpp).
enum class Pattern {
    Sweep,     // side to side across the top, gently bobbing; lights blink
    Scuttle,   // sideways in bursts with pauses, sometimes lunges down
    Teleport,  // hovers, fades out, fades in somewhere else; eye follows you
    Drift,     // barely moves; ships come out of its hangars (o)
    Figure8,   // weaves in a figure 8
    Stomper,   // nearly still, stomps forward now and then
    Glide,     // wide glides, with dives toward the player
    Snake,     // slithers: the head steers along curves, each column of the body
               // follows the path the head took (see snakeMove)
    Spin,      // a spinning ring that pulls the ship toward it
};

// How a boss comes in (see entrancePose in enemies.cpp).
enum class Entrance {
    Descend,     // comes down from above the top edge
    SlideLeft,   // comes in from the left side, in bursts
    SlideRight,  // comes in slowly from the right side
    Dissolve,    // fades in cell by cell; eyes open at the end
    Swarm,       // dots fly in from everywhere and form the boss
    Stomp,       // comes down in heavy steps, shaking the screen
    Swoop,       // swings in along a curve from the top-left corner
    Crawl,       // crawls in from the left, legs wiggling (a Snake: the body follows the head)
    Grow,        // a point of light grows into the boss, from the middle out
};

// Where a boss's small ships come out.
enum class Launch {
    Below,    // from under its middle
    Top,      // from above the top edge, like wave ships
    Sides,    // out of its sides, left and right in turn: that side glows and
              // the arm above it flaps, then the ship pops out sideways
    Mouth,    // out of its jaws: the teeth between '>' and '<' (shut, upper
              // teeth on top of the lower ones). Around each launch the upper
              // teeth move up a row and the ships come out of the gap
};

// How small ships fly.
enum class MinionMove {
    Straight,  // straight down
    Zigzag,    // down, swinging side to side
    Homing,    // down, steering toward the ship
    Orbit,     // circle the boss that launched them, then dive at the ship
};

// One phase of a boss fight. Phase n uses look n (intact, damaged, wrecked);
// the next phase starts when the boss has lost that share of its hp.
struct BossPhase {
    Pattern pattern;
    double speed;     // pattern speed (1 = normal)
    int launchEvery;  // updates between small ships (0 = none)
    int shootEvery;   // updates between volleys from its guns (0 = none)
    int heavyEvery = 0;  // updates between heavy shells from its hangar doors ('o'), in
                         // turn: the door blinks, then the shell slides out from behind
                         // the hull (0 = none)
};

// Tentacles hanging from a boss, drawn as moving chains instead of the
// design's rows from `row` down (those show them at rest, for the previews).
// Each hangs from its anchor column and starts `lengths[i]` segments long.
struct TentacleSet {
    int row = -1;  // -1 = no tentacles
    std::vector<int> anchors, lengths;
};

// An eye with a lid that blinks: the strings mark, in the intact look, the
// inside of the lid (`lid`, its first and last characters excluded) and the
// eye (`eye`, the same). The other looks have them in the same place.
struct EyelidSpec {
    const char* lid = nullptr;  // nullptr = no eyelid
    const char* eye = nullptr;
};

struct BossType {
    int design;   // index into BOSSES (or SUPER_BOSSES when isFinal)
    bool isFinal;
    std::vector<BossPhase> phases;
    MinionMove minionMove;  // how its small ships fly
    int hp, points;
    Entrance entrance = Entrance::Descend;
    Launch launch = Launch::Below;
    TentacleSet tentacles = {};
    EyelidSpec eyelid = {};
    bool lightning = false;  // the screen strobes white (LIGHTNING) when its entrance
                             // ends and when it changes to a more damaged look
    bool legs = false;       // now and then unfolds big spider legs (SPIDER_LEG_SET; just for show)
};

// One segment of a tentacle, where it is right now.
struct TentacleCell {
    int x, y;
    char c;        // | / \ (the way it bends)
    int tentacle;  // which one
};

// A small ship: from a wave, or launched by a boss.
struct Enemy {
    int kind;          // index into MINIONS
    MinionMove move;
    double x, y;       // top-left corner
    double baseX;      // zigzag center
    double popVx;      // popping out of a boss's side: sideways drift, slowing down
    double vx;         // sideways speed (homing / diving)
    double angle;      // orbit position
    int age;           // updates since it appeared
    int hp, flash, dying;
    int id;
    int shootIn;       // updates until it fires
    bool fromBoss;     // launched by a boss (doesn't count for the wave)
    double trail = 0;  // cells flown since its last trail speck (TRAIL_SHIPS)
};

struct EnemyShot {
    double x, y;
};

// A heavy shell (HEAVY_SHELL), fired from a boss's hangar door: bigger than
// a shot and takes several hits to shoot down.
struct HeavyShell {
    double x, y;    // top-left corner
    int hp, flash;
    int id;
    bool emerging;  // still sliding out: drawn behind the boss, can't be hit
                    // where the hull covers it
};

// A cell of a snake boss's body (Pattern::Snake), where it is right now.
struct BodyCell {
    int x, y;    // on the screen
    int rx, ry;  // the cell of the design it shows
    char c;      // the character (mirrored where it moves left)
};
struct TrailPoint {
    int x, y;
    bool left;  // was moving left
};

struct Boss {
    const BossType* type = nullptr;
    bool active = false;
    double x = 0, y = 0;          // top-left corner
    double fromX = 0, fromY = 0;  // where it was when the phase started (to ease from)
    int hp = 0;
    int time = 0;                 // updates since it appeared
    int entering = 0;             // > 0: still coming in, updates left
    double entranceP = 1;         // how far the entrance is (0..1)
    int phase = 0, phaseTime = 0; // current phase, updates into it
    int phaseFlash = 0;           // > 0: flashing after a phase change
    int lightningTime = -1;       // >= 0: updates into a lightning strobe
    int flash = 0;                // > 0: hit flash
    int dying = 0;                // > 0: blowing up, updates since it started
    double visible = 1;           // < 1 while fading (teleport); hidden cells can't hit or be hit
    int id = 0;
    int nextHangar = 0;
    int nextSide = 0;             // Launch::Sides: 0 = left next, 1 = right
    // Tentacles (BossType::tentacles): their length now, how short hits can
    // make them, hits since they last lost a segment, hit flash; and the
    // segments' positions, updated every update.
    std::vector<int> tentacleLen, tentacleMin, tentacleHits, tentacleFlash;
    std::vector<TentacleCell> tentacleCells;
    double prevX = 0, vx = 0, drag = 0, dragV = 0;  // tentacles trail when it moves sideways
    // Snake movement: the head, its heading (radians, 0 = right) and the spot
    // it steers toward; the path it has taken (newest last); the body's
    // cells now (column k of the design, from the head, sits on the trail
    // point k steps back).
    int walkDir = 1;  // spider legs: which way it walks on them (+1 = right)
    double headX = 0, headY = 0, heading = 0;
    double targetX = 0, targetY = 0;
    int targetTime = 0;
    std::vector<TrailPoint> trail;
    std::vector<BodyCell> bodyCells;
};

// An explosion playing out (EXPLOSION frames), centered on (x, y).
struct Blast {
    int x, y, time;
    int frames = 0;  // how many of the frames to play (0 = all)
};
