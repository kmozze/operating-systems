#pragma once
#include <cstdint>

struct GoatMessage
{
    int32_t number;
};

struct HostMessage
{
    int32_t alive;
    int32_t gameOver;
};

// В конфигурации "один к одному" козлёнок один.
constexpr int kGoatCount = 1;
