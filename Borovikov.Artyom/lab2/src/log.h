#pragma once
#include <syslog.h>
#include <cerrno>
#include <cstring>
#include <stdexcept>
#include <string>

// Сообщения уходят в syslog и дублируются в stderr (LOG_PERROR).
#define LOG_INFO_MSG(...) syslog(LOG_INFO, __VA_ARGS__)
#define LOG_ERROR_MSG(...) syslog(LOG_ERR, __VA_ARGS__)

inline void openLog() { openlog("wolf_goat", LOG_PID | LOG_PERROR, LOG_USER); }

inline std::runtime_error sysError(const std::string &what)
{
    return std::runtime_error(what + ": " + std::strerror(errno));
}
