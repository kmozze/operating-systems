#pragma once
#include <sys/types.h>

#include "sync.h"

// Клиент (потомок хоста). Возвращает код завершения процесса.
int runGoat(SharedSync &sync, pid_t hostId);
