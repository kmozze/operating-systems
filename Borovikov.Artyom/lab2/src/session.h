#pragma once
#include <functional>
#include <string>

#include "conn.h"
#include "game.h"
#include "sync.h"

struct WolfChoice
{
    int number = 0;
    bool random = false;
    bool stop = false; // пользователь закрывает приложение
};

struct HostCallbacks
{
    std::function<WolfChoice()> wolfChoice;
    std::function<void(const RoundResult &)> onRound;
    std::function<void(const std::string &)> onStatus;
};

// Игровой цикл хоста. false - связь прервана.
bool runHostSession(Conn &conn, SharedSync &sync, const HostCallbacks &cb);
