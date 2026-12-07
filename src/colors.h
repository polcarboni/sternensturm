// The color letters ('y', 'c', ...) and their ANSI escape codes: one table
// for the game (render.cpp) and the design previews (dev/previews).
#pragma once

inline const char* const COLOR_RESET = "\x1b[0m";

inline const char* colorCode(char c) {
    switch (c) {
        case 'y': return "\x1b[1;93m";  // bold yellow
        case 'c': return "\x1b[1;96m";  // bold cyan
        case 'w': return "\x1b[1;97m";  // bold white
        case 'r': return "\x1b[1;91m";  // bold red
        case 'g': return "\x1b[1;92m";  // bold green
        case 'm': return "\x1b[1;95m";  // bold magenta
        case 'k': return "\x1b[90m";    // gray
        case 'b': return "\x1b[38;5;137m";  // rocky brown
        case 'o': return "\x1b[1;38;5;208m";  // bold orange
        case 'd': return "\x1b[38;5;88m";   // dark red
        case 'u': return "\x1b[1;38;5;39m";   // blue
        case 't': return "\x1b[1;38;5;43m";   // teal
        case 'l': return "\x1b[1;38;5;148m";  // lime
        case 's': return "\x1b[38;5;250m";    // stone gray
        case 'p': return "\x1b[1;38;5;135m";  // violet
        case 'L': return "\x1b[30;107m";      // lightning: black on bright white
        default:  return COLOR_RESET;
    }
}
