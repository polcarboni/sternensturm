// Final bosses, damaged (phase 2 of the fight; same size).
// The damage is animated (exposed machinery); Ctrl+C = quit.
//
// Build: make previews      Run: ./dev/previews/superbosses/damaged
#include "../designs.h"

int main() {
    std::vector<Design> list = {PLAYER};
    list.insert(list.end(), SUPER_DAMAGED.begin(), SUPER_DAMAGED.end());
    showDesignsAnimated(list, 4);
}
