#include "window.h"

#include <QHBoxLayout>
#include <QHeaderView>
#include <QIntValidator>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QTableWidget>
#include <QTime>
#include <QVBoxLayout>

#include "log.h"
#include "timeouts.h"

Window::Window(SharedSync &sync, pid_t hostId)
    : hint_(new QLabel), input_(new QLineEdit), button_(new QPushButton("Бросить")),
      table_(new QTableWidget(0, 8)), statuses_(new QListWidget)
{
    setWindowTitle(QString("Волк и козлята (%1)").arg(Conn::Type()));
    resize(820, 520);

    input_->setValidator(new QIntValidator(1, kWolfMax, input_));
    input_->setPlaceholderText("Число волка: 1-100");
    table_->setHorizontalHeaderLabels(
        {"Ход", "Волк", "Козлёнок", "Спрятались", "Попались", "Воскресли", "Мёртвых", "Итог"});
    table_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table_->verticalHeader()->hide();
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    statuses_->setMaximumHeight(140);

    auto *row = new QHBoxLayout;
    row->addWidget(input_);
    row->addWidget(button_);
    auto *layout = new QVBoxLayout(this);
    layout->addWidget(hint_);
    layout->addLayout(row);
    layout->addWidget(table_);
    layout->addWidget(statuses_);

    connect(button_, &QPushButton::clicked, this, [this] { submit(); });
    connect(input_, &QLineEdit::returnPressed, this, [this] { submit(); });

    setInputEnabled(false);
    addStatus("Хост включился, ждём козлёнка");
    worker_ = std::thread([this, &sync, hostId] { play(sync, hostId); });
}

Window::~Window()
{
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stop_ = true;
    }
    cv_.notify_all();
    worker_.join();
}

template <typename F>
void Window::post(F f)
{
    QMetaObject::invokeMethod(this, f, Qt::QueuedConnection);
}

void Window::play(SharedSync &sync, pid_t hostId)
{
    HostCallbacks cb;
    cb.wolfChoice = [this] { return waitForChoice(); };
    cb.onRound = [this](const RoundResult &r) { post([this, r] { addRound(r); }); };
    cb.onStatus = [this](const std::string &s) {
        const QString text = QString::fromStdString(s);
        post([this, text] { addStatus(text); });
    };

    try {
        Conn conn(hostId, true);
        sem_post(&sync.ready);
        runHostSession(conn, sync, cb);
    } catch (const std::exception &e) {
        LOG_ERROR_MSG("хост: %s", e.what());
        cb.onStatus(std::string("Ошибка: ") + e.what());
    }
    post([this] { hint_->setText("Сессия завершена"); });
}

WolfChoice Window::waitForChoice()
{
    std::unique_lock<std::mutex> lock(mutex_);
    chosen_ = 0;
    waiting_ = true;
    post([this] { setInputEnabled(true); });
    cv_.wait_for(lock, std::chrono::seconds(kInputTimeoutSec),
                 [this] { return stop_ || chosen_ != 0; });
    waiting_ = false;
    post([this] { setInputEnabled(false); });

    WolfChoice choice;
    choice.stop = stop_;
    choice.random = chosen_ == 0;
    choice.number = choice.random ? randomNumber(kWolfMax) : chosen_;
    return choice;
}

void Window::submit()
{
    if (!input_->hasAcceptableInput())
        return;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!waiting_)
            return;
        chosen_ = input_->text().toInt();
    }
    cv_.notify_all();
}

void Window::setInputEnabled(bool enabled)
{
    input_->setEnabled(enabled);
    button_->setEnabled(enabled);
    if (enabled) {
        input_->clear();
        input_->setFocus();
        hint_->setText(QString("Ваш ход: введите число за %1 с, иначе оно будет случайным")
                           .arg(kInputTimeoutSec));
    } else {
        hint_->setText("Ожидание");
    }
}

void Window::addRound(const RoundResult &r)
{
    const int row = table_->rowCount();
    table_->insertRow(row);
    const QString wolf = QString::number(r.wolf) + (r.wolfRandom ? " (случ.)" : "");
    const QStringList cells = {
        QString::number(r.round), wolf, QString::number(r.goats.front()),
        QString::number(r.hidden), QString::number(r.caught), QString::number(r.revived),
        QString::number(r.dead), r.dead == 0 ? "жив" : "мёртв"};
    for (int col = 0; col < cells.size(); ++col) {
        auto *item = new QTableWidgetItem(cells[col]);
        item->setTextAlignment(Qt::AlignCenter);
        table_->setItem(row, col, item);
    }
    table_->scrollToBottom();
}

void Window::addStatus(const QString &text)
{
    statuses_->addItem(QTime::currentTime().toString("HH:mm:ss") + "  " + text);
    statuses_->scrollToBottom();
}
