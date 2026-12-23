#pragma once
#include <sys/types.h>
#include <cstddef>
#include <memory>

// Общий интерфейс канала связи. Реализации лежат в файлах conn_*.cpp,
// в каждый исполняемый файл компонуется ровно одна из них.
class Conn
{
public:
    // id     - идентификатор сессии (pid хоста), из него строятся имена объектов;
    // create - true у хоста: он создаёт объекты и удаляет их в деструкторе.
    // При ошибке бросает std::runtime_error.
    Conn(pid_t id, bool create);
    ~Conn();
    Conn(const Conn &) = delete;
    Conn &operator=(const Conn &) = delete;

    // Передают ровно count байт. false - ошибка или таймаут 5 секунд.
    bool Read(void *buf, size_t count);
    bool Write(const void *buf, size_t count);

    static const char *Type();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
