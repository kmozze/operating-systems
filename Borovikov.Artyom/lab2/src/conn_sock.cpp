// Потоковый UNIX-сокет. Хост слушает, клиент подключается.
#include "conn.h"

#include <fcntl.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include <string>

#include "fd_io.h"
#include "log.h"
#include "timeouts.h"

struct Conn::Impl
{
    bool owner = false;
    std::string path;
    int listener = -1;
    int fd = -1;

    ~Impl()
    {
        if (fd >= 0)
            close(fd);
        if (listener >= 0)
            close(listener);
        if (owner)
            unlink(path.c_str());
    }

    // Хост принимает подключение при первом обмене.
    bool ensureConnected()
    {
        if (fd >= 0)
            return true;
        if (!waitFd(listener, POLLIN, kIoTimeoutSec * 1000)) {
            LOG_ERROR_MSG("sock: клиент не подключился за %d с", kIoTimeoutSec);
            return false;
        }
        fd = accept4(listener, nullptr, nullptr, SOCK_NONBLOCK);
        if (fd < 0) {
            LOG_ERROR_MSG("accept: %s", std::strerror(errno));
            return false;
        }
        return true;
    }
};

Conn::Conn(pid_t id, bool create) : impl_(new Impl)
{
    impl_->owner = create;
    impl_->path = "/tmp/wolf_sock_" + std::to_string(id);

    sockaddr_un addr{};
    addr.sun_family = AF_UNIX;
    std::strncpy(addr.sun_path, impl_->path.c_str(), sizeof(addr.sun_path) - 1);
    const auto *sa = reinterpret_cast<const sockaddr *>(&addr);

    int s = socket(AF_UNIX, SOCK_STREAM, 0);
    if (s < 0)
        throw sysError("socket");

    if (create) {
        impl_->listener = s;
        unlink(impl_->path.c_str());
        if (bind(s, sa, sizeof(addr)) != 0)
            throw sysError("bind " + impl_->path);
        if (listen(s, 1) != 0)
            throw sysError("listen");
    } else {
        impl_->fd = s;
        if (connect(s, sa, sizeof(addr)) != 0)
            throw sysError("connect " + impl_->path);
        if (fcntl(s, F_SETFL, O_NONBLOCK) != 0)
            throw sysError("fcntl");
    }
}

Conn::~Conn() = default;

bool Conn::Read(void *buf, size_t count)
{
    return impl_->ensureConnected() && readFull(impl_->fd, buf, count);
}

bool Conn::Write(const void *buf, size_t count)
{
    return impl_->ensureConnected() && writeFull(impl_->fd, buf, count);
}

const char *Conn::Type() { return "sock"; }
