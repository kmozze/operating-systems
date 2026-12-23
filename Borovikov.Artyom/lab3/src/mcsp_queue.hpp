#pragma once
#include <climits>
#include <cstdint>
#include <cstdlib>

// Очередь с одним писателем и несколькими читателями, без блокировок.
// Элементы лежат в слотах, индекс слота читатель получает через fetch_and_add.
// Читатель, занявший пустой слот, помечает его "мёртвым" (exchange), писатель такие слоты пропускает.
class McspQueue {
    static const int kSegShift = 14;
    static const int64_t kSegSize = int64_t(1) << kSegShift;
    static const int64_t kSegMask = kSegSize - 1;
    static const int64_t kDirSize = 4096;  // максимум ~67 млн элементов за время жизни очереди
    static const int64_t kEmpty = INT64_MIN;
    static const int64_t kTaken = INT64_MIN + 1;

public:
    McspQueue() : head_(0), tail_(0), next_(0) {
        for (int64_t i = 0; i < kDirSize; ++i) dir_[i] = nullptr;
    }
    ~McspQueue() {
        for (int64_t i = 0; i < kDirSize; ++i) delete[] dir_[i];
    }
    McspQueue(const McspQueue&) = delete;
    McspQueue& operator=(const McspQueue&) = delete;

    // Только из одного потока. false — исчерпана ёмкость.
    bool enqueue(int value) {
        int64_t p = next_;
        for (;;) {
            const int64_t h = __atomic_load_n(&head_, __ATOMIC_SEQ_CST);
            if (h > p) p = h;
            const int64_t seg = p >> kSegShift;
            if (seg + 1 >= kDirSize) return false;
            ensure(seg);
            ensure(seg + 1);
            int64_t expected = kEmpty;
            if (__atomic_compare_exchange_n(&dir_[seg][p & kSegMask], &expected, int64_t(value), false,
                                            __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST))
                break;
            ++p;
        }
        next_ = p + 1;
        __atomic_store_n(&tail_, p + 1, __ATOMIC_SEQ_CST);
        return true;
    }

    // Из любого числа потоков. false — очередь пуста.
    bool dequeue(int& out) {
        for (;;) {
            if (__atomic_load_n(&head_, __ATOMIC_SEQ_CST) >= __atomic_load_n(&tail_, __ATOMIC_SEQ_CST))
                return false;
            const int64_t i = __atomic_fetch_add(&head_, 1, __ATOMIC_SEQ_CST);
            int64_t* seg = __atomic_load_n(&dir_[i >> kSegShift], __ATOMIC_SEQ_CST);
            if (!seg) return false;
            const int64_t v = __atomic_exchange_n(&seg[i & kSegMask], kTaken, __ATOMIC_SEQ_CST);
            if (v != kEmpty && v != kTaken) {
                out = static_cast<int>(v);
                return true;
            }
        }
    }

    bool empty() const {
        return __atomic_load_n(&head_, __ATOMIC_SEQ_CST) >= __atomic_load_n(&tail_, __ATOMIC_SEQ_CST);
    }

private:
    void ensure(int64_t k) {
        if (dir_[k]) return;
        int64_t* s = new int64_t[kSegSize];
        for (int64_t i = 0; i < kSegSize; ++i) s[i] = kEmpty;
        __atomic_store_n(&dir_[k], s, __ATOMIC_SEQ_CST);
    }

    int64_t* dir_[kDirSize];
    int64_t head_;
    int64_t tail_;
    int64_t next_;  // индекс слота для следующей записи, трогает только писатель
};
