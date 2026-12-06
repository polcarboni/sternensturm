// Bosses, damaged (same size as intact, so they can be swapped in).
// The damage is animated (exposed machinery); Ctrl+C = quit.
//
// Build: make previews      Run: ./dev/previews/bosses/damaged
#include "../designs.h"

int main() {
    std::vector<Design> list = {PLAYER};
    list.insert(list.end(), BOSSES_DAMAGED.begin(), BOSSES_DAMAGED.end());
    showDesignsAnimated(list, 4);
}
