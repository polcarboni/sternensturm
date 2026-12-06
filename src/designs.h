// The enemy designs: bosses, their small ships and the final bosses, in
// three looks each (intact, damaged, wrecked). Used by the game and by the
// design previews (make previews).
//
// Families: every boss has its own small ship (MINIONS[i] belongs to
// BOSSES[i]) in the boss's color. After three bosses comes a final boss
// (one of SUPER_BOSSES), which gets more damaged as the fight goes on.
//
// Colors: each design has a body color; cores/eyes (o O @ *) are yellow,
// guns (V v ! ') orange, damage marks (x % , ~) gray, fire (&) red.
#pragma once
#include <algorithm>
#include <string>
#include <vector>

struct Design {
    const char* name;
    std::vector<const char*> rows;  // spaces are transparent; rows may differ in width
    char body;                      // main color letter
};

// Which color a character gets: cores/eyes yellow, guns orange,
// damage marks gray, fire red, the rest the body color.
inline char colorFor(const Design& d, char ch) {
    if (d.body == 'P') {  // the player ship: its real colors
        if (ch == '^') return 'y';
        if (ch == 'A') return 'w';
        return 'c';
    }
    switch (ch) {
        case 'o': case 'O': case '@': case '*': return 'y';
        case 'V': case 'v': case '!': case '\'': return 'o';
        case 'x': case '%': case ',': case '~': return 'k';  // damage: cracks, scorch, smoke
        case '&': return 'r';                                // damage: fire
        default: return d.body;
    }
}

// Damage comes alive: the gray marks are exposed machinery. `t` counts
// 30 ms ticks; (x, y) is the cell inside the design, so neighbouring cells
// don't move in step. Returns the character to draw and sets its color.
//   x  gear turning        x + x + ...
//   %  piston / wiring     % = # = ...
//   ~  smoke drifting      ~ - ~ ' ...
//   ,  broken gun stump    stays, spits a spark now and then
//   &  fire                flickers red / orange / yellow
// Gears and wiring also throw a yellow spark '*' now and then.
inline unsigned damageHash(int a, int b, int c) {
    unsigned h = static_cast<unsigned>(a) * 73856093u ^ static_cast<unsigned>(b) * 19349663u ^
                 static_cast<unsigned>(c) * 83492791u;
    h ^= h >> 13; h *= 0x5bd1e995; h ^= h >> 15;
    return h;
}
inline char animateDamage(char c, int x, int y, int t, char& color) {
    int offset = static_cast<int>(damageHash(x, y, 1) % 16);
    bool spark = damageHash(x, y, (t + offset) / 3) % 100 < 4;  // ~4% of moments, 3 ticks long
    switch (c) {
        case 'x':
            if (spark) { color = 'y'; return '*'; }
            return ((t + offset) / 6) % 2 ? '+' : 'x';
        case '%': {
            if (spark) { color = 'y'; return '*'; }
            static const char piston[] = {'%', '=', '#', '='};
            return piston[((t + offset) / 5) % 4];
        }
        case '~': {
            static const char smoke[] = {'~', '-', '~', '\''};
            return smoke[((t + offset) / 8) % 4];
        }
        case ',':
            if (damageHash(x, y, (t + offset) / 4) % 100 < 6) { color = 'o'; return '\''; }
            return ',';
        case '&': {
            static const char flame[] = {'r', 'o', 'y', 'o'};
            color = flame[((t + offset) / 3) % 4];
            return '&';
        }
        default: return c;
    }
}

// ---- Smoke from burning parts (heavily damaged ships) ----
// Fire (&) and smoke (~) cells release puffs that drift up and away, start
// dense and light, and thin out: O o ~ . (light gray, then dark gray).
// Puffs stay where they were released, so a moving ship leaves a trail.
struct SmokePuff {
    double x, y, vx, vy;
    int age, life;
};

inline bool smokes(char c) { return c == '&' || c == '~'; }

// A burning cell at (x, y) may release a puff this tick (`percent` chance).
inline void emitSmoke(std::vector<SmokePuff>& puffs, double x, double y, unsigned percent = 10) {
    static unsigned n = 0;
    unsigned h = damageHash(static_cast<int>(++n), static_cast<int>(x * 7), static_cast<int>(y * 13));
    if (h % 100 >= percent) return;
    double vx = (static_cast<int>(h / 100 % 21) - 10) / 120.0;  // spreads a little sideways
    double vy = -(0.05 + (h / 2100 % 6) / 100.0);                // rises slowly
    puffs.push_back({x, y - 1, vx, vy, 0, 25 + static_cast<int>(h / 12600 % 20)});
}

inline void moveSmoke(std::vector<SmokePuff>& puffs) {
    for (SmokePuff& p : puffs) {
        ++p.age;
        p.x += p.vx;
        p.y += p.vy;
        p.vx *= 0.98;
    }
    puffs.erase(std::remove_if(puffs.begin(), puffs.end(), [](const SmokePuff& p) { return p.age >= p.life; }),
                puffs.end());
}

// How a puff looks at its age.
inline char smokeLook(const SmokePuff& p, char& color) {
    double f = p.age / static_cast<double>(p.life);
    color = f < 0.5 ? 's' : 'k';
    return f < 0.2 ? 'O' : f < 0.45 ? 'o' : f < 0.75 ? '~' : '.';
}

// Bosses.
inline const std::vector<Design> BOSSES = {
    {"Mothership", {"   .-===-.   ",
                    " /=========\\ ",
                    "<[o]=(@)=[o]>",
                    " \\\\=======// ",
                    "   \\V   V/   "}, 'm'},
    {"Crab Dreadnought", {"/\\           /\\",
                          "\\ \\  /---\\  / /",
                          " \\ \\(  O  )/ / ",
                          "  \\=\\=====/=/  ",
                          "     V   V     "}, 'r'},
    {"Watcher", {"  /-----\\  ",
                 " /  ---  \\ ",
                 "|  ( @ )  |",
                 " \\  ---  / ",
                 "  \\v---v/  "}, 'g'},
    {"Carrier", {"[=]===========[=]",
                 " \\ |o| |o| |o| / ",
                 "  \\=====V=====/  ",
                 "       ' '       "}, 's'},
    {"Hive Queen", {"\\\\         //",
                    " \\\\ /###\\ // ",
                    "  =(#(@)#)=  ",
                    "   \\#####/   ",
                    "    \\ V /    "}, 'o'},
    {"Fortress", {" [###]=====[###] ",
                  "<|#o#|=(@)=|#o#|>",
                  " [###]=====[###] ",
                  "   V    V    V   "}, 'd'},
    {"Manta", {"\\===\\     /===/",
               " \\###\\-o-/###/ ",
               "  \\###(@)###/  ",
               "     \\ V /     "}, 'w'},
    {"Centipede", {"  \\       \\       /       /  ",
                   "<(@)=(#)=(#)=(#)=(#)=(#)=(@)>",
                   "  /       /       \\       \\  "}, 'l'},
    {"Singularity", {"   .-=-=-=-.   ",
                     " .=         =. ",
                     "|=   (   )   =|",
                     " .=         =. ",
                     "   .-=-=-=-.   "}, 'p'},
};

// Bosses, damaged (same size; except the Centipede, which loses segments).
inline const std::vector<Design> BOSSES_DAMAGED = {
    {"Mothership", {"   .-=x=-.   ",
                    " /==x====%=\\ ",
                    "<[o]=(@)=[*]>",
                    " \\\\==%====// ",
                    "   \\V   ,/   "}, 'm'},
    {"Crab Dreadnought", {"/\\           /\\",
                          "\\ \\  /-x-\\  / /",
                          " \\ %(  O  )/ / ",
                          "  \\=\\==%==/=/  ",
                          "     V   ,     "}, 'r'},
    {"Watcher", {"  /--x--\\  ",
                 " /  ---  % ",
                 "|  ( @ )  |",
                 " \\  -x-  / ",
                 "  \\v---,/  "}, 'g'},
    {"Carrier", {"[=]====x======[=]",
                 " \\ |o| |*| |o| / ",
                 "  \\==%==V=====/  ",
                 "       ' ,       "}, 's'},
    {"Hive Queen", {"\\\\         //",
                    " \\\\ /#x#\\ // ",
                    "  =(#(@)%)=  ",
                    "   \\##%##/   ",
                    "    \\ V ,    "}, 'o'},
    {"Fortress", {" [###]==x==[#%#] ",
                  "<|#o#|=(@)=|#*#|>",
                  " [###]=====[%##] ",
                  "   V    V    ,   "}, 'd'},
    {"Manta", {"\\===\\     /=x=/",
               " \\###\\-o-/#%#/ ",
               "  \\#x#(@)###/  ",
               "     \\ V ,     "}, 'w'},
    {"Centipede", {"  \\       \\   /       /  ",
                   "<(@)=(#)=(x)=(#)=(%)=(@)>",
                   "  /       /   \\       \\  "}, 'l'},
    {"Singularity", {"   .-=-x-=-.   ",
                     " .=         %. ",
                     "|=   (   )   =|",
                     " .x         =. ",
                     "   .-=-=-%-.   "}, 'p'},
};

// Bosses, heavily damaged (same size, chunks missing; the Centipede is shorter).
inline const std::vector<Design> BOSSES_WRECKED = {
    {"Mothership", {"   .-  =%.   ",
                    " /=x%  ~=%x\\ ",
                    "<[*]=(o)%  &>",
                    " \\\\%x   =,/  ",
                    "   \\V        "}, 'm'},
    {"Crab Dreadnought", {"/\\             ",
                          "\\ \\  /x--%  ~  ",
                          " \\ %(  o  )/ , ",
                          "  \\=%=x  =/%/  ",
                          "     ,   &     "}, 'r'},
    {"Watcher", {"  /-x  %\\  ",
                 " %  -    \\ ",
                 "|  ( * )  ~",
                 " \\  x-%  , ",
                 "  \\,--x &  "}, 'g'},
    {"Carrier", {"[=]==x=%==~   [x]",
                 " \\ |*| |%|     / ",
                 "  \\==x%=&  ,==/  ",
                 "         ,       "}, 's'},
    {"Hive Queen", {"           //",
                    "    /x%#\\ ~/ ",
                    "  %(#(o)%)x  ",
                    "   \\#%  x/   ",
                    "    \\ & ,    "}, 'o'},
    {"Fortress", {" [#x#]=%   [%  ] ",
                  "<|#*#|=(o)%x  ~ >",
                  " [%##]=x=  [ ,#] ",
                  "   V    ,        "}, 'd'},
    {"Manta", {"\\=x=\\          ",
               " \\#%#\\-*-/x  ~ ",
               "  \\x##(o)#%,/  ",
               "     \\ & ,     "}, 'w'},
    {"Centipede", {"  \\     ~     /  ",
                   "<(o)=(x)=(%)=(@)>",
                   "  /     &     \\  "}, 'l'},
    {"Singularity", {"   .-=  ~=-.   ",
                     " .=         x. ",
                     "&    ( * )   %|",
                     " .%         =. ",
                     "   .-x-=  ~.   "}, 'p'},
};

// Each boss's own small ship, same order as BOSSES.
inline const std::vector<Design> MINIONS = {
    {"Saucer", {"(-O-)",
                " ' ' "}, 'm'},
    {"Crab", {"}-o-{",
              " /v\\ "}, 'r'},
    {"Spinner", {"-(O)-",
                 " ' ' "}, 'g'},
    {"Bomber", {"/=o=\\",
                "|###|",
                " v v "}, 's'},
    {"Wasp", {"/o\\",
              "\\v/"}, 'o'},
    {"Beetle", {"/###\\",
                "\\-V-/"}, 'd'},
    {"Moth", {"\\\\o//",
              "  V  "}, 'w'},
    {"Larva", {"(o)",
               " v "}, 'l'},
    {"Orbiter", {"-o-"}, 'p'},
};

// The small ships, damaged.
inline const std::vector<Design> MINIONS_DAMAGED = {
    {"Saucer", {"(x*-)",
                " ' , "}, 'm'},
    {"Crab", {"}x*-{",
              " /v% "}, 'r'},
    {"Spinner", {"x(*)-",
                 " ' ~ "}, 'g'},
    {"Bomber", {"/=*=\\",
                "|#%x|",
                " v , "}, 's'},
    {"Wasp", {"/*\\",
              "\\v%"}, 'o'},
    {"Beetle", {"/#%#\\",
                "\\-*x/"}, 'd'},
    {"Moth", {"\\\\*x/",
              "  V  "}, 'w'},
    {"Larva", {"(*)",
               " , "}, 'l'},
    {"Orbiter", {"x*-"}, 'p'},
};

// Final bosses.
inline const std::vector<Design> SUPER_BOSSES = {
    {"Overlord", {"          _/=|=\\_          ",
                  "   .--===/ [(@)] \\===--.   ",
                  "  /[o]  |=========|  [o]\\  ",
                  " <=====(  /#####\\  )=====> ",
                  "  \\[o]  |=|#(O)#|=|  [o]/  ",
                  "   -==-==\\ \\###/ /==-==-   ",
                  "     V     \\ V /     V     "}, 'r'},
    {"Leviathan", {"       _.-===========-._       ",
                   "   .-=  (O)  =====  (O)  =-.   ",
                   "  /  ==  \\___________/  ==  \\  ",
                   " (  ==   >WWWWWWWWWWW<   ==  ) ",
                   "  \\  ==  /MMMMMMMMMMM\\  ==  /  ",
                   "    -=.  /\\  =====  /\\  .=-    ",
                   "       \\/  \\/     \\/  \\/       "}, 'g'},
    {"Overseer", {"        .-=======-.        ",
                  "    .-=    _____    =-.    ",
                  "  /=     /       \\     =\\  ",
                  " (      (   (@)   )      ) ",
                  "  \\=     \\_______/     =/  ",
                  "    -=-=-=-=-=-=-=-=-=-    ",
                  "     |   |   |   |   |     ",
                  "     |   |   |   |  /      ",
                  "    /    |    \\  |  |      ",
                  "    |    |    |   \\  \\     ",
                  "    |   /    /    |  |     ",
                  "        |    |    |        ",
                  "            /              "}, 'm'},
};

// Final bosses, damaged (same size).
inline const std::vector<Design> SUPER_DAMAGED = {
    {"Overlord", {"          _/=|=\\_          ",
                  "   .--===/ [(*)] \\===--x   ",
                  "  /[o]  |=========|  [o]\\  ",
                  " <=====(  /#####\\  )x=x==> ",
                  "  \\[o%  |=|#(O%#|=%  [o]/  ",
                  "   -==-==\\ \\###/ /==-==-   ",
                  "     V     \\ V x     ,     "}, 'r'},
    {"Leviathan", {"       _.-===========-._       ",
                   "   .x=  (*)  =====  (O)  =-.   ",
                   "  /  =x  \\___________/  ==  \\  ",
                   " (  ==   >WWWWWWWW%WW<   ==  ) ",
                   "  \\  %=  /MMMM%MMMMMM\\  ==  /  ",
                   "    -=.  /\\  =%%==  /\\  .=-    ",
                   "       \\/  \\/     \\/  \\/       "}, 'g'},
    {"Overseer", {"        .-=======-.        ",
                  "    .-=    ____x    =-.    ",
                  "  /x     /       \\     =\\  ",
                  " %      %   (*)   )      x ",
                  "  \\=     \\x______/     =/  ",
                  "    -=-=-x-=-=-=-=-=%=-    ",
                  "     |   |   |   |   |     ",
                  "     |   |   |   |  /      ",
                  "    /    |    \\  |  |      ",
                  "    |    |    |   \\        ",
                  "    |   /    /    |        ",
                  "        |    |    |        ",
                  "            /              "}, 'm'},
};

// Final bosses, heavily damaged.
inline const std::vector<Design> SUPER_WRECKED = {
    {"Overlord", {"          _/=|%%_          ",
                  "   x--===/ x(o)% %=&       ",
                  "  /[o]  |=====x===|        ",
                  " <=====(  /#####\\  )       ",
                  "  \\[*]  |=|#(o)#|=|        ",
                  "   -==-==x \\###/ x%%~&~-   ",
                  "     ,     x V /     ,     "}, 'r'},
    {"Leviathan", {"          &x==xx==%==-.%       ",
                   "          &  =====  (*)  =-.   ",
                   "          ___________/  ==  \\  ",
                   " (  ~=   ~WWWWWWWWWWW<   xx  ) ",
                   "  \\  ==  xMMMMMMMMMMM\\  %=  /  ",
                   "    -=%  x\\  =====  /\\  .x-    ",
                   "       \\/  \\/     \\/  \\/       "}, 'g'},
    {"Overseer", {"        .-=======-.        ",
                  "    %-=    _____    =%.    ",
                  "  /=     /       \\     =\\  ",
                  " (      (   %*)   %      % ",
                  "  %=     \\__x_%_%/     &~  ",
                  "    -%-=-=-x-=-=&~         ",
                  "     |   |   |             ",
                  "    /    |    \\            ",
                  "    |    |    |            ",
                  "    |    |    |            ",
                  "        /    /             ",
                  "        |                  "}, 'm'},
};
