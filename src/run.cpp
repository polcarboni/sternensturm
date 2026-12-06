// The main loop, shared by the game (main.cpp) and the boss test
// (dev/tools/bosstest.cpp): read keys, update every TICK, redraw.
#include "run.h"

#include <string>

#include "config.h"
#include "input.h"
#include "scores.h"
#include "screens.h"
#include "terminal.h"

int runApp(bool bossTest) {
    enableRawMode();
    if (detectKittyKeyboard()) enableKittyKeyboard();

    App app;
    app.bossTest = bossTest;
    if (bossTest) app.screen = Screen::BossSelect;
    app.scores = loadScores();
    resetGame(app.game);
    newMenuSky(app);

    auto nextTick = Clock::now() + TICK;
    std::string inputBuf;
    bool dirty = true;  // redraw needed

    while (!app.quit) {
        if (dirty) {
            drawApp(app);
            dirty = false;
        }

        bool gotInput = false;
        if (!readInput(inputBuf, nextTick, gotInput)) break;
        for (const Key& k : parseInput(inputBuf, !gotInput)) {
            handleKey(app, k, Clock::now());
            dirty = true;
        }

        auto now = Clock::now();
        holdActions(app, now);
        if (now >= nextTick) {
            tick(app);
            dirty = true;
            nextTick += TICK;
            if (nextTick < now) nextTick = now + TICK;  // fell behind
        }
        if (isFlying(app)) settle(app.game);
    }
    return 0;
}
