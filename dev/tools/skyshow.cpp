// Sky show: the real game plays itself through all 12 stages, so you can
// watch the sky (the clouds) change from stage to stage, with the real
// bosses, rocks, powerups, progress bar and status line.
//
// Each stage starts at its boss fight (the wave is skipped). The ship flies
// itself under the boss and keeps shooting heavy bullets; it can't be hit.
// When the boss blows up the next stage starts and the sky fades to its new
// look; after stage 12 it starts over with a new order.
//
// Keys: N next stage, B previous stage, F fast (x3) on/off, Q quit.
// Build: make skyshow        Run: ./dev/skyshow
#include <cmath>
#include <cstdio>
#include <string>
#include <sys/ioctl.h>
#include <unistd.h>

#include "../../src/config.h"
#include "../../src/game.h"
#include "../../src/input.h"
#include "../../src/screens.h"
#include "../../src/terminal.h"

// Fly under the boss (weaving a little), stay near the bottom, shoot.
static void autopilot(Game& g) {
    double target = WIDTH / 2.0 + 30 * std::sin(g.time * 0.01);
    if (g.boss.active && g.boss.dying == 0) {
        const Design& d = bossLook(g.boss);
        int w = 0;
        for (const char* r : d.rows) w = std::max(w, static_cast<int>(std::string(r).size()));
        target = g.boss.x + w / 2.0 + 8 * std::sin(g.time * 0.03);
        if (!g.boss.bodyCells.empty()) {  // a snake: aim at its head
            const TrailPoint& p = g.boss.trail.back();
            target = p.x;
        }
    }
    double center = g.px + SHIP_W / 2.0;
    if (g.time % 2 == 0 && std::abs(target - center) > 1) g.px += target > center ? 1 : -1;
    g.px = wrap(g.px, WIDTH);
    g.py = HEIGHT - SHIP_H - 2;
    g.powerTime[static_cast<int>(Power::Heavy)] = POWERUP_DURATION;  // faster fights
    // The show's own clock (game updates), so the fast mode shoots faster too.
    tryShoot(g, Clock::time_point{} + TICK * g.time);
}

static void startShow(Game& g) {
    double sky = g.cloudLevel, drift = g.cloudDrift;
    resetGame(g);         // a new, shuffled order
    g.cloudLevel = sky;   // fades from where it was
    g.cloudDrift = drift;
    g.invincible = true;
    g.lastShot = {};      // on the show's clock
    startStageBoss(g, 0);
}

int main() {
    enableRawMode();
    App app;
    app.screen = Screen::Playing;
    Game& g = app.game;
    startShow(g);

    bool fast = false;
    auto nextTick = Clock::now() + TICK;
    std::string inputBuf;
    while (!app.quit) {
        bool gotInput = false;
        if (!readInput(inputBuf, nextTick, gotInput)) break;
        for (const Key& k : parseInput(inputBuf, !gotInput)) {
            if (k.event == KeyEvent::Release) continue;
            if (k.code == 'q' || k.code == KEY_ESC || (k.ctrl && k.code == 'c')) app.quit = true;
            else if (k.code == 'n') startStageBoss(g, g.stage + 1);
            else if (k.code == 'b') startStageBoss(g, g.stage - 1);
            else if (k.code == 'f') fast = !fast;
        }
        if (Clock::now() < nextTick) continue;
        nextTick += TICK;
        if (nextTick < Clock::now()) nextTick = Clock::now() + TICK;

        for (int step = 0; step < (fast ? 3 : 1); ++step) {
            autopilot(g);
            updateGame(g, app.input);
            if (g.round > 1) startShow(g);                    // all 12 done: again
            else if (g.part == StagePart::Wave) startStageBoss(g, g.stage);  // next stage: straight to its boss
        }
        drawApp(app);
        // A line under the status line, if the terminal has a row to spare
        // (otherwise writing it would scroll the screen).
        winsize ws{};
        if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) != 0 || ws.ws_row < HEIGHT + 2 || !terminalIsBigEnough()) continue;
        char info[160];
        std::snprintf(info, sizeof info,
                      "\r\n\x1b[0;96mSKY SHOW  stage %d/12  sky %.1f%s   \x1b[0;90mN next  B back  F fast  Q quit\x1b[K",
                      g.stage + 1, g.cloudLevel + 1, fast ? "  [fast]" : "");
        std::fputs(info, stdout);
        std::fflush(stdout);
    }
    return 0;  // the terminal is restored on exit
}
