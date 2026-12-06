// The version the build passed in (-DGAME_VERSION); only this file is
// rebuilt when it changes.
#include "version.h"

#ifndef GAME_VERSION
#define GAME_VERSION "dev"
#endif

const char* gameVersion() { return GAME_VERSION; }
