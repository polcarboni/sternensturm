// Final bosses (one of them comes after three bosses are defeated).
//
// Build: make previews      Run: ./dev/previews/superbosses/intact
#include "../designs.h"

int main() {
    std::vector<Design> list = {PLAYER};
    list.insert(list.end(), SUPER_BOSSES.begin(), SUPER_BOSSES.end());
    showDesigns(list, 4);
}
