#include "game.h"

#include <cstdlib>
#include <random>
#include <stdexcept>

Game::Game(int goatCount)
{
    if (goatCount < 1)
        throw std::invalid_argument("нужен хотя бы один козлёнок");
    alive_.assign(goatCount, true);
}

RoundResult Game::playRound(int wolf, const std::vector<int> &goats)
{
    if (goats.size() != alive_.size())
        throw std::invalid_argument("неверное количество чисел козлят");

    const int n = static_cast<int>(alive_.size());
    RoundResult r;
    r.round = ++round_;
    r.wolf = wolf;
    r.goats = goats;

    for (int i = 0; i < n; ++i) {
        const int diff = std::abs(goats[i] - wolf);
        // diff <= 70/n и diff <= 20/n в целых числах, без потери дробной части
        if (alive_[i]) {
            if (diff * n <= 70) {
                ++r.hidden;
            } else {
                alive_[i] = false;
                ++r.caught;
            }
        } else if (diff * n <= 20) {
            alive_[i] = true;
            ++r.revived;
        }
        if (!alive_[i])
            ++r.dead;
    }

    allDeadRounds_ = (r.dead == n) ? allDeadRounds_ + 1 : 0;
    r.gameOver = isOver();
    return r;
}

int randomNumber(int maxValue)
{
    static std::mt19937 gen{std::random_device{}()};
    return std::uniform_int_distribution<int>(1, maxValue)(gen);
}
