#include "sync.h"

#include <sys/mman.h>
#include <ctime>

#include "log.h"
#include "timeouts.h"

SharedSync *createSharedSync()
{
    void *mem = mmap(nullptr, sizeof(SharedSync), PROT_READ | PROT_WRITE,
                     MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (mem == MAP_FAILED)
        throw sysError("mmap");
    auto *sync = static_cast<SharedSync *>(mem);
    if (sem_init(&sync->ready, 1, 0) != 0 || sem_init(&sync->toHost, 1, 0) != 0 ||
        sem_init(&sync->toClient, 1, 0) != 0)
        throw sysError("sem_init");
    return sync;
}

void destroySharedSync(SharedSync *sync)
{
    sem_destroy(&sync->ready);
    sem_destroy(&sync->toHost);
    sem_destroy(&sync->toClient);
    munmap(sync, sizeof(SharedSync));
}

bool waitSem(sem_t *sem, const char *name)
{
    timespec ts{};
    clock_gettime(CLOCK_REALTIME, &ts);
    ts.tv_sec += kIoTimeoutSec;
    int rc;
    do {
        rc = sem_timedwait(sem, &ts);
    } while (rc != 0 && errno == EINTR);
    if (rc != 0) {
        LOG_ERROR_MSG("семафор %s: %s", name, std::strerror(errno));
        return false;
    }
    return true;
}
