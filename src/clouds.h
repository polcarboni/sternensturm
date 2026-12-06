// The clouds behind the game: dim dots that thickens with every
// boss beaten (CLOUD_STAGES in config.h).
#pragma once
#include "game.h"
#include "render.h"

double cloudTarget(const Game& g);  // the stage the sky should look like now
double cloudSpeed(double level);    // rows per update the clouds drift at this level
// Dot the empty sky (draw after the sprites): clouds of `level` (a stage of
// CLOUD_STAGES), drifted down by `drift` rows.
void drawClouds(Grid& grid, double level, double drift);
