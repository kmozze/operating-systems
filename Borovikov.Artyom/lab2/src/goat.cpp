#include "goat.h"

#include <cstdlib>

#include "conn.h"
#include "game.h"
#include "log.h"
#include "protocol.h"

int runGoat(SharedSync &sync, pid_t hostId)
{
    if (!waitSem(&sync.ready, "ready"))
        return EXIT_FAILURE;
    try {
        Conn conn(hostId, false);
        LOG_INFO_MSG("козлёнок подключился (%s)", Conn::Type());

        bool alive = true;
        for (;;) {
            const GoatMessage msg{randomNumber(alive ? kAliveGoatMax : kDeadGoatMax)};
            if (!conn.Write(&msg, sizeof(msg)))
                return EXIT_FAILURE;
            sem_post(&sync.toHost);

            HostMessage reply{};
            if (!waitSem(&sync.toClient, "toClient") || !conn.Read(&reply, sizeof(reply)))
                return EXIT_FAILURE;
            if (reply.gameOver)
                break;
            alive = reply.alive != 0;
        }
        LOG_INFO_MSG("козлёнок завершил работу");
        return EXIT_SUCCESS;
    } catch (const std::exception &e) {
        LOG_ERROR_MSG("козлёнок: %s", e.what());
        return EXIT_FAILURE;
    }
}
