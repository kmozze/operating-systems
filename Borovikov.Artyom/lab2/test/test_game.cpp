#include <stdexcept>

#include "check.h"
#include "game.h"

static void aliveGoatBoundary()
{
    Game g(1);
    RoundResult r = g.playRound(10, {80}); // разница ровно 70
    CHECK(r.hidden == 1 && r.caught == 0 && g.isAlive(0));
    r = g.playRound(10, {81}); // разница 71
    CHECK(r.hidden == 0 && r.caught == 1 && r.dead == 1 && !g.isAlive(0));
}

static void deadGoatBoundary()
{
    Game g(1);
    g.playRound(100, {1});
    RoundResult r = g.playRound(50, {29}); // разница 21
    CHECK(r.revived == 0 && r.dead == 1);
    Game h(1);
    h.playRound(100, {1});
    r = h.playRound(50, {30}); // разница 20
    CHECK(r.revived == 1 && r.dead == 0 && h.isAlive(0));
}

static void gameOverAfterTwoRounds()
{
    Game g(1);
    CHECK(!g.playRound(100, {1}).gameOver);
    CHECK(g.playRound(100, {1}).gameOver);
}

static void revivalResetsCounter()
{
    Game g(1);
    g.playRound(100, {1});
    g.playRound(1, {1}); // воскрес
    CHECK(!g.playRound(100, {1}).gameOver);
}

static void severalGoats()
{
    Game g(7); // пороги 10 и 20/7
    RoundResult r = g.playRound(50, {40, 60, 61, 39, 50, 1, 100});
    CHECK(r.hidden == 3 && r.caught == 4 && r.dead == 4);
    r = g.playRound(50, {50, 50, 52, 47, 50, 48, 1});
    CHECK(r.revived == 2 && r.dead == 2); // разница 2 воскрешает, 3 - нет
}

static void invalidArguments()
{
    bool thrown = false;
    try {
        Game g(0);
    } catch (const std::invalid_argument &) {
        thrown = true;
    }
    CHECK(thrown);
}

static void randomRange()
{
    for (int i = 0; i < 10000; ++i) {
        const int v = randomNumber(kDeadGoatMax);
        CHECK(v >= 1 && v <= kDeadGoatMax);
    }
}

int main()
{
    aliveGoatBoundary();
    deadGoatBoundary();
    gameOverAfterTwoRounds();
    revivalResetsCounter();
    severalGoats();
    invalidArguments();
    randomRange();
    return 0;
}
