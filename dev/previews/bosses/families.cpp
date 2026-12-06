// Each boss with its own small ship (intact and damaged), one family per line.
//
// Build: make previews      Run: ./dev/previews/bosses/families
#include "../designs.h"

int main() {
    std::vector<Design> list;
    for (size_t i = 0; i < BOSSES.size(); ++i) {
        list.push_back(BOSSES[i]);
        list.push_back(MINIONS[i]);
        list.push_back(MINIONS_DAMAGED[i]);
    }
    showDesigns(list, 3);
}
