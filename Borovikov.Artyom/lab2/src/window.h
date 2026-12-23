#pragma once
#include <QWidget>
#include <condition_variable>
#include <mutex>
#include <thread>

#include "session.h"

class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QTableWidget;

// Окно волка. Игровой цикл идёт в отдельном потоке, чтобы не блокировать GUI.
class Window : public QWidget
{
public:
    Window(SharedSync &sync, pid_t hostId);
    ~Window() override;

private:
    void play(SharedSync &sync, pid_t hostId); // поток игры
    WolfChoice waitForChoice();                // поток игры
    void submit();
    void setInputEnabled(bool enabled);
    void addRound(const RoundResult &r);
    void addStatus(const QString &text);

    // Выполняет f в потоке GUI.
    template <typename F>
    void post(F f);

    QLabel *hint_;
    QLineEdit *input_;
    QPushButton *button_;
    QTableWidget *table_;
    QListWidget *statuses_;

    std::mutex mutex_;
    std::condition_variable cv_;
    bool waiting_ = false;
    bool stop_ = false;
    int chosen_ = 0;
    std::thread worker_;
};
