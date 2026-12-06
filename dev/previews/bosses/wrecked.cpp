// Bosses, heavily damaged: chunks missing, fires, dim cores.
// The damage is animated (exposed machinery); Ctrl+C = quit.
//
// Build: make previews      Run: ./dev/previews/bosses/wrecked
#include "../designs.h"

int main() {
    std::vector<Design> list = {PLAYER};
    list.insert(list.end(), BOSSES_WRECKED.begin(), BOSSES_WRECKED.end());
    showDesignsAnimated(list, 4);
}
