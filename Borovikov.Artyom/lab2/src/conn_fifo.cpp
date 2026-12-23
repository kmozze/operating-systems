// Именованные каналы: по одному каналу на каждое направление.
#include "conn.h"

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <string>

#include "fd_io.h"
#include "log.h"

struct Conn::Impl
{
    bool owner = false;
    std::string inPath, outPath;
    int in = -1;
    int out = -1;

    ~Impl()
    {
        if (in >= 0)
            close(in);
        if (out >= 0)
            close(out);
        if (owner) {
            unlink(inPath.c_str());
            unlink(outPath.c_str());
        }
    }

    int open(const std::string &path) const
    {
        if (owner) {
            unlink(path.c_str());
            if (mkfifo(path.c_str(), 0600) != 0)
                throw sysError("mkfifo " + path);
        }
        // O_RDWR в Linux не блокирует открытие FIFO в ожидании второй стороны.
        int fd = ::open(path.c_str(), O_RDWR | O_NONBLOCK);
        if (fd < 0)
            throw sysError("open " + path);
        return fd;
    }
};

Conn::Conn(pid_t id, bool create) : impl_(new Impl)
{
    const std::string base = "/tmp/wolf_fifo_" + std::to_string(id);
    impl_->owner = create;
    impl_->inPath = base + (create ? "_c2h" : "_h2c");
    impl_->outPath = base + (create ? "_h2c" : "_c2h");
    impl_->in = impl_->open(impl_->inPath);
    impl_->out = impl_->open(impl_->outPath);
}

Conn::~Conn() = default;

bool Conn::Read(void *buf, size_t count) { return readFull(impl_->in, buf, count); }

bool Conn::Write(const void *buf, size_t count) { return writeFull(impl_->out, buf, count); }

const char *Conn::Type() { return "fifo"; }
