// Animated: the final boss fights. Entrance, then three phases: intact,
// damaged (faster, calls in small ships) and wrecked (fastest, everything
// at once). Each phase starts with a white flash and a shake. The small
// ships are those of the bosses beaten before.
//
// Build: make previews
// Run:   ./dev/previews/superbosses/show       all three, one after another
//        ./dev/previews/superbosses/show 2     only the second, over and over (Ctrl+C = quit)
#include "../anim.h"

using namespace anim;

int main(int argc, char** argv) {
    std::vector<const Design*> beaten;  // small ships of the bosses beaten before
    for (const Design& d : MINIONS) beaten.push_back(&d);
    // The Leviathan's mouth: the teeth between '>' and '<' on its middle row.
    struct { int row, from, to; } leviathanMouth{-1, 0, 0};
    for (int r = 0; r < static_cast<int>(SUPER_BOSSES[1].rows.size()); ++r) {
        std::string row = SUPER_BOSSES[1].rows[r];
        size_t a = row.find('>'), b = row.find('<');
        if (a != std::string::npos && b != std::string::npos && a < b)
            leviathanMouth = {r, static_cast<int>(a) + 1, static_cast<int>(b) - 1};
    }
    // The Overseer's eye: the lid inside "/       \" and the eye "(   (@)   )";
    // its tentacles are the last two rows.
    const Design& ov = SUPER_BOSSES[2];
    Eye overseerEye;
    for (int r = 0; r < static_cast<int>(ov.rows.size()); ++r) {
        std::string row = ov.rows[r];
        size_t lid = row.find("/       \\"), eye = row.find("(   (@)   )");
        if (lid != std::string::npos) {
            overseerEye.lidRow = r;
            overseerEye.lidFrom = static_cast<int>(lid) + 1, overseerEye.lidTo = static_cast<int>(lid) + 7;
        }
        if (eye != std::string::npos) {
            overseerEye.eyeRow = r;
            overseerEye.eyeFrom = static_cast<int>(eye) + 1, overseerEye.eyeTo = static_cast<int>(eye) + 9;
        }
    }
    // Its tentacles hang below the underside (row 6), from these columns; the
    // damaged one has lost a tip, the wrecked one two whole tentacles.
    Tentacles overseerTentacles{6, {5, 9, 13, 17, 21}, {{5, 6, 7, 6, 5}, {5, 6, 7, 6, 3}, {4, 6, 5, 0, 0}}};
    std::vector<Show> shows = {
        {"Overlord", Entrance::Stomp, "the citadel lands in four heavy steps",
         {{&SUPER_BOSSES[0], Pattern::Sweep, 0.7, 0, 40, "Phase 1: slow sweep, cannon volleys"},
          {&SUPER_DAMAGED[0], Pattern::Stomper, 1.3, 70, 25, "Phase 2: stomps forward, calls in small ships"},
          {&SUPER_WRECKED[0], Pattern::Scuttle, 1.8, 45, 15, "Phase 3: erratic bursts, firing everything left"}},
         beaten, MinionMove::Zigzag, true},
        {"Leviathan", Entrance::Swoop, "surfaces in a long swoop, jaws shut",
         {{&SUPER_BOSSES[1], Pattern::Glide, 0.8, 90, 0, "Phase 1: wide glides; opens its mouth to release small ships"},
          {&SUPER_DAMAGED[1], Pattern::Figure8, 1.2, 60, 0, "Phase 2: coils in a figure 8, its mouth opening more often"},
          {&SUPER_WRECKED[1], Pattern::Glide, 2.0, 35, 0, "Phase 3: frantic dives, a stream of ships from its mouth"}},
         beaten, MinionMove::Homing, true, leviathanMouth.row, leviathanMouth.from, leviathanMouth.to},
        {"Overseer", Entrance::Dissolve, "fades in from the dark, then the eye opens",
         {{&SUPER_BOSSES[2], Pattern::Teleport, 0.8, 0, 0, "Phase 1: hovers, tentacles waving; shuts its eye and jumps elsewhere"},
          {&SUPER_DAMAGED[2], Pattern::Sweep, 1.0, 60, 0, "Phase 2: sweeps side to side, tentacles trailing; summons small ships"},
          {&SUPER_WRECKED[2], Pattern::Teleport, 2.2, 35, 0, "Phase 3: jumps constantly, swarms of small ships"}},
         beaten, MinionMove::Homing, true, -1, 0, 0, overseerEye, overseerTentacles},
    };
    return runShows(shows, argc, argv);
}
