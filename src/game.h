// The game itself: the state of one game and the rules that change it.
#pragma once
#include <random>
#include <string>
#include <vector>

#include "config.h"
#include "entities.h"
#include "input.h"

// Where a stage is: a wave of small ships, the boss fight, or the pause
// after the boss blew up.
enum class StagePart { Wave, Boss, Clear };

// Everything that changes during a game.
struct Game {
    int px, py;  // top-left corner of the ship
    std::vector<Bullet> bullets;
    std::vector<Rock> rocks;
    std::vector<Fragment> fragments;
    std::vector<Powerup> powerups;
    std::vector<PickupEffect> pickups;  // bursts where powerups were picked up
    std::vector<Enemy> enemies;         // small ships
    std::vector<EnemyShot> enemyShots;  // from small ships and bosses
    std::vector<HeavyShell> heavyShells;  // from bosses' hangar doors
    std::vector<Blast> blasts;          // explosions of enemies
    std::vector<SmokePuff> smoke;       // from a damaged boss's burning parts (& and ~)
    Boss boss;
    std::vector<const BossType*> stages;  // this round's bosses, in order (shuffled)
    int stage = 0;                        // index into stages
    int round = 1;                        // 2 after all 12 stages, ...
    StagePart part = StagePart::Wave;
    int waveKills = 0;                    // wave ships shot down this stage
    int waveSpawnIn = 0;                  // updates until the next wave ship
    int clearTime = 0;                    // updates since the boss blew up
    std::vector<Dust> dust;               // trails (powerups, small ships, the ship's exhaust)
    int lastPy = 0;                       // the ship's row last update (moving up = thrusting)
    double cloudLevel = 0;                // how cloudy the sky is (a stage of CLOUD_STAGES, fading)
    double cloudDrift = 0;                // how far the clouds have drifted down (rows)
    int time = 0;                       // updates since the start (for animations)
    int score = 0;
    int nextId = 1;                        // for Rock::id / Fragment::id
    int powerTime[POWER_COUNT] = {};       // each powerup's time left, in updates
    int powerupWait = POWERUP_MIN_WAIT;    // updates until the next powerup appears
    bool over = false;
    bool paused = false;            // P, or the terminal got too small: nothing moves
    // Boss test (./dev/bosstest): one chosen boss, no scores or progress bar.
    bool test = false;
    int testBoss = 0;               // 0..8 = BOSS_TYPES, 9.. = FINAL_TYPES
    bool testBossOnly = false;      // skip the wave, the boss comes at once
    bool testRocks = true;          // boss only: rocks fall during the fight (as in a boss fight)
    bool testDone = false;          // the boss is beaten: back to the boss selection
    bool invincible = false;        // nothing blows the ship up (dev/skyshow)
    int overSelected = 0;           // game over menu: which option the arrow is on
    int explodeTime = -1;           // updates since the crash; -1 = not exploding
    Clock::time_point lastShot{};   // when the last bullet was fired
    bool enteringName = false;      // game over with a new high score: typing a name
    int nameSelected = 0;           // name entry menu: 0 = SAVE, 1 = SKIP
    bool saved = false;             // the score was saved under `name`
    std::string name;

    // Movement state.
    int moveCounterX = 0, moveCounterY = 0;
    int drift = 0, driftCounter = 0;
};

int powerLeft(const Game& g, Power power);  // updates left (0 = not active)
void resetGame(Game& g);                       // a fresh game, rocks placed
void startGame(Game& g, InputState& in);       // reset + ignore keys already held
bool tryShoot(Game& g, Clock::time_point now); // true if a bullet was fired
void trackDrift(Game& g, InputState& in, const Key& k);  // A/D press/release (held-key mode)
void playerKey(Game& g, const Key& k, bool press, Clock::time_point now);  // a key while flying
void updateGame(Game& g, const InputState& in);  // one update (every TICK)
void settle(Game& g);

// Shared with enemies.cpp.
int randInt(int lo, int hi);
double rockGrowth(const Game& g);  // how many more rocks than at stage 1 (1 = as many)
std::mt19937& rng();

// Enemies (enemies.cpp).
void startStages(Game& g);           // shuffle the bosses, start the first wave
void startTestStage(Game& g, int boss, bool bossOnly, bool rocks);  // boss test: only this boss
void startStageBoss(Game& g, int stage);  // jump to stage `stage`'s boss fight (skips the wave; skyshow)
void updateEnemies(Game& g);         // one update: waves, small ships, boss, shots
// Damage what's at (x, y) among small ships, heavy shells and (if hitBoss)
// the boss; the id of what was hit, or 0. Things whose id is in `skip` are
// ignored.
int hitEnemyAt(Game& g, int x, int y, const std::vector<int>* skip, int damage = 1, bool hitBoss = true);
bool shipHitsEnemy(const Game& g);
bool rocksHeldBack(const Game& g);
bool lightningFlash(const Game& g);  // the screen is white right now (a boss's lightning)   // no new rocks now: the field clears for a boss's entrance
bool bossCovers(const Boss& b, int x, int y);  // a solid, visible cell of the boss (it can be hit there)   // ship touches a small ship, the boss or a shot
std::vector<std::string> bossRows(const Game& g);  // the boss's look right now (blinking lights, ...)
const Design& bossLook(const Boss& b);
const Design& enemyLook(const Enemy& e);
bool bossCellVisible(const Boss& b, int rx, int ry);  // hidden while fading / growing / swarming
struct SwarmCell { int x, y; char c, color; };
std::vector<SwarmCell> swarmCells(const Game& g);  // Swarm entrance: the boss's cells flying in
std::vector<SwarmCell> spiderLegCells(const Game& g);  // the boss's spider legs (just for show)
int screenShake(const Game& g);  // sideways jolt of the whole field this update (-1, 0, 1)
