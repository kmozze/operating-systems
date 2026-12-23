#include "fd_io.h"

#include <poll.h>
#include <unistd.h>
#include <chrono>

#include "log.h"
#include "timeouts.h"

namespace {

using Clock = std::chrono::steady_clock;

int msLeft(Clock::time_point deadline)
{
    auto left = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - Clock::now());
    return left.count() > 0 ? static_cast<int>(left.count()) : 0;
}

template <typename Op>
bool transfer(int fd, char *buf, size_t count, short events, Op op, const char *name)
{
    const auto deadline = Clock::now() + std::chrono::seconds(kIoTimeoutSec);
    size_t done = 0;
    while (done < count) {
        if (!waitFd(fd, events, msLeft(deadline))) {
            LOG_ERROR_MSG("%s: превышен таймаут или ошибка poll", name);
            return false;
        }
        ssize_t n = op(fd, buf + done, count - done);
        if (n > 0) {
            done += static_cast<size_t>(n);
        } else if (n == 0) {
            LOG_ERROR_MSG("%s: соединение закрыто", name);
            return false;
        } else if (errno != EINTR && errno != EAGAIN) {
            LOG_ERROR_MSG("%s: %s", name, std::strerror(errno));
            return false;
        }
    }
    return true;
}

} // namespace

bool waitFd(int fd, short events, int timeoutMs)
{
    const auto deadline = Clock::now() + std::chrono::milliseconds(timeoutMs);
    pollfd p{fd, events, 0};
    int rc;
    do {
        rc = poll(&p, 1, msLeft(deadline));
    } while (rc < 0 && errno == EINTR);
    return rc > 0;
}

bool readFull(int fd, void *buf, size_t count)
{
    return transfer(fd, static_cast<char *>(buf), count, POLLIN,
                    [](int f, char *p, size_t n) { return read(f, p, n); }, "read");
}

bool writeFull(int fd, const void *buf, size_t count)
{
    return transfer(fd, const_cast<char *>(static_cast<const char *>(buf)), count, POLLOUT,
                    [](int f, char *p, size_t n) { return write(f, p, n); }, "write");
}
