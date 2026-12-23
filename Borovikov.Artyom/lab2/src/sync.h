#pragma once
#include <semaphore.h>

// Локальные (неименованные) семафоры в анонимной разделяемой памяти,
// которую хост создаёт до fork.
struct SharedSync
{
    sem_t ready;    // хост создал объекты связи
    sem_t toHost;   // клиент записал сообщение
    sem_t toClient; // хост записал ответ
};

SharedSync *createSharedSync(); // бросает std::runtime_error
void destroySharedSync(SharedSync *sync);
// Ждёт семафор не дольше kIoTimeoutSec.
bool waitSem(sem_t *sem, const char *name);
