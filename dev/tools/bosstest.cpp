// Boss test: pick any boss (or final boss) and fight it, with or without
// its wave of small ships first. Works like the game, but without scores
// or the progress bar; after the boss is beaten it's back to the selection.
//
// Build: make bosstest        Run: ./dev/bosstest
#include "../../src/run.h"

int main() { return runApp(true); }
