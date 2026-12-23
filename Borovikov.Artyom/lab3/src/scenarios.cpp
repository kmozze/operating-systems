#include "scenarios.hpp"

#include "lazy_set.hpp"
#include "mcsp_queue.hpp"
#include "threads.hpp"

#include <algorithm>
#include <cstdio>
#include <random>
#include <string>

namespace {

typedef std::vector<std::vector<int> > Partition;

std::vector<int> range(int n) {
    std::vector<int> v(n);
    for (int i = 0; i < n; ++i) v[i] = i;
    return v;
}

std::vector<int> shuffled(int n, std::mt19937& rng) {
    std::vector<int> v = range(n);
    std::shuffle(v.begin(), v.end(), rng);
    return v;
}

// Потоки получают значения i, i + parts, i + 2*parts, ... (1,3,5 и 2,4,6).
Partition fixedPartition(int n, int parts) {
    Partition p(parts);
    for (int i = 0; i < n; ++i) p[i % parts].push_back(i);
    return p;
}

Partition randomPartition(int n, int parts, std::mt19937& rng) {
    const std::vector<int> v = shuffled(n, rng);
    Partition p(parts);
    for (int i = 0; i < n; ++i) p[static_cast<long long>(i) * parts / n].push_back(v[i]);
    return p;
}

bool report(bool ok, const char* name, const char* test, int w, int r) {
    std::printf("[%s] %-9s %-8s writers=%d readers=%d\n", ok ? " OK " : "FAIL", name, test, w, r);
    return ok;
}

bool isRange(std::vector<int> v, int n) {
    std::sort(v.begin(), v.end());
    return v == range(n);
}

// ---------- LazySet ----------

bool setBasic() {
    LazySet s;
    bool ok = !s.contains(5);
    ok = ok && s.add(5) && !s.add(5) && s.contains(5);
    ok = ok && s.remove(5) && !s.remove(5) && !s.contains(5);
    ok = ok && s.add(-3) && s.add(7) && s.contains(-3) && s.contains(7);
    return ok;
}

// Каждый писатель добавляет все значения в своём порядке: true должно вернуться ровно n раз.
bool setWriters(int n, int w, unsigned seed) {
    std::mt19937 rng(seed);
    LazySet set;
    std::vector<std::vector<int> > orders(w);
    for (int i = 0; i < w; ++i) orders[i] = shuffled(n, rng);
    std::vector<int> added(w, 0);
    ThreadGroup g;
    for (int i = 0; i < w; ++i)
        g.add([&, i] {
            for (size_t k = 0; k < orders[i].size(); ++k)
                if (set.add(orders[i][k])) ++added[i];
        });
    g.run();
    int total = 0;
    for (int i = 0; i < w; ++i) total += added[i];
    bool ok = total == n;
    for (int i = 0; i < n; ++i) ok = ok && set.contains(i);
    return ok;
}

bool setReaders(int n, int r, unsigned seed) {
    std::mt19937 rng(seed);
    LazySet set;
    for (int i = 0; i < n; ++i) set.add(i);
    const Partition parts = randomPartition(n, r, rng);
    std::vector<std::vector<int> > got(r);
    ThreadGroup g;
    for (int i = 0; i < r; ++i)
        g.add([&, i] {
            for (size_t k = 0; k < parts[i].size(); ++k)
                if (set.remove(parts[i][k])) got[i].push_back(parts[i][k]);
        });
    g.run();
    std::vector<int> all;
    for (int i = 0; i < r; ++i) all.insert(all.end(), got[i].begin(), got[i].end());
    bool ok = isRange(all, n);
    for (int i = 0; i < n; ++i) ok = ok && !set.contains(i) && !set.remove(i);
    return ok;
}

bool setGeneral(int n, int w, int r, unsigned seed) {
    std::mt19937 rng(seed);
    LazySet set;
    std::vector<int> check(n, 0);
    const Partition wp = randomPartition(n, w, rng);
    const Partition rp = randomPartition(n, r, rng);
    ThreadGroup g;
    for (int i = 0; i < w; ++i)
        g.add([&, i] {
            for (size_t k = 0; k < wp[i].size(); ++k) set.add(wp[i][k]);
        });
    for (int i = 0; i < r; ++i)
        g.add([&, i] {
            for (size_t k = 0; k < rp[i].size(); ++k) {
                Backoff b;
                while (!set.remove(rp[i][k])) b.wait();
                __sync_fetch_and_add(&check[rp[i][k]], 1);
            }
        });
    g.run();
    bool ok = true;
    for (int i = 0; i < n; ++i) ok = ok && check[i] == 1 && !set.contains(i);
    return ok;
}

// ---------- McspQueue ----------

bool queueBasic() {
    McspQueue q;
    int v = 0;
    bool ok = q.empty() && !q.dequeue(v);
    ok = ok && q.enqueue(1) && q.enqueue(-2) && q.enqueue(3) && !q.empty();
    ok = ok && q.dequeue(v) && v == 1 && q.dequeue(v) && v == -2 && q.dequeue(v) && v == 3;
    ok = ok && q.empty() && !q.dequeue(v) && q.enqueue(9) && q.dequeue(v) && v == 9;
    return ok;
}

bool queueWriter(int n, unsigned seed) {
    std::mt19937 rng(seed);
    McspQueue q;
    const std::vector<int> data = shuffled(n, rng);
    ThreadGroup g;
    g.add([&] {
        for (size_t k = 0; k < data.size(); ++k) q.enqueue(data[k]);
    });
    g.run();
    std::vector<int> out;
    int v;
    while (q.dequeue(v)) out.push_back(v);
    return out == data && q.empty();  // FIFO: порядок записи сохраняется
}

bool queueReaders(int n, int r) {
    McspQueue q;
    for (int i = 0; i < n; ++i) q.enqueue(i);
    std::vector<std::vector<int> > got(r);
    ThreadGroup g;
    for (int i = 0; i < r; ++i)
        g.add([&, i] {
            int v;
            while (q.dequeue(v)) got[i].push_back(v);
        });
    g.run();
    std::vector<int> all;
    for (int i = 0; i < r; ++i) all.insert(all.end(), got[i].begin(), got[i].end());
    return isRange(all, n) && q.empty();
}

bool queueGeneral(int n, int r) {
    McspQueue q;
    std::vector<int> check(n, 0);
    int consumed = 0;
    ThreadGroup g;
    g.add([&] {
        for (int i = 0; i < n; ++i) q.enqueue(i);
    });
    for (int i = 0; i < r; ++i)
        g.add([&] {
            Backoff b;
            int v;
            while (__atomic_load_n(&consumed, __ATOMIC_SEQ_CST) < n) {
                if (q.dequeue(v)) {
                    __sync_fetch_and_add(&check[v], 1);
                    __sync_fetch_and_add(&consumed, 1);
                    b.progress();
                } else {
                    b.wait();
                }
            }
        });
    g.run();
    bool ok = q.empty();
    for (int i = 0; i < n; ++i) ok = ok && check[i] == 1;
    return ok;
}

// ---------- замеры ----------

typedef std::vector<double> Times;

Times benchSet(const Partition& wdata, const Partition& rdata) {
    LazySet set;
    ThreadGroup g;
    for (size_t i = 0; i < wdata.size(); ++i)
        g.add([&, i] {
            for (size_t k = 0; k < wdata[i].size(); ++k) set.add(wdata[i][k]);
        });
    for (size_t i = 0; i < rdata.size(); ++i)
        g.add([&, i] {
            for (size_t k = 0; k < rdata[i].size(); ++k) {
                Backoff b;
                while (!set.remove(rdata[i][k])) b.wait();
            }
        });
    return g.run();
}

// Единственный писатель записывает данные всех писателей подряд.
Times benchQueue(const Partition& wdata, int r, int n) {
    std::vector<int> all;
    for (size_t i = 0; i < wdata.size(); ++i) all.insert(all.end(), wdata[i].begin(), wdata[i].end());
    McspQueue q;
    int consumed = 0;
    ThreadGroup g;
    g.add([&] {
        for (size_t k = 0; k < all.size(); ++k) q.enqueue(all[k]);
    });
    for (int i = 0; i < r; ++i)
        g.add([&] {
            Backoff b;
            int v;
            while (__atomic_load_n(&consumed, __ATOMIC_SEQ_CST) < n) {
                if (q.dequeue(v)) {
                    __sync_fetch_and_add(&consumed, 1);
                    b.progress();
                } else {
                    b.wait();
                }
            }
        });
    return g.run();
}

void benchConfig(const Options& o, int w, int r) {
    const int n = o.benchN;
    const int cols = 4;
    const int threads = w + r;
    std::vector<Times> sum(cols, Times(threads, 0.0));
    Times maxSum(cols, 0.0);

    for (int run = 0; run < o.runs; ++run) {
        std::mt19937 rng(o.seed + run);
        const Partition wr = randomPartition(n, w, rng), rr = randomPartition(n, r, rng);
        const Partition wf = fixedPartition(n, w), rf = fixedPartition(n, r);
        Times t[cols];
        t[0] = benchSet(wr, rr);
        t[1] = benchSet(wf, rf);
        for (int c = 2; c < cols; ++c) {
            const Times q = benchQueue(c == 2 ? wr : wf, r, n);
            t[c].assign(threads, -1.0);
            t[c][0] = q[0];
            for (int j = 0; j < r; ++j) t[c][w + j] = q[1 + j];
        }
        for (int c = 0; c < cols; ++c) {
            double mx = 0;
            for (int i = 0; i < threads; ++i) {
                if (t[c][i] < 0) continue;
                sum[c][i] += t[c][i];
                mx = std::max(mx, t[c][i]);
            }
            maxSum[c] += mx;
        }
    }

    std::printf("\nwriters=%d readers=%d n=%d runs=%d, avg thread time, ms\n", w, r, n, o.runs);
    std::printf("%-10s %12s %12s %14s %14s\n", "thread", "Set/random", "Set/fixed", "Queue/random", "Queue/fixed");
    for (int i = 0; i < threads; ++i) {
        const std::string name = i < w ? "writer" + std::to_string(i) : "reader" + std::to_string(i - w);
        std::printf("%-10s", name.c_str());
        for (int c = 0; c < cols; ++c) {
            if (c >= 2 && i < w && i > 0)
                std::printf(c == 2 ? " %12s" : " %14s", "-");
            else
                std::printf(c < 2 ? " %12.3f" : " %14.3f", sum[c][i] / o.runs * 1000);
        }
        std::printf("\n");
    }
    std::printf("%-10s %12.3f %12.3f %14.3f %14.3f\n", "total", maxSum[0] / o.runs * 1000,
                maxSum[1] / o.runs * 1000, maxSum[2] / o.runs * 1000, maxSum[3] / o.runs * 1000);
}

}  // namespace

bool runTests(const Options& o) {
    bool all = true;
    const int n = o.n, m = o.maxThreads;
    unsigned seed = o.seed;

    all &= report(setBasic(), "LazySet", "basic", 1, 1);
    for (int w = 1; w < m; ++w) all &= report(setWriters(n, w, seed++), "LazySet", "writers", w, 0);
    for (int r = 1; r < m; ++r) all &= report(setReaders(n, r, seed++), "LazySet", "readers", 0, r);
    for (int w = 1; w < m; ++w)
        for (int r = 1; w + r <= m; ++r)
            all &= report(setGeneral(n, w, r, seed++), "LazySet", "general", w, r);

    all &= report(queueBasic(), "McspQueue", "basic", 1, 1);
    all &= report(queueWriter(n, seed++), "McspQueue", "writers", 1, 0);
    for (int r = 1; r < m; ++r) all &= report(queueReaders(n, r), "McspQueue", "readers", 0, r);
    for (int r = 1; r < m; ++r) all &= report(queueGeneral(n, r), "McspQueue", "general", 1, r);

    std::printf("\n%s\n", all ? "ALL TESTS PASSED" : "SOME TESTS FAILED");
    return all;
}

void runBench(const Options& o) {
    if (o.writers > 0 && o.readers > 0) {
        benchConfig(o, o.writers, o.readers);
        return;
    }
    for (int w = 1; w < o.maxThreads; w *= 2)
        for (int r = 1; w + r <= o.maxThreads; r *= 2) benchConfig(o, w, r);
}
