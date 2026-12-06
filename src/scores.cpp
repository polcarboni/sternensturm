// High scores: load, save and update scores.txt.
#include "scores.h"

#include <algorithm>
#include <fstream>
#include <unistd.h>

// Where the scores are: the file the build names (SCORES_FILE), else
// scores.txt in the same folder as the game program.
//
// Web build: the scores will have to be fetched from (and sent back to)
// wherever the website keeps them; that isn't decided yet. When it is, this
// is the place: loadScores / saveScores below are the only code that
// touches the scores file.
static std::string scoresPath() {
#ifdef SCORES_FILE
    return SCORES_FILE;
#else
    char exe[4096];
    ssize_t n = readlink("/proc/self/exe", exe, sizeof exe - 1);
    if (n <= 0) return "scores.txt";
    std::string path(exe, n);
    return path.substr(0, path.rfind('/') + 1) + "scores.txt";
#endif
}

std::vector<ScoreEntry> loadScores() {
    std::vector<ScoreEntry> scores;
    std::ifstream in(scoresPath());
    std::string name;
    int score;
    while (in >> name >> score)
        scores.push_back({name.substr(0, NAME_LEN), std::clamp(score, 0, MAX_SCORE)});
    std::stable_sort(scores.begin(), scores.end(),
                     [](const ScoreEntry& a, const ScoreEntry& b) { return a.score > b.score; });
    if (scores.size() > MAX_SCORES) scores.resize(MAX_SCORES);
    return scores;
}

void saveScores(const std::vector<ScoreEntry>& scores) {
    std::ofstream out(scoresPath());
    for (const ScoreEntry& e : scores) out << e.name << ' ' << e.score << '\n';
}

// Does this score earn a place in the list?
bool isHighScore(const std::vector<ScoreEntry>& scores, int score) {
    score = std::min(score, MAX_SCORE);
    return score > 0 && (static_cast<int>(scores.size()) < MAX_SCORES ||
                         score > scores.back().score);
}

void addScore(std::vector<ScoreEntry>& scores, const std::string& name, int score) {
    scores.push_back({name, std::min(score, MAX_SCORE)});
    std::stable_sort(scores.begin(), scores.end(),
                     [](const ScoreEntry& a, const ScoreEntry& b) { return a.score > b.score; });
    if (scores.size() > MAX_SCORES) scores.resize(MAX_SCORES);
    saveScores(scores);
}
