#pragma once
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <functional>
#include <pthread.h>
#include <sched.h>
#include <vector>

inline double nowSec() {
    timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec * 1e-9;
}

// Если поток дольше секунды не продвигается, отдаёт процессор.
class Backoff {
public:
    Backoff() : last_(nowSec()) {}
    void progress() { last_ = nowSec(); }
    void wait() {
        if (nowSec() - last_ > 1.0) sched_yield();
    }

private:
    double last_;
};

// Запускает все задачи в отдельных pthread-потоках одновременно (барьер), возвращает время каждой.
class ThreadGroup {
public:
    void add(const std::function<void()>& fn) {
        Task t;
        t.fn = fn;
        t.seconds = 0;
        t.owner = this;
        tasks_.push_back(t);
    }

    std::vector<double> run() {
        std::vector<double> times;
        if (tasks_.empty()) return times;
        pthread_barrier_init(&barrier_, nullptr, static_cast<unsigned>(tasks_.size()));
        std::vector<pthread_t> ids(tasks_.size());
        for (size_t i = 0; i < tasks_.size(); ++i) {
            if (pthread_create(&ids[i], nullptr, entry, &tasks_[i]) != 0) {
                std::perror("pthread_create");
                std::abort();
            }
        }
        for (size_t i = 0; i < ids.size(); ++i) pthread_join(ids[i], nullptr);
        pthread_barrier_destroy(&barrier_);
        for (size_t i = 0; i < tasks_.size(); ++i) times.push_back(tasks_[i].seconds);
        return times;
    }

private:
    struct Task {
        std::function<void()> fn;
        double seconds;
        ThreadGroup* owner;
    };

    static void* entry(void* arg) {
        Task* t = static_cast<Task*>(arg);
        pthread_barrier_wait(&t->owner->barrier_);
        const double start = nowSec();
        t->fn();
        t->seconds = nowSec() - start;
        return nullptr;
    }

    pthread_barrier_t barrier_;
    std::vector<Task> tasks_;
};
