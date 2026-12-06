// Enemies: the stage order, waves of small ships, bosses and their movement
// patterns, enemy shots. The designs are in designs.h, the tuning in config.h.
#include <algorithm>
#include <cmath>
#include <cstring>
#include <numeric>

#include "config.h"
#include "game.h"

constexpr double PI = 3.14159265358979;

// ---- Looks and shapes ----

static int designWidth(const Design& d) {
    size_t w = 0;
    for (const char* r : d.rows) w = std::max(w, std::strlen(r));
    return static_cast<int>(w);
}
static int designHeight(const Design& d) { return static_cast<int>(d.rows.size()); }

const Design& bossLook(const Boss& b) {
    static const std::vector<Design>* const regular[] = {&BOSSES, &BOSSES_DAMAGED, &BOSSES_WRECKED};
    static const std::vector<Design>* const finals[] = {&SUPER_BOSSES, &SUPER_DAMAGED, &SUPER_WRECKED};
    int look = std::min(b.phase, 2);
    return (*(b.type->isFinal ? finals : regular)[look])[b.type->design];
}

const Design& enemyLook(const Enemy& e) {
    return e.hp < MINION_STATS[e.kind].hp ? MINIONS_DAMAGED[e.kind] : MINIONS[e.kind];
}

// The same number for the same cell every time (for fading in and out).
static double cellHash(int a, int b) { return (damageHash(a, b, 0) % 10000) / 10000.0; }

// Is this cell of the boss there (drawn, can be hit, can hit the ship)?
// Not all of it is while it fades (Dissolve, Teleport), grows (Grow) or is
// still flying in as a swarm of dots (Swarm, drawn separately).
bool bossCellVisible(const Boss& b, int rx, int ry) {
    if (b.entering > 0 && b.dying == 0) {
        if (b.type->entrance == Entrance::Swarm) return false;
        if (b.type->entrance == Entrance::Grow) {
            // From the middle out (cells are tall: sideways distance counts half).
            const Design& d = bossLook(b);
            double w = 0;
            for (const char* r : d.rows) w = std::max(w, static_cast<double>(std::strlen(r)));
            double cx = (w - 1) / 2, cy = (d.rows.size() - 1) / 2.0, maxD = std::hypot(cx / 2, cy);
            return std::hypot((rx - cx) / 2, ry - cy) <= (b.entranceP * 1.4 - 0.2) * maxD;
        }
    }
    return b.visible >= 1 || cellHash(rx, ry) < b.visible;
}

// Does the design, with its top-left corner at (ox, oy), have a solid cell at (x, y)?
static bool designCovers(const Design& d, int ox, int oy, int x, int y) {
    int ry = y - oy, rx = x - ox;
    if (ry < 0 || ry >= designHeight(d) || rx < 0) return false;
    const char* row = d.rows[ry];
    return rx < static_cast<int>(std::strlen(row)) && row[rx] != ' ';
}

static int ix(double v) { return static_cast<int>(std::lround(v)); }

static bool enemyCovers(const Enemy& e, int x, int y) {
    return e.dying == 0 && designCovers(enemyLook(e), ix(e.x), ix(e.y), x, y);
}

// Which tentacle has a segment at (x, y), or -1.
static int tentacleAt(const Boss& b, int x, int y) {
    for (const TentacleCell& c : b.tentacleCells)
        if (c.x == x && c.y == y) return c.tentacle;
    return -1;
}

// A snake boss (Pattern::Snake): its body is made of bodyCells.
static bool isSnake(const Boss& b) { return b.type->phases[0].pattern == Pattern::Snake; }

// The body only (without tentacles).
static bool bodyCovers(const Boss& b, int x, int y) {
    if (!b.active || b.dying > 0) return false;
    if (isSnake(b)) {
        for (const BodyCell& c : b.bodyCells)
            if (c.x == x && c.y == y) return true;
        return false;
    }
    int row = b.type->tentacles.row;
    if (row >= 0 && y - ix(b.y) >= row) return false;  // the resting tentacles aren't there
    if (!designCovers(bossLook(b), ix(b.x), ix(b.y), x, y)) return false;
    return bossCellVisible(b, x - ix(b.x), y - ix(b.y));
}

bool bossCovers(const Boss& b, int x, int y) {
    if (!b.active || b.dying > 0) return false;
    return bodyCovers(b, x, y) || tentacleAt(b, x, y) >= 0;
}

// ---- Stages ----

static int waveGoal(const Game& g) {
    return g.stages[g.stage]->isFinal ? FINAL_WAVE_KILLS : WAVE_KILLS;
}

// The small ships of this stage: the boss's own, or before (and during) a
// final boss those of the bosses beaten just before it.
static std::vector<int> stageMinions(const Game& g) {
    const BossType* t = g.stages[g.stage];
    if (!t->isFinal) return {t->design};
    std::vector<int> kinds;
    for (int k = g.stage - 1; k >= 0 && !g.stages[k]->isFinal; --k) kinds.push_back(g.stages[k]->design);
    if (kinds.empty()) kinds.push_back(0);
    return kinds;
}

static void beginWave(Game& g) {
    g.part = StagePart::Wave;
    g.waveKills = 0;
    g.waveSpawnIn = WAVE_FIRST_WAIT;
}

// A new round: every boss once, in a new random order, a final boss after
// every BOSSES_PER_FINAL of them.
static void shuffleStages(Game& g) {
    std::vector<int> bosses(BOSS_TYPES.size()), finals(FINAL_TYPES.size());
    std::iota(bosses.begin(), bosses.end(), 0);
    std::iota(finals.begin(), finals.end(), 0);
    std::shuffle(bosses.begin(), bosses.end(), rng());
    std::shuffle(finals.begin(), finals.end(), rng());
    g.stages.clear();
    size_t b = 0;
    for (int f : finals) {
        for (int k = 0; k < BOSSES_PER_FINAL && b < bosses.size(); ++k) g.stages.push_back(&BOSS_TYPES[bosses[b++]]);
        g.stages.push_back(&FINAL_TYPES[f]);
    }
    while (b < bosses.size()) g.stages.push_back(&BOSS_TYPES[bosses[b++]]);  // if the counts don't match up
    g.stage = 0;
}

void startStages(Game& g) {
    shuffleStages(g);
    beginWave(g);
}

static void startBoss(Game& g);

// Boss test: a single stage with the chosen boss. A final boss gets three
// random bosses before it (not played), whose small ships it uses.
void startStageBoss(Game& g, int stage) {
    g.stage = std::clamp(stage, 0, static_cast<int>(g.stages.size()) - 1);
    beginWave(g);
    g.enemies.clear();
    startBoss(g);
}

void startTestStage(Game& g, int boss, bool bossOnly, bool rocks) {
    g.test = true;
    g.testBoss = boss;
    g.testBossOnly = bossOnly;
    g.testRocks = rocks;
    g.stages.clear();
    int regular = static_cast<int>(BOSS_TYPES.size());
    if (boss < regular) {
        g.stages.push_back(&BOSS_TYPES[boss]);
    } else {
        std::vector<int> bosses(regular);
        std::iota(bosses.begin(), bosses.end(), 0);
        std::shuffle(bosses.begin(), bosses.end(), rng());
        for (int k = 0; k < BOSSES_PER_FINAL; ++k) g.stages.push_back(&BOSS_TYPES[bosses[k]]);
        g.stages.push_back(&FINAL_TYPES[boss - regular]);
    }
    g.stage = static_cast<int>(g.stages.size()) - 1;
    beginWave(g);
    if (bossOnly) startBoss(g);
}

// ---- Small ships ----

static bool hasGun(const Design& d) {
    for (const char* r : d.rows)
        if (std::strpbrk(r, "Vv!'")) return true;
    return false;
}

static void addEnemy(Game& g, int kind, MinionMove move, double x, double y, bool fromBoss) {
    Enemy e{};
    e.kind = kind;
    e.move = move;
    e.x = e.baseX = x;
    e.y = y;
    e.hp = MINION_STATS[kind].hp;
    e.id = g.nextId++;
    e.shootIn = randInt(ENEMY_SHOOT_MIN / 2, ENEMY_SHOOT_MAX);
    e.fromBoss = fromBoss;
    e.angle = PI / 2;
    g.enemies.push_back(e);
}

// Guns ('V' 'v' '!' '\'') fire a shot from the cell below them.
static void fireGuns(Game& g, const std::vector<std::string>& rows, int ox, int oy) {
    for (int ry = 0; ry < static_cast<int>(rows.size()); ++ry)
        for (int rx = 0; rx < static_cast<int>(rows[ry].size()); ++rx)
            if (std::strchr("Vv!'", rows[ry][rx]) && oy + ry + 1 >= 0)
                g.enemyShots.push_back({static_cast<double>(ox + rx), static_cast<double>(oy + ry + 1)});
}

static std::vector<std::string> rowsOf(const Design& d) { return {d.rows.begin(), d.rows.end()}; }

// Does a heavy shell have a solid cell at (x, y)?
static bool shellCovers(const HeavyShell& s, int x, int y) {
    if (s.hp <= 0) return false;  // shot down (removed on the next update)
    int rx = x - ix(s.x), ry = y - ix(s.y);
    if (ry < 0 || ry >= static_cast<int>(HEAVY_SHELL.size()) || rx < 0) return false;
    const char* row = HEAVY_SHELL[ry];
    return rx < static_cast<int>(std::strlen(row)) && row[rx] != ' ';
}

static void updateHeavyShells(Game& g) {
    for (HeavyShell& s : g.heavyShells) {
        if (s.flash > 0) --s.flash;
        s.y += HEAVY_SHELL_SPEED;
        if (s.emerging) {  // out once no part is behind the hull
            bool behind = false;
            for (int ry = 0; ry < static_cast<int>(HEAVY_SHELL.size()); ++ry)
                for (int rx = 0; HEAVY_SHELL[ry][rx]; ++rx)
                    behind |= HEAVY_SHELL[ry][rx] != ' ' && bodyCovers(g.boss, ix(s.x) + rx, ix(s.y) + ry);
            s.emerging = behind;
        }
    }
    g.heavyShells.erase(std::remove_if(g.heavyShells.begin(), g.heavyShells.end(),
                                       [](const HeavyShell& s) { return s.hp <= 0 || s.y >= HEIGHT; }),
                        g.heavyShells.end());
}

// Ships with engines leave dust behind them (opposite to where they're
// going), like the falling powerups.
static void leaveTrail(Game& g, Enemy& e, const Design& look, double dx, double dy) {
    bool engine = false;
    for (const char* name : TRAIL_SHIPS) engine |= std::strcmp(name, look.name) == 0;
    double len = std::hypot(dx, dy * 2);  // a row is about two columns tall
    if (!engine || len <= 0) return;
    for (e.trail += len; e.trail >= TRAIL_EVERY; e.trail -= TRAIL_EVERY) {
        double ux = dx / len, uy = dy * 2 / len;
        double w = designWidth(look), h = designHeight(look);
        double x = e.x + w / 2 - ux * (w / 2 + 0.5) + randInt(-1, 1) * std::abs(uy);
        double y = e.y + h / 2 - uy * (h / 2 + 0.5);
        g.dust.push_back({x - 0.5, y - 0.5, randInt(-2, 2) * 0.01, 0,
                          randInt(POWERUP_DUST_LIFE_MIN, POWERUP_DUST_LIFE_MAX)});
    }
}

static void updateSmallShips(Game& g) {
    double shipX = g.px + SHIP_W / 2.0;
    const Boss& b = g.boss;
    for (Enemy& e : g.enemies) {
        if (e.flash > 0) --e.flash;
        if (e.dying > 0) {
            --e.dying;
            continue;
        }
        ++e.age;
        double oldX = e.x, oldY = e.y;
        if (e.popVx != 0) {  // popping out sideways, slowing down
            e.x += e.popVx;
            e.baseX += e.popVx;
            e.popVx *= 0.9;
            if (std::abs(e.popVx) < 0.05) e.popVx = 0;
        }
        const Design& look = enemyLook(e);
        double w = designWidth(look);
        double cx = e.x + w / 2;
        switch (e.move) {
            case MinionMove::Orbit:
                if (e.fromBoss && b.active && b.dying == 0 && e.age < 120) {
                    // Circle the boss a couple of times...
                    const Design& bl = bossLook(b);
                    double rx = designWidth(bl) / 2.0 + 4, ry = designHeight(bl) / 2.0 + 2;
                    e.angle += 0.07;
                    e.x = b.x + designWidth(bl) / 2.0 + rx * std::cos(e.angle) - w / 2;
                    e.y = b.y + designHeight(bl) / 2.0 + ry * std::sin(e.angle);
                } else {
                    // ...then dive at the ship.
                    e.vx = std::clamp(e.vx + (shipX > cx ? 0.03 : -0.03), -0.5, 0.5);
                    e.x += e.vx;
                    e.y += ENEMY_SPEED * 2;
                }
                break;
            case MinionMove::Zigzag:
                e.y += ENEMY_SPEED;
                e.x = e.baseX + 6 * std::sin(e.age * 0.08);
                break;
            case MinionMove::Homing:
                e.y += ENEMY_SPEED;
                e.vx = std::clamp(e.vx + (shipX > cx ? 0.02 : -0.02), -0.4, 0.4);
                e.x += e.vx;
                break;
            case MinionMove::Straight:
                e.y += ENEMY_SPEED;
                break;
        }
        e.x = std::clamp(e.x, 0.0, WIDTH - w);
        leaveTrail(g, e, look, e.x - oldX, e.y - oldY);
        if (hasGun(look) && --e.shootIn <= 0 && e.y >= 0) {
            e.shootIn = randInt(ENEMY_SHOOT_MIN, ENEMY_SHOOT_MAX);
            fireGuns(g, rowsOf(look), ix(e.x), ix(e.y));
        }
    }
    g.enemies.erase(std::remove_if(g.enemies.begin(), g.enemies.end(),
                                   [](const Enemy& e) { return (e.dying == 0 && e.hp <= 0) || e.y >= HEIGHT; }),
                    g.enemies.end());
}

// ---- Bosses ----

static double easeOut(double p) { return 1 - (1 - p) * (1 - p); }
static double lerp(double a, double b, double p) { return a + (b - a) * p; }

// Where the boss is `p` (0..1) into its entrance. It ends at the middle of
// the top, where its movement pattern starts.
static void entrancePose(Boss& b, double p) {
    const Design& d = bossLook(b);
    int w = designWidth(d), h = designHeight(d);
    double hx = (WIDTH - w) / 2.0, hy = BOSS_TOP;
    b.entranceP = p;
    b.x = hx, b.y = hy;
    b.visible = 1;
    switch (b.type->entrance) {
        case Entrance::Descend: b.y = lerp(-h, hy, easeOut(p)); break;
        case Entrance::SlideLeft: {
            double steps = std::floor(p * 8) + std::min(1.0, std::fmod(p * 8, 1.0) * 2);
            b.x = lerp(-w, hx, std::min(1.0, steps / 8));  // in bursts: move, pause, move...
            break;
        }
        case Entrance::SlideRight: b.x = lerp(WIDTH, hx, easeOut(p)); break;
        case Entrance::Dissolve: b.visible = std::min(1.0, p * 1.15); break;
        case Entrance::Swarm: break;  // the dots are drawn by swarmCells
        case Entrance::Stomp: {
            int step = std::min(3, static_cast<int>(p * 4));  // 4 heavy steps
            double within = p >= 1 ? 1 : std::fmod(p * 4, 1.0);
            double from = lerp(-h, hy, step / 4.0), to = lerp(-h, hy, (step + 1) / 4.0);
            b.y = lerp(from, to, std::min(1.0, within * 4));  // quick drop, then wait
            break;
        }
        case Entrance::Swoop: {
            // A curve: from the top-left corner, low on the right, then home.
            double q = easeOut(p), cx = WIDTH * 0.85, cy = HEIGHT * 0.45;
            b.x = (1 - q) * (1 - q) * (-w) + 2 * (1 - q) * q * cx + q * q * hx;
            b.y = (1 - q) * (1 - q) * (-h) + 2 * (1 - q) * q * cy + q * q * hy;
            break;
        }
        case Entrance::Crawl: b.x = lerp(-w, hx, p); break;  // steady, legs wiggling
        case Entrance::Grow: break;  // see bossCellVisible
    }
}

static void startBoss(Game& g) {
    Boss& b = g.boss;
    b = Boss{};
    b.type = g.stages[g.stage];
    b.active = true;
    b.hp = b.type->hp;
    b.id = g.nextId++;
    b.entering = b.type->isFinal ? FINAL_ENTRANCE : BOSS_ENTRANCE;
    entrancePose(b, 0);
    if (isSnake(b)) {
        // Off the left edge, stretched out along the top row.
        b.headX = -1, b.headY = BOSS_TOP, b.heading = 0;
        for (int x = -60; x <= -1; ++x) b.trail.push_back({x, BOSS_TOP, false});
    }
    b.prevX = b.x;
    for (int len : b.type->tentacles.lengths) {
        b.tentacleLen.push_back(len);
        b.tentacleMin.push_back(randInt(TENTACLE_MIN_SHORTEST, TENTACLE_MIN_LONGEST));
        b.tentacleHits.push_back(0);
        b.tentacleFlash.push_back(0);
    }
    g.part = StagePart::Boss;
}

std::vector<SwarmCell> swarmCells(const Game& g) {
    const Boss& b = g.boss;
    std::vector<SwarmCell> cells;
    if (!b.active || b.entering == 0 || b.dying > 0 || b.type->entrance != Entrance::Swarm) return cells;
    const Design& d = bossLook(b);
    double p = b.entranceP;
    for (int ry = 0; ry < designHeight(d); ++ry)
        for (int rx = 0; d.rows[ry][rx]; ++rx) {
            char c = d.rows[ry][rx];
            if (c == ' ') continue;
            // Each cell comes from its own spot on the edge of the field and
            // arrives at its own time.
            double arrive = 0.45 + 0.5 * (damageHash(rx, ry, 7) % 10000) / 10000.0;
            double q = std::min(1.0, p / arrive);
            double edge = (damageHash(rx, ry, 3) % 10000) / 10000.0 * 2 * (WIDTH + HEIGHT);
            double sx = edge < WIDTH ? edge : edge < WIDTH + HEIGHT ? WIDTH : edge < 2 * WIDTH + HEIGHT ? edge - WIDTH - HEIGHT : -1;
            double sy = edge < WIDTH ? -1 : edge < WIDTH + HEIGHT ? edge - WIDTH : edge < 2 * WIDTH + HEIGHT ? HEIGHT : edge - 2 * WIDTH - HEIGHT;
            cells.push_back({ix(lerp(sx, b.x + rx, easeOut(q))), ix(lerp(sy, b.y + ry, easeOut(q))),
                             q < 1 ? '.' : c, q < 1 ? d.body : colorFor(d, c)});
        }
    return cells;
}

int screenShake(const Game& g) {
    const Boss& b = g.boss;
    if (!b.active) return 0;
    int jolt = g.time % 2 ? 1 : -1;
    if (b.dying > 0) return b.dying < 25 ? jolt : 0;  // blowing up
    if (b.entering > 0) {
        if (b.type->entrance != Entrance::Stomp) return 0;
        double within = std::fmod(b.entranceP * 4, 1.0);  // landing a step
        return within > 0.25 && within < 0.4 ? jolt : 0;
    }
    if (b.phaseFlash > 0) return jolt;  // a new phase
    const BossPhase& ph = b.type->phases[b.phase];
    if (ph.pattern == Pattern::Stomper) {  // stomping forward
        double f = std::fmod(b.phaseTime * ph.speed, 160.0);
        return f >= 105 && f < 112 ? jolt : 0;
    }
    return 0;
}

// Spider legs (BossType::legs): how far unfolded they are (0..1) right now.
// Only while it stays between teleports (every SPIDER_LEGS_EVERY-th time),
// folded again before it fades out.
// Does the boss get its legs out during stay q (between two teleports)?
static bool legsStay(const Boss& b, double q) {
    return b.type->legs && q > 0 && damageHash(static_cast<int>(q), b.id, 5) % SPIDER_LEGS_EVERY == 0;
}
// Stay f into it: legs unfold, it walks (walk 0..1), they fold, it fades.
static double legsUnfold(double f, double period) {
    double start = 20, end = period - 20;  // between fading in and fading out
    return std::clamp(std::min(f - start, end - f) / SPIDER_LEGS_UNFOLD, 0.0, 1.0);
}
static double legsWalk(double f, double period) {
    double from = 20 + SPIDER_LEGS_UNFOLD, to = period - 20 - SPIDER_LEGS_UNFOLD;
    double p = std::clamp((f - from) / (to - from), 0.0, 1.0);
    return p * p * (3 - 2 * p);  // smooth start and stop
}

// How far the legs are unfolded (0..1), and while walking which pose it's
// in (-1 = standing, else 0..3: forward, middle, back, middle).
static double legsOut(const Boss& b, int& step) {
    step = -1;
    // (No boss yet at the start of a stage: check that before its type.)
    if (!b.active || !b.type || !b.type->legs || b.entering > 0 || b.dying > 0 || b.phaseFlash > 0) return 0;
    const BossPhase& ph = b.type->phases[b.phase];
    if (ph.pattern != Pattern::Teleport) return 0;
    double period = 110, sk = b.phaseTime * ph.speed, q = std::floor(sk / period), f = std::fmod(sk, period);
    if (!legsStay(b, q)) return 0;
    double walk = legsWalk(f, period);
    if (walk > 0 && walk < 1) step = static_cast<int>(f / SPIDER_GAIT) % 4;
    return legsUnfold(f, period);
}

std::vector<SwarmCell> spiderLegCells(const Game& g) {
    std::vector<SwarmCell> cells;
    const Boss& b = g.boss;
    int pose;
    double out = legsOut(b, pose);
    if (out <= 0) return cells;
    const Design& d = bossLook(b);
    int w = designWidth(d), bx = ix(b.x), by = ix(b.y);
    int reach = static_cast<int>(std::lround(out * SPIDER_LEGS_REACH));  // columns unfolded so far
    auto mirror = [](char c) { return c == '/' ? '\\' : c == '\\' ? '/' : c; };
    // Every leg steps sideways the same way on screen: forward (1), middle,
    // back (-1), middle; each leg one pose behind the one outside it.
    static const int SWING[4] = {1, 0, -1, 0};
    for (int side = 0; side < 2; ++side)
        for (int k = 0; k < static_cast<int>(SPIDER_LEG_SET.size()); ++k) {
            const SpiderLeg& leg = SPIDER_LEG_SET[k];
            int swing = pose < 0 ? 0 : SWING[(pose + 4 - k) % 4];
            // Forward is the way it walks on screen; the right side is
            // mirrored, so there it's the other way in the leg's own columns.
            int shift = swing * SPIDER_SWING * b.walkDir * (side == 0 ? 1 : -1);
            int hipEnd = -SPIDER_LEGS_REACH;  // where the arch meets its join
            for (const LegCell& c : leg.arch)
                if (c.y == leg.hipY) hipEnd = std::max(hipEnd, c.x);
            shift = std::min(shift, leg.bodyEdge - 1 - hipEnd);  // can't go into the body
            auto add = [&](int x, int y, char ch) {
                if (-x > reach) return;  // not unfolded that far yet
                if (side == 0) cells.push_back({bx + x, by + y, ch, d.body});
                else cells.push_back({bx + w - 1 - x, by + y, mirror(ch), d.body});
            };
            for (const LegCell& c : leg.arch) add(c.x + shift, c.y, c.c);
            for (int x = hipEnd + shift + 1; x < leg.bodyEdge; ++x) add(x, leg.hipY, '_');
        }
    return cells;
}

// Where the boss's movement pattern puts it `st` updates into the phase.
static void bossTarget(Game& g, double& x, double& y) {
    Boss& b = g.boss;
    const BossPhase& ph = b.type->phases[b.phase];
    const Design& d = bossLook(b);
    int w = designWidth(d);
    double hx = (WIDTH - w) / 2.0, hy = BOSS_TOP;
    double A = (WIDTH - w) / 2.0 - 1;  // how far it can go sideways
    double sk = b.phaseTime * ph.speed;
    x = hx, y = hy;
    b.visible = 1;
    switch (ph.pattern) {
        case Pattern::Sweep:
            x = hx + A * std::sin(sk * 0.02);
            y = hy + 0.6 * std::sin(sk * 0.07);
            break;
        case Pattern::Scuttle: {
            double seg = sk / 50, q = std::floor(seg), f = seg - q;
            x = hx + A * std::sin((q + std::min(1.0, f * 2)) * 1.1);  // burst, pause
            if (static_cast<int>(q) % 4 == 3) y = hy + 5 * std::sin(PI * f);  // lunge
            break;
        }
        case Pattern::Teleport: {
            double period = 110, q = std::floor(sk / period), f = std::fmod(sk, period);
            x = hx + A * TELEPORT_REACH[std::min(b.phase, 2)] * std::sin(q * 2.4 + 1);
            if (legsStay(b, q)) {  // walks a step on its legs, toward the side with more room
                b.walkDir = x < hx ? 1 : -1;
                x += b.walkDir * SPIDER_STEP * legsWalk(f, period);
            }
            y = hy + 0.5 * std::sin(sk * 0.08);
            if (f < 15 && q > 0) b.visible = f / 15 * 1.15;            // fading in
            if (f > period - 15) b.visible = (period - f) / 15 * 1.15;  // fading out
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
            x = hx + 6 * std::sin(sk * 0.01);
            y = hy + (f < 100 ? 0 : f < 105 ? (f - 100) / 5 * 3 : f < 140 ? 3 : 3 * (1 - (f - 140) / 20));
            break;
        }
        case Pattern::Glide: {
            double period = 150, f = std::fmod(sk, period);
            x = hx + A * std::sin(sk * 0.015);
            if (f > 100) y = hy + 9 * std::sin(PI * (f - 100) / 50);  // dive
            break;
        }
        case Pattern::Snake: x = b.x, y = b.y; break;  // moved by snakeMove
        case Pattern::Spin:
            x = hx + A * 0.3 * std::sin(sk * 0.006);
            y = hy + 1 + 0.5 * std::sin(sk * 0.04);
            break;
    }
}

// The jaws (Launch::Mouth): row of the upper teeth when shut, and their
// columns. Found in the intact look; the damaged ones have them in the same
// place (even where the '>' has broken off).
struct Mouth { int row = -1, from = 0, to = 0; };
static Mouth mouthOf(const Boss& b) {
    if (b.type->launch != Launch::Mouth) return {};
    const Design& d = (b.type->isFinal ? SUPER_BOSSES : BOSSES)[b.type->design];
    for (int r = 1; r < designHeight(d); ++r) {
        std::string row = d.rows[r];
        size_t a = row.find('>'), c = a == std::string::npos ? a : row.find('<', a);
        if (c != std::string::npos) return {r, static_cast<int>(a) + 1, static_cast<int>(c) - 1};
    }
    return {};
}

// Open for a while around each launch (MOUTH_OPEN updates before and after).
static bool mouthOpen(const Boss& b) {
    if (b.entering > 0 || b.dying > 0) return false;
    int L = b.type->phases[b.phase].launchEvery;
    if (L <= 0) return false;
    int m = ((b.phaseTime - L / 2) % L + L) % L;
    return std::min(m, L - m) <= MOUTH_OPEN;
}

// The eyelid (BossType::eyelid), found in the intact look.
struct Eyelid { int lidRow = -1, lidFrom = 0, lidTo = 0, eyeRow = -1, eyeFrom = 0, eyeTo = 0; };
static Eyelid eyelidOf(const Boss& b) {
    const EyelidSpec& spec = b.type->eyelid;
    if (!spec.lid || !spec.eye) return {};
    const Design& d = (b.type->isFinal ? SUPER_BOSSES : BOSSES)[b.type->design];
    Eyelid e;
    for (int r = 0; r < designHeight(d); ++r) {
        std::string row = d.rows[r];
        size_t lid = row.find(spec.lid), eye = row.find(spec.eye);
        if (lid != std::string::npos)
            e.lidRow = r, e.lidFrom = static_cast<int>(lid) + 1,
            e.lidTo = static_cast<int>(lid + std::strlen(spec.lid)) - 2;
        if (eye != std::string::npos)
            e.eyeRow = r, e.eyeFrom = static_cast<int>(eye) + 1,
            e.eyeTo = static_cast<int>(eye + std::strlen(spec.eye)) - 2;
    }
    return e;
}

// Lid state: 0 = open, 1 = half shut (lid edge across the top), 2 = shut.
static void setLid(std::vector<std::string>& rows, const Eyelid& e, int state) {
    if (e.lidRow < 0 || state == 0) return;
    auto fill = [&](int row, int from, int to, char c) {
        if (row < 0 || row >= static_cast<int>(rows.size())) return;
        for (int x = from; x <= to && x < static_cast<int>(rows[row].size()); ++x) rows[row][x] = c;
    };
    fill(e.lidRow, e.lidFrom, e.lidTo, state == 1 ? '-' : '=');
    if (state == 2) fill(e.eyeRow, e.eyeFrom, e.eyeTo, '-');
}

// How shut the eye is right now: it blinks now and then, is shut while
// fading out / in (teleport, dissolve) and half shut just before and after.
static int lidState(const Boss& b) {
    if (b.dying > 0) return 0;
    if (b.entering > 0) {
        if (b.type->entrance != Entrance::Dissolve) return 0;
        return b.entranceP < 0.85 ? 2 : b.entranceP < 0.93 ? 1 : 0;
    }
    int m = b.phaseTime % 100, lid = m < 3 ? 1 : m < 9 ? 2 : m < 12 ? 1 : 0;
    if (b.visible < 1) return 2;
    const BossPhase& ph = b.type->phases[b.phase];
    if (ph.pattern == Pattern::Teleport) {
        double f = std::fmod(b.phaseTime * ph.speed, 110.0);
        if (f < 22 || f > 110 - 22) lid = std::max(lid, 1);  // just before / after a jump
    }
    return lid;
}

// Hangar doors ('o') in these rows, as (column, row).
static std::vector<std::pair<int, int>> hangarsIn(const std::vector<std::string>& rows) {
    std::vector<std::pair<int, int>> hangars;
    for (int ry = 0; ry < static_cast<int>(rows.size()); ++ry)
        for (int rx = 0; rx < static_cast<int>(rows[ry].size()); ++rx)
            if (rows[ry][rx] == 'o') hangars.push_back({rx, ry});
    return hangars;
}

// Updates until the boss's next heavy shell (0 = this update, -1 = none).
static int untilHeavy(const Boss& b) {
    int H = b.type->phases[b.phase].heavyEvery;
    return H > 0 ? ((H / 2 - b.phaseTime) % H + H) % H : -1;
}

// Launch::Sides: the middle row's outermost cells are the sides the ships
// come out of; the arms are the outermost runs of cells above it.
struct Sides { int row = -1, left = 0, right = 0; };
static Sides sidesOf(const std::vector<std::string>& rows) {
    Sides s;
    s.row = static_cast<int>(rows.size()) / 2;
    const std::string& r = rows[s.row];
    size_t a = r.find_first_not_of(' '), b = r.find_last_not_of(' ');
    if (a == std::string::npos) return {};
    s.left = static_cast<int>(a), s.right = static_cast<int>(b);
    return s;
}

// Which side is opening right now (0 left, 1 right), or -1: just before a
// launch (the next side) and a few updates after it (the side it came from).
static int openSide(const Boss& b) {
    if (b.type->launch != Launch::Sides || b.entering > 0 || b.dying > 0) return -1;
    int L = b.type->phases[b.phase].launchEvery;
    if (L <= 0) return -1;
    int until = ((L / 2 - b.phaseTime) % L + L) % L, since = L - until;
    if (until <= SIDE_OPEN) return b.nextSide % 2;
    if (since <= SIDE_OPEN / 2) return (b.nextSide + 1) % 2;
    return -1;
}

std::vector<std::string> bossRows(const Game& g) {
    const Boss& b = g.boss;
    const Design& d = bossLook(b);
    std::vector<std::string> rows = rowsOf(d);
    int tentacleRow = b.type->tentacles.row;
    if (tentacleRow >= 0 && tentacleRow < static_cast<int>(rows.size()))
        rows.resize(tentacleRow);  // drawn as chains instead (tentacleCells)
    Eyelid lid = eyelidOf(b);
    if (b.dying > 0) return rows;
    // Legs wiggle (Crawl / Snake): the first and last rows flip back and forth.
    bool crawler = b.entering > 0 ? b.type->entrance == Entrance::Crawl
                                  : b.type->phases[b.phase].pattern == Pattern::Snake;
    if (crawler && (g.time / 4) % 2)
        for (size_t r : {size_t(0), rows.size() - 1})
            for (char& c : rows[r])
                c = c == '/' ? '\\' : c == '\\' ? '/' : c;
    if (b.entering > 0) {
        if (lid.lidRow >= 0) {
            setLid(rows, lid, lidState(b));
            return rows;
        }
        // Dissolve: eyes shut until it's almost all there.
        if (b.type->entrance == Entrance::Dissolve && b.entranceP < 0.85)
            for (auto& r : rows)
                for (char& c : r)
                    if (c == '@' || c == 'O') c = '-';
        return rows;
    }
    const BossPhase& ph = b.type->phases[b.phase];
    double sk = b.phaseTime * ph.speed;
    if (ph.pattern == Pattern::Sweep && (b.phaseTime / 10) % 2)  // lights blink
        for (auto& r : rows) std::replace(r.begin(), r.end(), 'o', '*');
    if (ph.pattern == Pattern::Spin && static_cast<int>(sk / 5) % 2)  // the ring turns
        for (auto& r : rows)
            for (char& c : r) c = c == '-' ? '=' : c == '=' ? '-' : c;
    // The hangar door the next heavy shell comes out of blinks just before.
    {
        auto hangars = hangarsIn(rows);
        int until = untilHeavy(b);
        if (!hangars.empty() && until >= 0 && until <= HANGAR_GLOW && (g.time / 3) % 2) {
            auto [hx, hy] = hangars[b.nextHangar % hangars.size()];
            rows[hy][hx] = 'O';
        }
    }
    // Jaws open: the upper teeth move up a row, leaving a gap with a
    // glowing throat.
    // A side opening: it glows, and the arm above it flaps.
    if (int side = openSide(b); side >= 0) {
        Sides sd = sidesOf(rows);
        if (sd.row >= 0) {
            bool beat = (g.time / 3) % 2;
            rows[sd.row][side ? sd.right : sd.left] = beat ? 'O' : 'o';
            for (int r = 0; r < sd.row && beat; ++r) {
                std::string& row = rows[r];
                size_t a = side ? row.find_last_not_of(' ') : row.find_first_not_of(' ');
                if (a == std::string::npos) continue;
                // The outermost run of cells on that side.
                for (int c = static_cast<int>(a); c >= 0 && c < static_cast<int>(row.size()) && row[c] != ' ';
                     c += side ? -1 : 1)
                    row[c] = row[c] == '\\' ? '/' : row[c] == '/' ? '\\' : row[c];
            }
        }
    }
    Mouth m = mouthOf(b);
    if (m.row > 0 && m.row < static_cast<int>(rows.size()) && mouthOpen(b)) {
        std::string &up = rows[m.row - 1], &mid = rows[m.row];
        for (int c = m.from; c <= m.to && c < static_cast<int>(mid.size()); ++c) {
            if (c < static_cast<int>(up.size())) up[c] = mid[c];
            mid[c] = c == (m.from + m.to) / 2 && (g.time / 3) % 2 ? 'o' : ' ';
        }
    }
    if (ph.pattern == Pattern::Teleport) {
        // The eye ('@' or "(@)") looks toward the ship, if there's room.
        double shipX = g.px + SHIP_W / 2.0;
        for (auto& r : rows) {
            size_t at = r.find('@');
            if (at == std::string::npos) continue;
            size_t a = at, e = at;
            if (at > 0 && at + 1 < r.size() && r[at - 1] == '(' && r[at + 1] == ')') a = at - 1, e = at + 1;
            double eyeX = b.x + at;
            int dir = shipX < eyeX - 2 ? -1 : shipX > eyeX + 2 ? 1 : 0;
            if (dir < 0 && a > 0 && r[a - 1] == ' ') { r.erase(a - 1, 1); r.insert(e, " "); }
            if (dir > 0 && e + 1 < r.size() && r[e + 1] == ' ') { r.erase(e + 1, 1); r.insert(a, " "); }
            break;
        }
    }
    setLid(rows, lid, lidState(b));
    return rows;
}

// Where the tentacles' segments are now: a slow wave running down each one
// (each a bit out of step), plus `drag`: when the body moves sideways they
// trail the other way, most at the tips. A shortened tentacle keeps its
// shape, just without the tip.
static void updateTentacles(Game& g) {
    Boss& b = g.boss;
    const TentacleSet& tn = b.type->tentacles;
    b.tentacleCells.clear();
    if (tn.row < 0) return;
    // How fast the body moves sideways (teleport jumps don't count) drives a
    // springy drag, so they trail behind and swing back.
    double rawVx = b.x - b.prevX;
    b.prevX = b.x;
    if (std::abs(rawVx) > 2) rawVx = 0;
    b.vx = b.vx * 0.8 + rawVx * 0.2;
    b.dragV += (std::clamp(-b.vx * 14, -4.0, 4.0) - b.drag) * 0.06;
    b.dragV *= 0.88;
    b.drag += b.dragV;
    for (int& f : b.tentacleFlash)
        if (f > 0) --f;
    int bx = ix(b.x), by = ix(b.y);
    for (size_t i = 0; i < tn.anchors.size(); ++i) {
        int full = tn.lengths[i], prev = 0;
        for (int k = 1; k <= b.tentacleLen[i]; ++k) {
            double f = k / static_cast<double>(full);
            double x = 1.4 * std::sin(g.time * 0.05 + i * 1.3 - k * 0.45) * f + b.drag * std::pow(f, 1.5);
            int xi = std::clamp(static_cast<int>(std::lround(x)), prev - 1, prev + 1);  // stay connected
            char c = xi < prev ? '/' : xi > prev ? '\\' : '|';
            prev = xi;
            // Fading (dissolve / teleport): some segments are missing.
            if (b.visible < 1 && cellHash(static_cast<int>(i) * 31 + k, 5) >= b.visible) continue;
            b.tentacleCells.push_back({bx + tn.anchors[i] + xi, by + tn.row + k - 1, c, static_cast<int>(i)});
        }
    }
}

// ---- Snake (Pattern::Snake) ----

// The head moved: add where it is now to the trail (once per cell).
static void pushTrail(Boss& b) {
    int x = ix(b.headX), y = ix(b.headY);
    if (!b.trail.empty() && b.trail.back().x == x && b.trail.back().y == y) return;
    b.trail.push_back({x, y, std::cos(b.heading) < 0});
    if (b.trail.size() > 400) b.trail.erase(b.trail.begin(), b.trail.end() - 200);
}

// The head steers toward a spot on the other side of the screen (at a
// random height), turning at most so much per update, so it moves in curves
// and comes round in wide U-turns. In the last phase it may go lower.
static void snakeMove(Boss& b) {
    const BossPhase& ph = b.type->phases[b.phase];
    int lowest = b.phase == static_cast<int>(b.type->phases.size()) - 1 ? SNAKE_LOWEST_WRECKED : SNAKE_LOWEST;
    auto toTarget = [&](double& dx, double& dy) {
        dx = b.targetX - b.headX;
        dy = (b.targetY - b.headY) * 2;  // cells are about twice as tall as wide
    };
    double dx, dy;
    toTarget(dx, dy);
    if (--b.targetTime <= 0 || std::hypot(dx, dy) < 4) {
        bool right = b.headX < WIDTH / 2.0;
        b.targetX = right ? randInt(WIDTH * 7 / 10, WIDTH - 4) : randInt(3, WIDTH * 3 / 10);
        b.targetY = randInt(BOSS_TOP, lowest);
        b.targetTime = 600;
        toTarget(dx, dy);
    }
    double turn = SNAKE_TURN * ph.speed, v = SNAKE_SPEED * ph.speed;
    b.heading += std::clamp(std::remainder(std::atan2(dy, dx) - b.heading, 2 * PI), -turn, turn);
    b.headX = std::clamp(b.headX + std::cos(b.heading) * v, 0.0, WIDTH - 1.0);
    b.headY = std::clamp(b.headY + std::sin(b.heading) * v / 2, static_cast<double>(BOSS_TOP),
                         static_cast<double>(lowest));
    pushTrail(b);
}

static char mirrorChar(char c) {
    switch (c) {
        case '/': return '\\'; case '\\': return '/';
        case '(': return ')'; case ')': return '(';
        case '<': return '>'; case '>': return '<';
        case '[': return ']'; case ']': return '[';
        default: return c;
    }
}

// Lay the body along the trail in segments: the design is cut into
// SNAKE_SEGMENT-column blocks from the head end (the right), and block j
// sits where the head was j * SNAKE_SEGMENT steps ago, its leading edge on
// that point. A block moving left is mirrored. On a straight run that's the
// design itself; in curves the segments stay whole and spread along it.
// b.x / b.y become the top-left of it all.
static void layBody(Game& g) {
    Boss& b = g.boss;
    b.bodyCells.clear();
    if (b.trail.empty()) return;
    std::vector<std::string> rows = bossRows(g);
    int w = 0;
    for (const auto& r : rows) w = std::max(w, static_cast<int>(r.size()));
    int minX = WIDTH, minY = HEIGHT;
    int mid = static_cast<int>(rows.size()) / 2;  // the body row (legs above and below)
    for (int j = 0; j * SNAKE_SEGMENT < w; ++j) {
        int hi = w - 1 - j * SNAKE_SEGMENT, lo = std::max(0, hi - SNAKE_SEGMENT + 1);
        size_t back = std::min<size_t>(j * SNAKE_SEGMENT, b.trail.size() - 1);
        const TrailPoint& p = b.trail[b.trail.size() - 1 - back];
        for (int col = lo; col <= hi; ++col)
            for (int r = 0; r < static_cast<int>(rows.size()); ++r) {
                if (col >= static_cast<int>(rows[r].size()) || rows[r][col] == ' ') continue;
                if (j == 0 && col == w - 1 && r == mid) continue;  // the snout: drawn below
                int x = p.left ? p.x + (hi - col) : p.x - (hi - col);
                char c = p.left ? mirrorChar(rows[r][col]) : rows[r][col];
                b.bodyCells.push_back({x, p.y + r, col, r, c});
                minX = std::min(minX, x), minY = std::min(minY, p.y + r);
            }
    }
    // The snout (the head's '>') points where the head is going, in one of 8
    // directions around its eye "(@)" (2 cells left of the snout).
    if (w >= 3 && rows[mid].size() == static_cast<size_t>(w) && rows[mid][w - 1] != ' ') {
        const TrailPoint& p = b.trail.back();
        int eyeX = p.left ? p.x + 2 : p.x - 2, eyeY = p.y + mid;
        static const struct { int dx, dy; char c; } snouts[8] = {
            {2, 0, '>'}, {2, 1, '\\'}, {0, 1, 'v'}, {-2, 1, '/'},
            {-2, 0, '<'}, {-2, -1, '\\'}, {0, -1, '^'}, {2, -1, '/'},
        };
        int sector = ((static_cast<int>(std::lround(b.heading / (PI / 4))) % 8) + 8) % 8;  // 0 = right, 2 = down
        const auto& sn = snouts[sector];
        b.bodyCells.push_back({eyeX + sn.dx, eyeY + sn.dy, w - 1, mid, sn.c});
    }
    b.x = minX, b.y = minY;
}

// The boss blows up: explosions all over it, its small ships go with it.
static void killBoss(Game& g) {
    Boss& b = g.boss;
    b.dying = 1;
    b.visible = 1;
    g.score += b.type->points;
    g.enemyShots.clear();
    for (const HeavyShell& s : g.heavyShells) g.blasts.push_back({ix(s.x) + 1, ix(s.y) + 1, 0});
    g.heavyShells.clear();
    for (Enemy& e : g.enemies)
        if (e.fromBoss && e.dying == 0) {
            e.dying = DESTROY_FLASH;
            e.hp = 0;
            const Design& d = enemyLook(e);
            g.blasts.push_back({ix(e.x) + designWidth(d) / 2, ix(e.y) + designHeight(d) / 2, 0});
        }
}

static void moveBoss(Game& g);

static void updateBoss(Game& g) {
    moveBoss(g);
    if (g.boss.active) updateTentacles(g);
    if (g.boss.active && isSnake(g.boss) && g.boss.dying == 0) layBody(g);
}

static void moveBoss(Game& g) {
    Boss& b = g.boss;
    ++b.time;
    if (b.lightningTime >= 0 && ++b.lightningTime >= static_cast<int>(std::strlen(LIGHTNING))) b.lightningTime = -1;
    if (b.flash > 0) --b.flash;
    if (b.phaseFlash > 0) --b.phaseFlash;
    const Design& d = bossLook(b);
    int w = designWidth(d), h = designHeight(d);

    if (b.dying > 0) {
        // Explosions pop up all over it, then it's gone.
        if (b.dying % 5 == 1 && isSnake(b) && !b.bodyCells.empty()) {
            const BodyCell& c = b.bodyCells[randInt(0, static_cast<int>(b.bodyCells.size()) - 1)];
            g.blasts.push_back({c.x, c.y, 0});
        } else if (b.dying % 5 == 1) {
            for (int tries = 0; tries < 20; ++tries) {
                int rx = randInt(0, w - 1), ry = randInt(0, h - 1);
                if (!designCovers(d, 0, 0, rx, ry)) continue;
                g.blasts.push_back({ix(b.x) + rx, ix(b.y) + ry, 0});
                break;
            }
        }
        if (++b.dying > BOSS_DEATH) {
            b.active = false;
            g.part = StagePart::Clear;
            g.clearTime = 0;
        }
        return;
    }

    if (b.entering > 0) {
        int total = b.type->isFinal ? FINAL_ENTRANCE : BOSS_ENTRANCE;
        if (isSnake(b)) {
            // Crawls in from the left along the top, the body following,
            // until it's all in (the head a bit right of the middle).
            b.entranceP = 1 - (b.entering - 1) / static_cast<double>(total);
            b.headX += (WIDTH / 2.0 + w / 2.0 + 1) / total;
            pushTrail(b);
        } else {
            entrancePose(b, 1 - (b.entering - 1) / static_cast<double>(total));
        }
        if (--b.entering == 0) {
            b.fromX = b.x, b.fromY = b.y, b.visible = 1;
            if (b.type->lightning) b.lightningTime = 0;
            // It's in: the rocks come back, one by one.
            for (Rock& r : g.rocks)
                if (!r.alive) r.respawnIn = randInt(ROCKS_RETURN_MIN, ROCKS_RETURN_MAX);
        }
        return;
    }

    // The phase follows the health: each phase starts with a white flash.
    int n = static_cast<int>(b.type->phases.size());
    int phase = std::min(n - 1, (b.type->hp - b.hp) * n / b.type->hp);
    if (phase != b.phase) {
        b.phase = phase;
        b.phaseTime = 0;
        b.phaseFlash = 12;
        if (b.type->lightning) b.lightningTime = 0;
        b.fromX = b.x, b.fromY = b.y;
    }
    const BossPhase& ph = b.type->phases[b.phase];
    const Design& look = bossLook(b);  // may have changed with the phase
    w = designWidth(look), h = designHeight(look);

    if (isSnake(b)) snakeMove(b);
    double x, y;
    bossTarget(g, x, y);
    // Ease from where the last phase left off (a snake just keeps going).
    double ease = ph.pattern == Pattern::Snake ? 1.0 : std::min(1.0, b.phaseTime / 20.0);
    b.x = lerp(b.fromX, x, ease);
    b.y = lerp(b.fromY, y, ease);
    int st = b.phaseTime++;

    // Small ships.
    int out = 0;
    for (const Enemy& e : g.enemies) out += e.fromBoss && e.dying == 0;
    if (ph.launchEvery > 0 && st % ph.launchEvery == ph.launchEvery / 2 && b.visible >= 1 && out < BOSS_MAX_MINIONS) {
        std::vector<int> kinds = stageMinions(g);
        int kind = kinds[randInt(0, static_cast<int>(kinds.size()) - 1)];
        double mw = designWidth(MINIONS[kind]);
        double mx = b.x + w / 2.0 - mw / 2, my = b.y + h;
        Mouth mouth = mouthOf(b);
        if (mouth.row >= 0) {  // out of its mouth (drawn in front of it)
            mx = b.x + (mouth.from + mouth.to) / 2.0 - mw / 2, my = b.y + mouth.row;
        } else if (b.type->launch == Launch::Top) {  // from above, like wave ships
            mx = randInt(1, WIDTH - static_cast<int>(mw) - 1);
            my = -designHeight(MINIONS[kind]);
        }
        if (isSnake(b) && !b.bodyCells.empty()) {  // dropped from a random segment
            const BodyCell& c = b.bodyCells[randInt(0, static_cast<int>(b.bodyCells.size()) - 1)];
            mx = c.x - mw / 2, my = c.y + 1;
        }
        double popVx = 0;
        if (b.type->launch == Launch::Sides) {  // out of a side, popping outward
            Sides sd = sidesOf(rowsOf(look));
            int side = b.nextSide++ % 2;
            mx = side ? b.x + sd.right + 1 : b.x + sd.left - mw;
            my = b.y + sd.row - designHeight(MINIONS[kind]) / 2;
            popVx = side ? POP_SPEED : -POP_SPEED;
        }
        addEnemy(g, kind, b.type->minionMove, mx, my, true);
        g.enemies.back().popVx = popVx;
    }
    // Heavy shells: from the hangar doors in turn, starting at the door
    // (behind the hull) and sliding out.
    if (ph.heavyEvery > 0 && st % ph.heavyEvery == ph.heavyEvery / 2 && b.visible >= 1) {
        auto hangars = hangarsIn(rowsOf(look));
        if (!hangars.empty()) {
            auto [hx, hy] = hangars[b.nextHangar++ % hangars.size()];
            int sw = static_cast<int>(std::strlen(HEAVY_SHELL[0])), sh = static_cast<int>(HEAVY_SHELL.size());
            g.heavyShells.push_back({b.x + hx - sw / 2, b.y + hy - (sh - 1), HEAVY_SHELL_HP, 0, g.nextId++, true});
        }
    }
    // Volleys from every gun.
    if (ph.shootEvery > 0 && st > 0 && st % ph.shootEvery == 0 && b.visible >= 1)
        fireGuns(g, rowsOf(look), ix(b.x), ix(b.y));

    // Spin: pulls the ship toward its middle, sideways and (slowly) up.
    if (ph.pattern == Pattern::Spin && g.explodeTime < 0) {
        if (st % SPIN_PULL_EVERY == 0) {
            double pull = b.x + w / 2.0 - (g.px + SHIP_W / 2.0);
            if (std::abs(pull) > 2) g.px += pull > 0 ? 1 : -1;
        }
        if (st % SPIN_PULL_UP_EVERY == 0 && g.py > b.y + h) --g.py;
    }
}

// ---- Every update ----

void updateEnemies(Game& g) {
    // Explosions play out.
    for (Blast& bl : g.blasts) ++bl.time;
    int blastTime = EXPLOSION_FRAME_EVERY * static_cast<int>(EXPLOSION.size());
    g.blasts.erase(std::remove_if(g.blasts.begin(), g.blasts.end(),
                                  [&](const Blast& bl) {
                                      return bl.time >= (bl.frames ? EXPLOSION_FRAME_EVERY * bl.frames : blastTime);
                                  }),
                   g.blasts.end());

    switch (g.part) {
        case StagePart::Wave: {
            int alive = 0;
            for (const Enemy& e : g.enemies) alive += e.dying == 0;
            if (g.waveKills < waveGoal(g)) {
                if (--g.waveSpawnIn <= 0 && alive < WAVE_MAX_ALIVE) {
                    g.waveSpawnIn = randInt(WAVE_SPAWN_MIN, WAVE_SPAWN_MAX);
                    std::vector<int> kinds = stageMinions(g);
                    int kind = kinds[randInt(0, static_cast<int>(kinds.size()) - 1)];
                    // Each kind flies the way its boss makes it fly (orbiters
                    // without a boss to circle zigzag instead).
                    MinionMove move = BOSS_TYPES[kind].minionMove;
                    if (move == MinionMove::Orbit) move = MinionMove::Zigzag;
                    int w = designWidth(MINIONS[kind]);
                    int x = randInt(move == MinionMove::Zigzag ? 7 : 1, WIDTH - w - (move == MinionMove::Zigzag ? 7 : 1));
                    addEnemy(g, kind, move, x, -designHeight(MINIONS[kind]), false);
                }
            } else if (alive == 0) {
                // Wave done: the boss comes in at once. No new rocks come
                // (see rocksHeldBack); the ones left fall away during its
                // entrance, passing behind it.
                startBoss(g);
            }
            break;
        }
        case StagePart::Boss: updateBoss(g); break;
        case StagePart::Clear:
            if (++g.clearTime >= STAGE_CLEAR_PAUSE) {
                if (g.test) {
                    g.testDone = true;
                    break;
                }
                if (++g.stage >= static_cast<int>(g.stages.size())) {
                    ++g.round;
                    shuffleStages(g);
                }
                beginWave(g);
            }
            break;
    }

    // A damaged boss smokes: burning parts (& fire, ~ smoke) a lot, damage
    // marks (x %) a little. Puffs rise and thin out; they stay where they
    // were let go, so a moving boss leaves a trail.
    if (g.boss.active && isSnake(g.boss)) {
        for (const BodyCell& c : g.boss.bodyCells) {
            unsigned percent = smokes(c.c) ? SMOKE_BURNING : c.c == 'x' || c.c == '%' ? SMOKE_DAMAGED : 0;
            if (percent > 0) emitSmoke(g.smoke, c.x, c.y, percent);
        }
    } else if (g.boss.active) {
        const Boss& b = g.boss;
        std::vector<std::string> rows = bossRows(g);
        for (int ry = 0; ry < static_cast<int>(rows.size()); ++ry)
            for (int rx = 0; rx < static_cast<int>(rows[ry].size()); ++rx)
            {
                char c = rows[ry][rx];
                unsigned percent = smokes(c) ? SMOKE_BURNING : c == 'x' || c == '%' ? SMOKE_DAMAGED : 0;
                if (percent > 0 && bossCellVisible(b, rx, ry))
                    emitSmoke(g.smoke, ix(b.x) + rx, ix(b.y) + ry, percent);
            }
    }
    moveSmoke(g.smoke);

    updateSmallShips(g);
    updateHeavyShells(g);
    for (EnemyShot& s : g.enemyShots) s.y += ENEMY_SHOT_SPEED;
    g.enemyShots.erase(std::remove_if(g.enemyShots.begin(), g.enemyShots.end(),
                                      [](const EnemyShot& s) { return s.y >= HEIGHT; }),
                       g.enemyShots.end());
}

int hitEnemyAt(Game& g, int x, int y, const std::vector<int>* skip, int damage, bool hitBoss) {
    auto skipped = [&](int id) { return skip && std::find(skip->begin(), skip->end(), id) != skip->end(); };
    for (Enemy& e : g.enemies) {
        if (!enemyCovers(e, x, y) || skipped(e.id)) continue;
        e.flash = HIT_FLASH;
        e.hp -= damage;
        if (e.hp <= 0) {
            e.dying = DESTROY_FLASH;
            g.score += MINION_STATS[e.kind].points;
            const Design& d = enemyLook(e);
            g.blasts.push_back({ix(e.x) + designWidth(d) / 2, ix(e.y) + designHeight(d) / 2, 0});
            if (!e.fromBoss && g.part == StagePart::Wave) ++g.waveKills;
        }
        return e.id;
    }
    for (HeavyShell& s : g.heavyShells) {
        if (!shellCovers(s, x, y) || skipped(s.id)) continue;
        if (s.emerging && bodyCovers(g.boss, x, y)) continue;  // still behind the hull
        s.flash = HIT_FLASH;
        s.hp -= damage;
        if (s.hp <= 0) {
            g.score += HEAVY_SHELL_POINTS;
            g.blasts.push_back({ix(s.x) + 1, ix(s.y) + 1, 0});
        }
        return s.id;
    }
    Boss& b = g.boss;
    if (!hitBoss || !bossCovers(b, x, y) || skipped(b.id)) return 0;
    // A tentacle still longer than its shortest: the hit shortens it
    // (every TENTACLE_HITS hits) instead of hurting the boss.
    int t = bodyCovers(b, x, y) ? -1 : tentacleAt(b, x, y);
    if (t >= 0 && b.tentacleLen[t] > b.tentacleMin[t]) {
        b.tentacleFlash[t] = HIT_FLASH;
        b.tentacleHits[t] += damage;  // a heavy bullet can take off more than one segment
        while (b.tentacleHits[t] >= TENTACLE_HITS && b.tentacleLen[t] > b.tentacleMin[t]) {
            b.tentacleHits[t] -= TENTACLE_HITS;
            --b.tentacleLen[t];
            g.blasts.push_back({x, y, 0, 2});  // the tip blows off (a small burst)
        }
        if (b.tentacleLen[t] == b.tentacleMin[t]) b.tentacleHits[t] = 0;
        return b.id;
    }
    b.flash = HIT_FLASH;
    b.hp = std::max(0, b.hp - damage);
    if (b.hp == 0) killBoss(g);
    return b.id;
}

bool lightningFlash(const Game& g) {
    const Boss& b = g.boss;
    return b.active && b.lightningTime >= 0 && b.lightningTime < static_cast<int>(std::strlen(LIGHTNING)) &&
           LIGHTNING[b.lightningTime] == '#';
}

bool rocksHeldBack(const Game& g) {
    if (g.part == StagePart::Wave) return g.waveKills >= waveGoal(g);  // calm before the boss
    return g.part == StagePart::Boss && g.boss.active && g.boss.entering > 0;  // its entrance
}

bool shipHitsEnemy(const Game& g) {
    for (int sy = 0; sy < SHIP_H; ++sy)
        for (int sx = 0; sx < SHIP_W; ++sx) {
            if (shipCells()[sy][sx] == " ") continue;
            int x = wrap(g.px + sx, WIDTH), y = g.py + sy;
            for (const Enemy& e : g.enemies)
                if (enemyCovers(e, x, y)) return true;
            if (bossCovers(g.boss, x, y)) return true;
            for (const EnemyShot& s : g.enemyShots)
                if (ix(s.x) == x && ix(s.y) == y) return true;
            for (const HeavyShell& s : g.heavyShells)
                if (shellCovers(s, x, y)) return true;
        }
    return false;
}
