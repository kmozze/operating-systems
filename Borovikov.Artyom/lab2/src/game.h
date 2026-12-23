#pragma once
#include <vector>

struct RoundResult
{
    int round = 0;
    int wolf = 0;
    bool wolfRandom = false;
    std::vector<int> goats;
    int hidden = 0;  // живые, спрятавшиеся на этом ходу
    int caught = 0;  // живые, попавшиеся на этом ходу
    int revived = 0; // мёртвые, воскресшие на этом ходу
    int dead = 0;    // мёртвых после хода
    bool gameOver = false;
};

// Правила игры. Не зависит от способа связи и от GUI.
class Game
{
public:
    explicit Game(int goatCount);

    RoundResult playRound(int wolf, const std::vector<int> &goats);
    bool isAlive(int goat) const { return alive_.at(goat); }
    bool isOver() const { return allDeadRounds_ >= 2; }

private:
    std::vector<bool> alive_;
    int round_ = 0;
    int allDeadRounds_ = 0;
};

constexpr int kWolfMax = 100;
constexpr int kAliveGoatMax = 100;
constexpr int kDeadGoatMax = 50;

int randomNumber(int maxValue); // равномерно от 1 до maxValue
