// Bosses, each next to the player's ship for scale.
//
// Build: make previews      Run: ./dev/previews/bosses/intact
#include "../designs.h"

int main() {
    std::vector<Design> list = {PLAYER};
    list.insert(list.end(), BOSSES.begin(), BOSSES.end());
    showDesigns(list, 4);
}
