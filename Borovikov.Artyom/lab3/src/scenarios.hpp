#pragma once

struct Options {
    int n = 1000;         // число элементов в тестах корректности
    int benchN = 5000;    // число элементов в замерах
    int maxThreads = 8;   // максимум одновременных потоков (писатели + читатели)
    int runs = 5;         // запусков на конфигурацию
    int writers = 0;      // 0 — перебирать все конфигурации (только для bench)
    int readers = 0;
    unsigned seed = 42;
};

bool runTests(const Options& o);
void runBench(const Options& o);
