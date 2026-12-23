#pragma once
#include <climits>
#include <pthread.h>
#include <vector>

// Множество на связном списке с "ленивой" синхронизацией.
// Значения INT_MIN и INT_MAX зарезервированы под барьерные узлы.
class LazySet {
    struct Node {
        int key;
        Node* next;
        int marked;
        pthread_mutex_t lock;
        Node(int k, Node* n) : key(k), next(n), marked(0) { pthread_mutex_init(&lock, nullptr); }
        ~Node() { pthread_mutex_destroy(&lock); }
    };

public:
    LazySet() {
        tail_ = new Node(INT_MAX, nullptr);
        head_ = new Node(INT_MIN, tail_);
        pthread_mutex_init(&retiredLock_, nullptr);
    }
    ~LazySet() {
        for (Node* n = head_; n;) {
            Node* next = n->next;
            delete n;
            n = next;
        }
        for (size_t i = 0; i < retired_.size(); ++i) delete retired_[i];
        pthread_mutex_destroy(&retiredLock_);
    }
    LazySet(const LazySet&) = delete;
    LazySet& operator=(const LazySet&) = delete;

    bool add(int item) {
        for (;;) {
            Node *pred, *curr;
            locate(item, pred, curr);
            pthread_mutex_lock(&pred->lock);
            pthread_mutex_lock(&curr->lock);
            if (validate(pred, curr)) {
                const bool added = curr->key != item;
                if (added) store(&pred->next, new Node(item, curr));
                unlockBoth(pred, curr);
                return added;
            }
            unlockBoth(pred, curr);
        }
    }

    bool remove(int item) {
        for (;;) {
            Node *pred, *curr;
            locate(item, pred, curr);
            pthread_mutex_lock(&pred->lock);
            pthread_mutex_lock(&curr->lock);
            if (validate(pred, curr)) {
                const bool found = curr->key == item;
                if (found) {
                    __atomic_store_n(&curr->marked, 1, __ATOMIC_SEQ_CST);
                    store(&pred->next, load(&curr->next));
                    retire(curr);
                }
                unlockBoth(pred, curr);
                return found;
            }
            unlockBoth(pred, curr);
        }
    }

    bool contains(int item) const {
        Node* curr = head_;
        while (curr->key < item) curr = load(&curr->next);
        return curr->key == item && !__atomic_load_n(&curr->marked, __ATOMIC_SEQ_CST);
    }

private:
    static Node* load(Node* const* p) { return __atomic_load_n(p, __ATOMIC_SEQ_CST); }
    static void store(Node** p, Node* v) { __atomic_store_n(p, v, __ATOMIC_SEQ_CST); }
    static void unlockBoth(Node* pred, Node* curr) {
        pthread_mutex_unlock(&curr->lock);
        pthread_mutex_unlock(&pred->lock);
    }

    void locate(int key, Node*& pred, Node*& curr) const {
        pred = head_;
        curr = load(&pred->next);
        while (curr->key < key) {
            pred = curr;
            curr = load(&curr->next);
        }
    }

    static bool validate(Node* pred, Node* curr) {
        return !__atomic_load_n(&pred->marked, __ATOMIC_SEQ_CST) &&
               !__atomic_load_n(&curr->marked, __ATOMIC_SEQ_CST) && load(&pred->next) == curr;
    }

    // Удалённые узлы освобождаются только в деструкторе: читатели могут ещё идти по ним.
    void retire(Node* n) {
        pthread_mutex_lock(&retiredLock_);
        retired_.push_back(n);
        pthread_mutex_unlock(&retiredLock_);
    }

    Node* head_;
    Node* tail_;
    std::vector<Node*> retired_;
    pthread_mutex_t retiredLock_;
};
