#pragma once
#include <cstddef>

// Чтение и запись ровно count байт через неблокирующий дескриптор
// с общим таймаутом kIoTimeoutSec.
bool readFull(int fd, void *buf, size_t count);
bool writeFull(int fd, const void *buf, size_t count);
// Ждёт события events на дескрипторе не дольше timeoutMs.
bool waitFd(int fd, short events, int timeoutMs);
