// Small enemy ships, damaged (one step: they take only a few hits).
// Same order as intact.cpp.
//
// Build: make previews      Run: ./dev/previews/enemies/damaged
#include "../designs.h"

int main() {
    static std::vector<std::string> names;  // keeps the labels alive
    for (size_t i = 0; i < MINIONS_DAMAGED.size(); ++i)
        names.push_back(std::string(MINIONS_DAMAGED[i].name) + " > " + BOSSES[i].name);
    std::vector<Design> list = {PLAYER};
    for (size_t i = 0; i < MINIONS_DAMAGED.size(); ++i)
        list.push_back({names[i].c_str(), MINIONS_DAMAGED[i].rows, MINIONS_DAMAGED[i].body});
    showDesigns(list, 4);
}
