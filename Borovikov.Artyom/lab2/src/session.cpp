#include "session.h"

#include "log.h"
#include "protocol.h"

bool runHostSession(Conn &conn, SharedSync &sync, const HostCallbacks &cb)
{
    Game game(kGoatCount);
    bool joined = false;
    auto status = [&cb](const std::string &text) {
        LOG_INFO_MSG("%s", text.c_str());
        cb.onStatus(text);
    };
    auto fail = [&status]() {
        status("Связь с козлёнком прервана");
        return false;
    };

    for (;;) {
        GoatMessage goat{};
        if (!waitSem(&sync.toHost, "toHost") || !conn.Read(&goat, sizeof(goat)))
            return fail();
        if (!joined) {
            joined = true;
            status("Козлёнок присоединился");
        }

        const WolfChoice wolf = cb.wolfChoice();
        HostMessage reply{0, 1};
        if (!wolf.stop) {
            RoundResult r = game.playRound(wolf.number, {goat.number});
            r.wolfRandom = wolf.random;
            reply = {game.isAlive(0), game.isOver()};
            cb.onRound(r);
        }

        if (!conn.Write(&reply, sizeof(reply)))
            return fail();
        sem_post(&sync.toClient);

        if (reply.gameOver) {
            status(wolf.stop ? "Игра остановлена" : "Игра окончена: два хода подряд все мертвы");
            status("Козлёнок завершает работу");
            return true;
        }
    }
}
