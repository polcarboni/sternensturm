// Small enemy ships: each boss's own ship (labelled "ship > boss").
//
// Build: make previews      Run: ./dev/previews/enemies/intact
#include "../designs.h"

int main() {
    static std::vector<std::string> names;  // keeps the labels alive
    for (size_t i = 0; i < MINIONS.size(); ++i)
        names.push_back(std::string(MINIONS[i].name) + " > " + BOSSES[i].name);
    std::vector<Design> list = {PLAYER};
    for (size_t i = 0; i < MINIONS.size(); ++i)
        list.push_back({names[i].c_str(), MINIONS[i].rows, MINIONS[i].body});
    showDesigns(list, 4);
}
