// Animated: each boss's entrance, then its movement pattern in three phases
// as its health drops: intact, damaged, heavily damaged (each a bit faster,
// launching its small ships more often). Each new phase starts with a white
// flash and a shake; the damage is animated (exposed machinery).
//
// Build: make previews
// Run:   ./dev/previews/bosses/show       all bosses, one after another
//        ./dev/previews/bosses/show 3     only boss 3, over and over (Ctrl+C = quit)
#include <deque>

#include "../anim.h"

using namespace anim;

// Three phases of boss i: same pattern, faster each time, more small ships.
static std::vector<Phase> phases(int i, Pattern pattern, int launchEvery, int shootEvery,
                                 const char* text) {
    auto faster = [](int every, double k) { return every > 0 ? static_cast<int>(every / k) : 0; };
    static std::deque<std::string> texts;  // keeps the texts alive (a deque never moves them)
    const char* t1 = texts.emplace_back(std::string("Phase 1: ") + text).c_str();
    const char* t2 = "Phase 2 (damaged): faster, more small ships";
    const char* t3 = "Phase 3 (wrecked): fastest, everything it has left";
    return {{&BOSSES[i], pattern, 1.0, launchEvery, shootEvery, t1},
            {&BOSSES_DAMAGED[i], pattern, 1.3, faster(launchEvery, 1.4), faster(shootEvery, 1.4), t2},
            {&BOSSES_WRECKED[i], pattern, 1.7, faster(launchEvery, 2.0), faster(shootEvery, 2.0), t3}};
}

int main(int argc, char** argv) {
    auto M = [](int i) { return std::vector<const Design*>{&MINIONS[i]}; };
    std::vector<Show> shows = {
        {"Mothership", Entrance::Descend, "descends slowly from above",
         phases(0, Pattern::Sweep, 70, 0, "sweeps across the top, lights blinking, dropping saucers"),
         M(0), MinionMove::Zigzag},
        {"Crab Dreadnought", Entrance::SlideLeft, "scuttles in from the side, in bursts",
         phases(1, Pattern::Scuttle, 90, 60, "scuttles sideways in bursts, lunges down"),
         M(1), MinionMove::Straight},
        {"Watcher", Entrance::Dissolve, "fades in, then its eye opens",
         phases(2, Pattern::Teleport, 80, 0, "its eye follows you; vanishes and reappears"),
         M(2), MinionMove::Homing},
        {"Carrier", Entrance::SlideRight, "glides in slowly from the side",
         phases(3, Pattern::Drift, 40, 0, "barely moves; bombers come out of its hangars"),
         M(3), MinionMove::Straight},
        {"Hive Queen", Entrance::Swarm, "a swarm gathers and forms the queen",
         phases(4, Pattern::Figure8, 45, 0, "weaves in a figure 8, releasing wasps"),
         M(4), MinionMove::Zigzag},
        {"Fortress", Entrance::Stomp, "stomps down in heavy steps, shaking the screen",
         phases(5, Pattern::Stomper, 120, 35, "barely moves; turret volleys; stomps forward"),
         M(5), MinionMove::Straight},
        {"Manta", Entrance::Swoop, "swoops in from the corner",
         phases(6, Pattern::Glide, 75, 0, "glides wide and dives at you"),
         M(6), MinionMove::Homing},
        {"Centipede", Entrance::Crawl, "crawls in from the side, segment by segment",
         phases(7, Pattern::Snake, 60, 0, "snakes across, turning down at each side; larvae drop"),
         M(7), MinionMove::Straight},
        {"Singularity", Entrance::Grow, "a point of light grows into a spinning ring",
         phases(8, Pattern::Spin, 70, 0, "spins and pulls your ship in; orbiters circle, then break away"),
         M(8), MinionMove::Orbit},
    };
    return runShows(shows, argc, argv);
}
