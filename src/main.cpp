// Sternensturm: a terminal space shooter (rocks, enemy ships, bosses).
// W A S D move, SPACE shoots, P pauses, Q (or Ctrl+C) quits.
// The field wraps left/right: leaving one side brings you back on the other.
//
// In terminals that support the kitty keyboard protocol (Ghostty, kitty,
// WezTerm, foot, recent Alacritty) the game sees key presses AND releases,
// so held keys work: smooth movement, diagonals, moving while shooting.
// In other terminals it falls back to basic mode (one step per key press).
//
// Build: make        Run: ./game
// Boss test (pick a boss and fight it, no scores): make bosstest, ./dev/bosstest
//
// Where things are:
//   config.h     all tuning values: sizes, speeds, shapes, colors, timings
//   entities.*   rocks, fragments, bullets, powerups, the ship sprite
//   game.*       the game rules: spawning, moving, shooting, collisions
//   screens.*    main menu, high scores, playing: key handling and drawing
//   render.*     the cell grid, boxes, colors, writing frames to the terminal
//   input.*      turning terminal bytes into key events, held keys
//   terminal.*   raw mode, kitty keyboard protocol, reading input
//   enemies.cpp  small ships, bosses, the stage order
//   designs.h    the enemy designs (shared with the previews)
//   scores.*     scores.txt
//   run.*        the main loop (shared with dev/tools/bosstest.cpp)
#include "run.h"

int main() { return runApp(false); }
