#include "scenarios.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unistd.h>

static void usage() {
    std::fprintf(stderr,
                 "usage: lab3 [test|bench|all] [--n N] [--bench-n N] [--max-threads T] [--runs K]\n"
                 "            [--writers W] [--readers R] [--seed S]\n");
}

int main(int argc, char** argv) {
    Options o;
    const long cpus = sysconf(_SC_NPROCESSORS_ONLN);
    o.maxThreads = cpus < 2 ? 2 : (cpus > 8 ? 8 : static_cast<int>(cpus));

    const char* mode = "all";
    int i = 1;
    if (i < argc && argv[i][0] != '-') mode = argv[i++];
    if (std::strcmp(mode, "test") && std::strcmp(mode, "bench") && std::strcmp(mode, "all")) {
        usage();
        return 2;
    }

    for (; i < argc; i += 2) {
        const long v = (i + 1 < argc) ? std::atol(argv[i + 1]) : -1;
        if (v <= 0) {
            usage();
            return 2;
        }
        if (!std::strcmp(argv[i], "--n")) o.n = static_cast<int>(v);
        else if (!std::strcmp(argv[i], "--bench-n")) o.benchN = static_cast<int>(v);
        else if (!std::strcmp(argv[i], "--max-threads")) o.maxThreads = static_cast<int>(v);
        else if (!std::strcmp(argv[i], "--runs")) o.runs = static_cast<int>(v);
        else if (!std::strcmp(argv[i], "--writers")) o.writers = static_cast<int>(v);
        else if (!std::strcmp(argv[i], "--readers")) o.readers = static_cast<int>(v);
        else if (!std::strcmp(argv[i], "--seed")) o.seed = static_cast<unsigned>(v);
        else {
            usage();
            return 2;
        }
    }
    if (o.maxThreads < 2) o.maxThreads = 2;

    bool ok = true;
    if (!std::strcmp(mode, "test") || !std::strcmp(mode, "all")) ok = runTests(o);
    if (!std::strcmp(mode, "bench") || !std::strcmp(mode, "all")) runBench(o);
    return ok ? 0 : 1;
}
