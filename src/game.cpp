// The game itself: spawning, moving, shooting, collisions, powerups.
#include "game.h"

#include <algorithm>
#include <iterator>
#include <random>

#include "clouds.h"
#include "config.h"
#include "terminal.h"

static std::mt19937 g_rng(std::random_device{}());

int randInt(int lo, int hi) {
    return std::uniform_int_distribution<int>(lo, hi)(g_rng);
}

std::mt19937& rng() { return g_rng; }

// Does any solid cell of the ship touch a rock?
static bool shipHitsRock(const Game& g) {
    for (int sy = 0; sy < SHIP_H; ++sy)
        for (int sx = 0; sx < SHIP_W; ++sx) {
            if (shipCells()[sy][sx] == " ") continue;
            int x = wrap(g.px + sx, WIDTH), y = g.py + sy;
            for (const Rock& r : g.rocks)
                if (rockCovers(r, x, y)) return true;
            for (const Fragment& f : g.fragments)
                if (f.dying == 0 && f.x == x && f.y == y) return true;
        }
    return false;
}

// Do two rocks' bounding boxes overlap (with `gap` cells of space around)?
static bool rocksOverlap(const Rock& a, const Rock& b, int gap) {
    if (a.y - gap >= b.y + b.h || b.y - gap >= a.y + a.h) return false;
    return wrap(b.x - a.x, WIDTH) < a.w + gap || wrap(a.x - b.x, WIDTH) < b.w + gap;
}

// Bring a rock in from just above the top edge. Returns false if there is
// no room right now.
static bool spawnRock(Game& g, Rock& r) {
    // Pick a new random size/shape of the same kind (except on the first
    // entry, which keeps the type resetGame chose).
    if (!r.keepType) setRockType(r, &(*r.types)[randInt(0, static_cast<int>(r.types->size()) - 1)]);
    r.keepType = false;
    r.hp = r.type->hp;
    r.flash = 0;
    r.dying = 0;
    r.breaking = 0;
    r.dir = randInt(0, 1) ? 1 : -1;
    r.err = 0;
    // Pick a path by weight; it always heads down, toward the ship.
    int total = 0;
    for (const Path& p : ROCK_PATHS) total += p.weight;
    int pick = randInt(0, total - 1);
    for (const Path& p : ROCK_PATHS) {
        if (pick < p.weight) { r.vx = p.dx; r.vy = p.dy; break; }
        pick -= p.weight;
    }
    r.every = randInt(r.minEvery, r.maxEvery);  // new speed every time it appears
    r.counter = randInt(0, r.every - 1);
    r.alive = true;
    r.id = g.nextId++;

    // Try a few positions that don't touch other rocks or the ship.
    for (int tries = 0; tries < 30; ++tries) {
        r.x = randInt(0, WIDTH - 1);
        r.y = -r.h;
        bool clear = !shipHitsRock(g);
        for (const Rock& o : g.rocks)
            if (&o != &r && o.alive && rocksOverlap(r, o, 1)) clear = false;
        if (clear) return true;
    }
    r.alive = false;
    return false;
}

static Rock makeRock(const std::vector<RockType>& types, int minEvery, int maxEvery) {
    Rock r{};
    r.types = &types;
    setRockType(r, &types[randInt(0, static_cast<int>(types.size()) - 1)]);
    r.minEvery = minEvery;
    r.maxEvery = maxEvery;
    r.respawnDelay = RESPAWN_DELAY;
    r.every = randInt(minEvery, maxEvery);
    return r;
}

void resetGame(Game& g) {
    g = Game{};
    g.px = (WIDTH - SHIP_W) / 2;
    g.py = HEIGHT - SHIP_H - 2;  // start near the bottom
    // The field starts empty: every rock is waiting to come in from above
    // (see the *_FIRST_* waits). The first asteroids get one of each size,
    // so every game has the full variety.
    for (int n = 0; n < HUGE_COUNT; ++n) {
        g.rocks.push_back(makeRock(HUGE_TYPES, HUGE_MIN_EVERY, HUGE_MAX_EVERY));
        g.rocks.back().respawnDelay = HUGE_RESPAWN_DELAY;
        g.rocks.back().respawnIn = randInt(HUGE_FIRST_MIN, HUGE_FIRST_MAX);
    }
    for (int n = 0; n < ASTEROID_COUNT; ++n) {
        g.rocks.push_back(makeRock(ASTEROID_TYPES, ASTEROID_MIN_EVERY, ASTEROID_MAX_EVERY));
        setRockType(g.rocks.back(), &ASTEROID_TYPES[n % ASTEROID_TYPES.size()]);
        g.rocks.back().keepType = true;
        g.rocks.back().respawnIn = randInt(ASTEROID_FIRST_MIN, ASTEROID_FIRST_MAX);
    }
    for (int n = 0; n < PARTICLE_COUNT; ++n) {
        g.rocks.push_back(makeRock(PARTICLE_TYPES, PARTICLE_MIN_EVERY, PARTICLE_MAX_EVERY));
        g.rocks.back().respawnIn = randInt(PARTICLE_FIRST_MIN, PARTICLE_FIRST_MAX);
    }
    startStages(g);
}

// Break a destroyed asteroid into fragments flying out from its center,
// each in a different direction.
static void breakApart(Game& g, const Rock& r) {
    int cx = wrap(r.x + r.w / 2, WIDTH), cy = r.y + r.h / 2;
    std::vector<int> dirs(std::size(FRAGMENT_DIRS));
    for (size_t i = 0; i < dirs.size(); ++i) dirs[i] = static_cast<int>(i);
    std::shuffle(dirs.begin(), dirs.end(), g_rng);
    for (int n = 0; n < r.type->fragments && n < static_cast<int>(dirs.size()); ++n) {
        Fragment f{};
        f.id = g.nextId++;
        f.x = cx;
        f.y = cy;
        f.dx = FRAGMENT_DIRS[dirs[n]][0];
        f.dy = FRAGMENT_DIRS[dirs[n]][1];
        f.every = randInt(FRAGMENT_MIN_EVERY, FRAGMENT_MAX_EVERY);
        f.shape = FRAGMENT_SHAPES[randInt(0, std::size(FRAGMENT_SHAPES) - 1)];
        g.fragments.push_back(f);
    }
}


// Split a destroyed huge asteroid into big ones flying apart diagonally,
// alternating down-left and down-right.
static void splitApart(Game& g, const Rock& parent) {
    const RockType* big = &ASTEROID_TYPES.back();
    int n = parent.type->splitInto;
    for (int k = 0; k < n; ++k) {
        Rock c = makeRock(ASTEROID_TYPES, ASTEROID_MIN_EVERY, ASTEROID_MAX_EVERY);
        c.id = g.nextId++;
        setRockType(c, big);
        c.dir = (k % 2 == 0) ? -1 : 1;
        c.vx = 1;
        c.vy = 1;
        // Start where the halves are at the end of the breaking animation:
        // left piece at its left edge, right piece at its right edge.
        int frameW = static_cast<int>(std::string(HUGE_BREAK.back().shape[0]).size());
        int left = parent.x - (frameW - parent.w) / 2;
        int span = frameW - c.w;
        c.x = wrap(left + (n > 1 ? span * k / (n - 1) : span / 2), WIDTH);
        c.y = parent.y + (parent.h - c.h) / 2;
        c.hp = big->hp;
        c.alive = true;
        c.temporary = true;
        g.rocks.push_back(c);
    }
}

// If something covers (x, y), damage it and return its id (0 if nothing was
// hit): rocks and fragments here, enemies in hitEnemyAt (the boss only if
// `hitBoss`). Things whose id is in `skip` are ignored.
static int hitAt(Game& g, int x, int y, const std::vector<int>* skip = nullptr, int damage = 1,
                 bool hitBoss = true) {
    auto skipped = [&](int id) {
        return skip && std::find(skip->begin(), skip->end(), id) != skip->end();
    };
    for (Rock& r : g.rocks) {
        if (!rockCovers(r, x, y) || skipped(r.id)) continue;
        int id = r.id;
        r.flash = HIT_FLASH;
        r.hp -= damage;
        if (r.hp <= 0) {
            g.score += r.type->points;
            if (r.type->splitInto > 0) {
                // Huge asteroid: plays the breaking animation, then splits
                // into big ones (see updateRocks).
                r.breaking = 1;
            } else {
                // Asteroid / particle: flashes white for a moment, then
                // vanishes (an asteroid bursts into fragments then).
                r.dying = DESTROY_FLASH;
            }
        }
        return id;
    }
    for (Fragment& f : g.fragments) {
        if (f.dying == 0 && f.x == x && f.y == y && !skipped(f.id)) {
            g.score += FRAGMENT_POINTS;
            f.dying = DESTROY_FLASH;  // flash white, then vanish
            return f.id;
        }
    }
    return hitEnemyAt(g, x, y, skip, damage, hitBoss);
}

// Shield powerup: whatever touches it is destroyed (bosses aren't touched).
static void shieldSweep(Game& g) {
    if (powerLeft(g, Power::Shield) <= 0 || g.explodeTime >= 0 || g.py == 0) return;
    int y = g.py - 1;
    for (int dx = SHIELD_LEFT; dx <= SHIELD_RIGHT; ++dx) {
        int x = wrap(g.px + dx, WIDTH);
        for (int n = 0; n < 8 && hitAt(g, x, y, nullptr, 1000, false); ++n) {}  // all that's there
        g.enemyShots.erase(std::remove_if(g.enemyShots.begin(), g.enemyShots.end(),
                                          [&](const EnemyShot& s) {
                                              return std::lround(s.x) == x && std::lround(s.y) == y;
                                          }),
                           g.enemyShots.end());
    }
}

// Normal bullets that touch something damage it and disappear; piercing
// bullets damage it once and keep flying.
static void bulletCollisions(Game& g) {
    g.bullets.erase(std::remove_if(g.bullets.begin(), g.bullets.end(),
                                   [&](Bullet& b) {
                                       if (!b.pierce) return hitAt(g, b.x, b.y, nullptr, b.damage) != 0;
                                       if (int id = hitAt(g, b.x, b.y, &b.hit, b.damage))
                                           b.hit.push_back(id);
                                       return false;
                                   }),
                    g.bullets.end());
}

// Does the ship touch this powerup (the letter or its box)?
static bool shipTouches(const Game& g, const Powerup& p) {
    for (int sy = 0; sy < SHIP_H; ++sy)
        for (int sx = 0; sx < SHIP_W; ++sx) {
            if (shipCells()[sy][sx] == " ") continue;
            const BoxShape& box = powerupBox();
            // Position relative to the box's top-left corner (wrap-aware).
            int dx = wrap(g.px + sx - (p.x - box.letterX), WIDTH);
            int dy = g.py + sy - (p.y - box.letterY);
            if (dx < box.w && dy >= 0 && dy < box.h) return true;
        }
    return false;
}

// Pick up powerups the ship touches; drop those that fell off the bottom.
static void collectPowerups(Game& g) {
    g.powerups.erase(std::remove_if(g.powerups.begin(), g.powerups.end(),
                                    [&](const Powerup& p) {
                                        if (shipTouches(g, p)) {
                                            g.pickups.push_back({p.type, p.x, p.y, 0});
                                            g.powerTime[static_cast<int>(p.type->power)] = POWERUP_DURATION;
                                            return true;
                                        }
                                        // gone when the whole box is off the bottom
                                        return p.y - powerupBox().letterY >= HEIGHT;
                                    }),
                     g.powerups.end());
}

// Powerups: appear now and then at the top, fall fast, picked up by the ship.
static void updatePowerups(Game& g) {
    for (int& left : g.powerTime)
        if (left > 0) --left;

    if (--g.powerupWait <= 0) {
        g.powerupWait = randInt(POWERUP_MIN_WAIT, POWERUP_MAX_WAIT);
        // Any kind, except those banned during this boss's fight.
        std::vector<const PowerupType*> kinds;
        for (const PowerupType& t : POWERUP_TYPES) {
            bool banned = false;
            if (g.part == StagePart::Boss && g.boss.active)
                for (const PowerupBan& ban : POWERUP_BANS)
                    banned |= ban.power == t.power && ban.design == g.boss.type->design &&
                              ban.isFinal == g.boss.type->isFinal;
            if (!banned) kinds.push_back(&t);
        }
        // Starts with its box just above the top edge.
        int y = -(powerupBox().h - powerupBox().letterY);
        if (!kinds.empty())
            g.powerups.push_back({kinds[randInt(0, static_cast<int>(kinds.size()) - 1)], randInt(0, WIDTH - 1), y, 0});
    }
    const BoxShape& box = powerupBox();
    for (Powerup& p : g.powerups)
        if (++p.counter >= POWERUP_EVERY) {
            p.counter = 0;
            ++p.y;
            // Dust left in the row just above the box.
            for (int n = randInt(POWERUP_DUST_MIN, POWERUP_DUST_MAX); n > 0; --n)
                g.dust.push_back({static_cast<double>(p.x - box.letterX + randInt(0, box.w - 1)),
                                  static_cast<double>(p.y - box.letterY - 1), randInt(-2, 2) * 0.01, 0,
                                  randInt(POWERUP_DUST_LIFE_MIN, POWERUP_DUST_LIFE_MAX)});
        }
    for (Dust& d : g.dust) {
        ++d.age;
        d.x += d.vx;
        d.y += d.vy;
    }
    g.dust.erase(std::remove_if(g.dust.begin(), g.dust.end(), [](const Dust& d) { return d.age >= d.life; }),
                 g.dust.end());
    if (g.explodeTime < 0) collectPowerups(g);
}

// Start a new game. Keys held from before the start shouldn't count.
void startGame(Game& g, InputState& in) {
    resetGame(g);
    std::fill(std::begin(in.usedUp), std::end(in.usedUp), false);
    for (int c : {'a', 'd'})
        if (in.held[c]) in.usedUp[c] = true;
}

// Fire from just above the nose. Returns true if a bullet was fired.
bool tryShoot(Game& g, Clock::time_point now) {
    if (g.py == 0) return false;  // nose at the top edge: no room
    // The autofire powerup switches to Auto mode while it lasts.
    ShotMode mode = powerLeft(g, Power::Autofire) > 0 ? ShotMode::Auto : SHOT_MODE;
    if (mode == ShotMode::Normal && (!g.bullets.empty() || now - g.lastShot < NORMAL_COOLDOWN))
        return false;
    if (mode == ShotMode::Auto && now - g.lastShot < SHOT_COOLDOWN) return false;
    g.lastShot = now;
    Bullet b{wrap(g.px + SHIP_W / 2, WIDTH), g.py - 1, BULLET_NORMAL, BULLET_NORMAL_COLOR, false, {}};
    bool pierce = powerLeft(g, Power::Pierce) > 0, heavy = powerLeft(g, Power::Heavy) > 0;
    if (heavy) {
        b.glyph = BULLET_HEAVY;
        b.color = pierce ? BULLET_PIERCE_COLOR : BULLET_HEAVY_COLOR;
        b.damage = HEAVY_DAMAGE;
    } else if (pierce) {
        b.glyph = BULLET_PIERCE;
        b.color = BULLET_PIERCE_COLOR;
    } else if (powerLeft(g, Power::Autofire) > 0) {
        b.glyph = BULLET_AUTO;
        b.color = BULLET_AUTO_COLOR;
    }
    b.pierce = pierce;
    g.bullets.push_back(b);
    bulletCollisions(g);  // point-blank hit
    return true;
}

// Held-key mode: A/D presses and releases control the drift. Must be called
// before `held` is updated for this key.
void trackDrift(Game& g, InputState& in, const Key& k) {
    if (k.code != 'a' && k.code != 'd') return;
    int dir = k.code == 'd' ? 1 : -1;
    int other = k.code == 'd' ? 'a' : 'd';
    if (k.event == KeyEvent::Press && g.drift == -dir) {
        // Opposite direction while drifting: just stop.
        g.drift = 0;
        in.usedUp[k.code] = true;
    } else if (k.event == KeyEvent::Release) {
        // Letting go after moving: keep drifting that way
        // (unless the other direction is still being held).
        if (g.explodeTime < 0 && in.held[k.code] && !in.usedUp[k.code] && !in.drives(other))
            g.drift = dir;
        in.usedUp[k.code] = false;
    }
}

// A key going down while flying the ship.
void playerKey(Game& g, const Key& k, bool press, Clock::time_point now) {
    if (g.explodeTime >= 0) return;  // no control while exploding
    if (g_kittyKeys) {
        // Held-key mode: movement comes from held keys in updateGame. Without
        // autofire every shot needs a new press of Space.
        if (k.code == ' ' && press) tryShoot(g, now);
        return;
    }
    // Basic mode: every key press is one step / one shot.
    switch (k.code) {
        case 'w': --g.py; break;
        case 's': ++g.py; break;
        case 'a':
            if (g.drift == 1) g.drift = 0;  // stop drifting right
            else { --g.px; g.drift = -1; g.driftCounter = 1; }
            break;
        case 'd':
            if (g.drift == -1) g.drift = 0;  // stop drifting left
            else { ++g.px; g.drift = 1; g.driftCounter = 1; }
            break;
        case ' ': tryShoot(g, now); break;
    }
}

// Held-key mode: move the ship according to the keys that are down.
// Returns the sideways direction the player is steering (-1, 0, +1).
static int steerShip(Game& g, const InputState& in) {
    int dx = in.drives('d') - in.drives('a');
    int dy = in.isHeld('s') - in.isHeld('w');
    if (dx == 0) {
        g.moveCounterX = 0;  // so the next press moves at once
    } else {
        if (g.moveCounterX == 0) g.px += dx;
        g.moveCounterX = (g.moveCounterX + 1) % MOVE_X_EVERY;
    }
    if (dy == 0) {
        g.moveCounterY = 0;
    } else {
        if (g.moveCounterY == 0) g.py += dy;
        g.moveCounterY = (g.moveCounterY + 1) % MOVE_Y_EVERY;
    }
    return dx;
}

// Rocks drift at their own speeds; destroyed ones come back after a while.
double rockGrowth(const Game& g) {
    if (g.test) return 1;  // boss test: as at the start
    int stages = g.stage + static_cast<int>(g.stages.size()) * (g.round - 1);
    return std::min(ROCKS_MAX_GROWTH, 1 + ROCKS_GROWTH * stages);
}

// Add rocks to the field as the game goes on (rockGrowth). New ones come in
// from above after a random wait, like the rest.
static void growRocks(Game& g) {
    double f = rockGrowth(g);
    struct Kind { const std::vector<RockType>* types; int base, minEvery, maxEvery, delay; bool roundDown; };
    const Kind kinds[] = {
        {&PARTICLE_TYPES, PARTICLE_COUNT, PARTICLE_MIN_EVERY, PARTICLE_MAX_EVERY, RESPAWN_DELAY, false},
        {&ASTEROID_TYPES, ASTEROID_COUNT, ASTEROID_MIN_EVERY, ASTEROID_MAX_EVERY, RESPAWN_DELAY, false},
        {&HUGE_TYPES, HUGE_COUNT, HUGE_MIN_EVERY, HUGE_MAX_EVERY, HUGE_RESPAWN_DELAY, true},
    };
    for (const Kind& k : kinds) {
        int want = k.roundDown ? static_cast<int>(k.base * f + 1e-9) : static_cast<int>(std::lround(k.base * f));
        int have = 0;
        for (const Rock& r : g.rocks) have += r.types == k.types && !r.temporary;
        for (; have < want; ++have) {
            g.rocks.push_back(makeRock(*k.types, k.minEvery, k.maxEvery));
            g.rocks.back().respawnDelay = k.delay;
            g.rocks.back().respawnIn = randInt(ROCKS_RETURN_MIN, ROCKS_RETURN_MAX);
        }
    }
}

static void updateRocks(Game& g) {
    growRocks(g);
    std::vector<Rock> splitting;  // huge ones done breaking (split after the loop,
                                  // since adding rocks while looping isn't safe)
    for (Rock& r : g.rocks) {
        if (!r.alive) {
            if (r.temporary) continue;  // removed below
            if (g.test && g.testBossOnly && !g.testRocks) continue;  // boss test, boss only, rocks off
            if (rocksHeldBack(g)) continue;  // clearing the field for a boss's entrance
            if (g.part == StagePart::Boss) {
                // Boss fight: no huge ones, and only a few rocks at a time.
                if (r.types == &HUGE_TYPES) continue;
                int alive = 0;
                for (const Rock& o : g.rocks) alive += o.alive;
                if (alive >= std::lround(BOSS_FIGHT_ROCKS * rockGrowth(g))) continue;
            }
            if (--r.respawnIn <= 0 && !spawnRock(g, r)) r.respawnIn = 10;
            continue;
        }
        if (r.flash > 0) --r.flash;
        if (r.dying > 0) {
            // Destroyed: stays put while flashing white, then vanishes;
            // an asteroid bursts into fragments.
            if (--r.dying == 0) {
                r.alive = false;
                r.respawnIn = r.respawnDelay;
                if (r.type->fragments > 0) breakApart(g, r);
            }
            continue;
        }
        if (r.breaking > 0) {
            // Huge asteroid breaking: stays put until the animation ends.
            if (++r.breaking > HUGE_BREAK_FRAME_EVERY * static_cast<int>(HUGE_BREAK.size())) {
                r.breaking = 0;
                r.alive = false;
                r.respawnIn = r.respawnDelay;
                splitting.push_back(r);
            }
            continue;
        }
        if (++r.counter >= r.every) {
            r.counter = 0;
            stepAlong(r.x, r.y, r.vx * r.dir, r.vy, r.err);
            r.x = wrap(r.x, WIDTH);
            // Fell off the bottom: it comes back later from the top.
            if (r.y >= HEIGHT) {
                r.alive = false;
                r.respawnIn = r.respawnDelay;
            }
        }
    }
    for (const Rock& parent : splitting) splitApart(g, parent);
    // Pieces from a split don't come back once they're gone.
    g.rocks.erase(std::remove_if(g.rocks.begin(), g.rocks.end(),
                                 [](const Rock& r) { return r.temporary && !r.alive; }),
                  g.rocks.end());
}

// Rocks that touch the boss shatter (no points), as if shot, but the boss
// takes no damage. Their fragments fly out from behind it (fragments pass
// behind the boss).
static void rocksHitBoss(Game& g) {
    if (!g.boss.active || g.boss.entering > 0) return;  // while it comes in they pass behind it
    for (Rock& r : g.rocks) {
        if (!r.alive || r.dying > 0 || r.breaking > 0) continue;
        bool touches = false;
        for (int ry = 0; ry < r.h && !touches; ++ry)
            for (int rx = 0; rx < r.w && !touches; ++rx)
                touches = r.type->shape[ry][rx] != ' ' && bossCovers(g.boss, wrap(r.x + rx, WIDTH), r.y + ry);
        if (!touches) continue;
        r.flash = HIT_FLASH;
        if (r.type->splitInto > 0) r.breaking = 1;  // a huge one still splits
        else r.dying = DESTROY_FLASH;  // an asteroid bursts into fragments
    }
}

// Fragments fly outward and vanish when they leave the screen.
// Hit fragments stay put while flashing white, then vanish.
static void updateFragments(Game& g) {
    for (Fragment& f : g.fragments) {
        if (f.dying > 0) {
            if (--f.dying == 0) f.gone = true;
        } else if (++f.counter >= f.every) {
            f.counter = 0;
            stepFragment(f);
        }
    }
    g.fragments.erase(std::remove_if(g.fragments.begin(), g.fragments.end(),
                                     [](const Fragment& f) {
                                         return f.gone || f.x < 0 || f.x >= WIDTH || f.y < 0 ||
                                                f.y >= HEIGHT;
                                     }),
                      g.fragments.end());
}

// Bullets move 1 cell up and disappear at the top.
static void updateBullets(Game& g) {
    for (Bullet& b : g.bullets) --b.y;
    g.bullets.erase(std::remove_if(g.bullets.begin(), g.bullets.end(),
                                   [](const Bullet& b) { return b.y < 0; }),
                    g.bullets.end());
}

// One game update (every TICK), while the game isn't over.
int powerLeft(const Game& g, Power power) {
    return g.powerTime[static_cast<int>(power)];
}

// The ship's exhaust: specks under it while it thrusts.
static void shipExhaust(Game& g, const InputState& in) {
    bool thrust = in.isHeld('w') || g.py < g.lastPy;
    g.lastPy = g.py;
    if (!thrust || g.explodeTime >= 0 || g.over || randInt(0, 999) >= EXHAUST_CHANCE * 1000) return;
    g.dust.push_back({static_cast<double>(g.px + SHIP_W / 2 + randInt(-1, 1)), static_cast<double>(g.py + SHIP_H),
                      randInt(-2, 2) * 0.01, 0, randInt(EXHAUST_LIFE_MIN, EXHAUST_LIFE_MAX), EXHAUST_FALL});
}

void updateGame(Game& g, const InputState& in) {
    ++g.time;
    // The sky fades toward the look of the current stage.
    g.cloudLevel += std::clamp(cloudTarget(g) - g.cloudLevel, -CLOUD_FADE_OUT, CLOUD_FADE);
    g.cloudDrift += cloudSpeed(g.cloudLevel);
    // Pickup bursts play out and disappear.
    for (PickupEffect& e : g.pickups) ++e.time;
    int burstTime = PICKUP_FRAME_EVERY * static_cast<int>(PICKUP_BURST.size());
    g.pickups.erase(std::remove_if(g.pickups.begin(), g.pickups.end(),
                                   [&](const PickupEffect& e) { return e.time >= burstTime; }),
                    g.pickups.end());

    int dx = 0;
    if (g_kittyKeys && g.explodeTime < 0) dx = steerShip(g, in);

    // Drift sideways when no left/right key is driving the ship.
    if (dx != 0 || g.drift == 0 || g.explodeTime >= 0) {
        g.driftCounter = 1;  // first drift step comes a bit after letting go
    } else {
        if (g.driftCounter == 0) g.px += g.drift;
        g.driftCounter = (g.driftCounter + 1) % DRIFT_EVERY;
    }

    // Explosion plays out, then the game is over.
    if (g.explodeTime >= 0 &&
        ++g.explodeTime >= EXPLOSION_FRAME_EVERY * static_cast<int>(EXPLOSION.size()))
        g.over = true;

    updateRocks(g);
    updateFragments(g);
    updateEnemies(g);
    rocksHitBoss(g);
    shieldSweep(g);       // something may have moved into the shield
    bulletCollisions(g);  // a rock may have moved onto a bullet
    updateBullets(g);
    bulletCollisions(g);  // a bullet may have moved into a rock
    updatePowerups(g);
    shipExhaust(g, in);
}

// After input or an update: keep the ship in the field, pick up powerups,
// and check for a crash.
void settle(Game& g) {
    // Wrap around the left/right edges; stop at the top and bottom.
    g.px = wrap(g.px, WIDTH);
    g.py = std::clamp(g.py, 0, HEIGHT - SHIP_H);
    if (g.over || g.explodeTime >= 0) return;
    collectPowerups(g);
    shieldSweep(g);  // the ship may have moved the shield into something
    // Crashing into a rock blows up the ship.
    if (!g.invincible && (shipHitsRock(g) || shipHitsEnemy(g))) {
        g.explodeTime = 0;
        g.drift = 0;
    }
}
