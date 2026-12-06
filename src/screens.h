// The screens (main menu, high scores, playing, boss test selection): keys
// and drawing.
#pragma once
#include <vector>

#include "config.h"
#include "game.h"
#include "input.h"
#include "scores.h"

enum class Screen { Menu, Scores, Playing, BossSelect };

// The whole program state.
struct App {
    Screen screen = Screen::Menu;
    int menuSelected = 0;
    std::vector<ScoreEntry> scores;
    Game game;
    InputState input;
    bool quit = false;
    // Boss test (./dev/bosstest): starts on the boss selection, no scores.
    bool bossTest = false;
    int bossSelected = 0;  // boss selection: which line the arrow is on
    bool bossOnly = false; // skip the wave of small ships
    bool rocks = false;    // boss only: rocks fall during the fight (with the wave they always do)
    // Home and scores show clouds of a random stage; a game starting from
    // there begins with them and they clear away.
    double menuSky = 0, menuDrift = 0;
};

void newMenuSky(App& app);  // pick the menus' random sky

void handleKey(App& app, Key k, Clock::time_point now);  // one key event
bool isFlying(const App& app);                           // playing and not game over
void holdActions(App& app, Clock::time_point now);       // continuous: autofire while held
void tick(App& app);                                     // one update (every TICK)
void drawApp(const App& app);
