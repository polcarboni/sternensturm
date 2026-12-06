// Final bosses, heavily damaged (phase 3 of the fight).
// The damage is animated (exposed machinery); Ctrl+C = quit.
//
// Build: make previews      Run: ./dev/previews/superbosses/wrecked
#include "../designs.h"

int main() {
    std::vector<Design> list = {PLAYER};
    list.insert(list.end(), SUPER_WRECKED.begin(), SUPER_WRECKED.end());
    showDesignsAnimated(list, 4);
}
