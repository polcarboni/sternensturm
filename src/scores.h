// High scores: at most 5 lines "NAME SCORE" (3-character name, score
// 0..999999), best first. Normally scores.txt next to the game; a build can
// name another file with SCORES_FILE (make web SCORES=...).
#pragma once
#include <string>
#include <vector>

constexpr int MAX_SCORES = 5;
constexpr int NAME_LEN = 3;
constexpr int MAX_SCORE = 999999;

struct ScoreEntry {
    std::string name;
    int score;
};

std::vector<ScoreEntry> loadScores();
void saveScores(const std::vector<ScoreEntry>& scores);
bool isHighScore(const std::vector<ScoreEntry>& scores, int score);  // earns a place?
void addScore(std::vector<ScoreEntry>& scores, const std::string& name, int score);  // and save
