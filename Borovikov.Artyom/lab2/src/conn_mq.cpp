// Очереди сообщений POSIX: по одной очереди на каждое направление.
#include "conn.h"

#include <fcntl.h>
#include <mqueue.h>
#include <ctime>
#include <string>

#include "log.h"
#include "timeouts.h"

namespace {

constexpr long kMsgSize = 64;
constexpr long kMaxMsg = 8;

timespec deadline()
{
    timespec ts{};
    clock_gettime(CLOCK_REALTIME, &ts);
    ts.tv_sec += kIoTimeoutSec;
    return ts;
}

} // namespace

struct Conn::Impl
{
    bool owner = false;
    std::string inName, outName;
    mqd_t in = static_cast<mqd_t>(-1);
    mqd_t out = static_cast<mqd_t>(-1);

    ~Impl()
    {
        if (in != static_cast<mqd_t>(-1))
            mq_close(in);
        if (out != static_cast<mqd_t>(-1))
            mq_close(out);
        if (owner) {
            mq_unlink(inName.c_str());
            mq_unlink(outName.c_str());
        }
    }

    mqd_t open(const std::string &name, int mode) const
    {
        mq_attr attr{};
        attr.mq_maxmsg = kMaxMsg;
        attr.mq_msgsize = kMsgSize;
        if (owner)
            mq_unlink(name.c_str()); // остаток аварийно завершённого запуска
        mqd_t q = owner ? mq_open(name.c_str(), mode | O_CREAT | O_EXCL, 0600, &attr)
                        : mq_open(name.c_str(), mode);
        if (q == static_cast<mqd_t>(-1))
            throw sysError("mq_open " + name);
        return q;
    }
};

Conn::Conn(pid_t id, bool create) : impl_(new Impl)
{
    const std::string base = "/wolf_mq_" + std::to_string(id);
    impl_->owner = create;
    impl_->inName = base + (create ? "_c2h" : "_h2c");
    impl_->outName = base + (create ? "_h2c" : "_c2h");
    impl_->in = impl_->open(impl_->inName, O_RDONLY);
    impl_->out = impl_->open(impl_->outName, O_WRONLY);
}

Conn::~Conn() = default;

bool Conn::Read(void *buf, size_t count)
{
    char msg[kMsgSize];
    const timespec ts = deadline();
    ssize_t n;
    do {
        n = mq_timedreceive(impl_->in, msg, sizeof(msg), nullptr, &ts);
    } while (n < 0 && errno == EINTR);
    if (n < 0) {
        LOG_ERROR_MSG("mq_timedreceive: %s", std::strerror(errno));
        return false;
    }
    if (static_cast<size_t>(n) != count) {
        LOG_ERROR_MSG("mq: получено %zd байт вместо %zu", n, count);
        return false;
    }
    std::memcpy(buf, msg, count);
    return true;
}

bool Conn::Write(const void *buf, size_t count)
{
    const timespec ts = deadline();
    int rc;
    do {
        rc = mq_timedsend(impl_->out, static_cast<const char *>(buf), count, 0, &ts);
    } while (rc < 0 && errno == EINTR);
    if (rc < 0) {
        LOG_ERROR_MSG("mq_timedsend: %s", std::strerror(errno));
        return false;
    }
    return true;
}

const char *Conn::Type() { return "mq"; }
