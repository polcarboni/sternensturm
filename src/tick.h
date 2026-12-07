// The game's update rate, on its own so the design previews (dev/previews)
// can share it without the rest of config.h.
#pragma once
#include <chrono>

constexpr auto TICK = std::chrono::milliseconds(25);  // one game update; bullets move 1 cell per update (was 30)
