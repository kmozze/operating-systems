// Проверки канала связи; собирается отдельно с каждым conn_*.cpp.
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>
#include <chrono>

#include "check.h"
#include "conn.h"
#include "goat.h"
#include "log.h"
#include "session.h"

namespace {

template <typename F>
pid_t spawn(F body)
{
    const pid_t pid = fork();
    CHECK(pid >= 0);
    if (pid == 0)
        _exit(body());
    return pid;
}

int exitCode(pid_t pid)
{
    int status = 0;
    CHECK(waitpid(pid, &status, 0) == pid);
    CHECK(WIFEXITED(status));
    return WEXITSTATUS(status);
}

long secondsSince(std::chrono::steady_clock::time_point start)
{
    using namespace std::chrono;
    return duration_cast<seconds>(steady_clock::now() - start).count();
}

void exchange()
{
    SharedSync *sync = createSharedSync();
    const pid_t id = getpid();
    const pid_t child = spawn([&] {
        if (!waitSem(&sync->ready, "ready"))
            return 1;
        Conn conn(id, false);
        for (int i = 0; i < 100; ++i) {
            int v = 0;
            if (!waitSem(&sync->toClient, "toClient") || !conn.Read(&v, sizeof(v)))
                return 2;
            ++v;
            if (!conn.Write(&v, sizeof(v)))
                return 3;
            sem_post(&sync->toHost);
        }
        return 0;
    });
    {
        Conn conn(id, true);
        sem_post(&sync->ready);
        for (int i = 0; i < 100; ++i) {
            int v = i;
            CHECK(conn.Write(&v, sizeof(v)));
            sem_post(&sync->toClient);
            CHECK(waitSem(&sync->toHost, "toHost"));
            CHECK(conn.Read(&v, sizeof(v)));
            CHECK(v == i + 1);
        }
        CHECK(exitCode(child) == 0);
    }
    destroySharedSync(sync);
}

void readTimeout()
{
    Conn host(getpid(), true);
    Conn client(getpid(), false);
    const auto start = std::chrono::steady_clock::now();
    int v = 0;
    CHECK(!client.Read(&v, sizeof(v)));
    CHECK(secondsSince(start) >= 4 && secondsSince(start) <= 6);
}

// Полная партия без GUI: настоящий клиент и игровой цикл хоста.
void fullGame(bool stopAfterFirstRound)
{
    SharedSync *sync = createSharedSync();
    const pid_t id = getpid();
    const pid_t child = spawn([&] { return runGoat(*sync, id); });

    int rounds = 0;
    bool over = false;
    {
        Conn conn(id, true);
        sem_post(&sync->ready);
        HostCallbacks cb;
        cb.wolfChoice = [&] {
            WolfChoice c;
            c.number = randomNumber(kWolfMax);
            c.stop = stopAfterFirstRound && rounds == 1;
            return c;
        };
        cb.onRound = [&](const RoundResult &r) {
            rounds = r.round;
            over = r.gameOver;
        };
        cb.onStatus = [](const std::string &) {};
        CHECK(runHostSession(conn, *sync, cb));
    }
    CHECK(exitCode(child) == 0);
    CHECK(stopAfterFirstRound ? rounds == 1 : over);
    destroySharedSync(sync);
}

// Клиент погиб: хост обнаруживает это по таймауту.
void deadClient()
{
    SharedSync *sync = createSharedSync();
    Conn conn(getpid(), true);
    HostCallbacks cb;
    cb.wolfChoice = [] { return WolfChoice{}; };
    cb.onRound = [](const RoundResult &) {};
    cb.onStatus = [](const std::string &) {};
    const auto start = std::chrono::steady_clock::now();
    CHECK(!runHostSession(conn, *sync, cb));
    CHECK(secondsSince(start) >= 4);
    destroySharedSync(sync);
}

// Хост не отвечает: клиент завершается по таймауту.
void silentHost()
{
    SharedSync *sync = createSharedSync();
    const pid_t id = getpid();
    const pid_t child = spawn([&] { return runGoat(*sync, id); });
    Conn conn(id, true);
    sem_post(&sync->ready);
    CHECK(exitCode(child) != 0);
    destroySharedSync(sync);
}

} // namespace

int main()
{
    openLog();
    signal(SIGPIPE, SIG_IGN);
    exchange();
    readTimeout();
    fullGame(false);
    fullGame(true);
    deadClient();
    silentHost();
    return 0;
}
