// Optional standalone driver for the authors' Increment-and-Freeze code.
// No cache cutoff: recover exact counts from first differences of cumulative hits.
#include "../binary.h"
#include "guard.h"
#include "bounded_iaf.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <iomanip>
#include <iostream>
#include <sys/resource.h>

int main() try {
    using Clock = std::chrono::steady_clock;
    BenchmarkGuard guard;
    auto start = Clock::now();
    BoundedIAF iaf;
    uint64_t n = 0;
    readBinary(STDIN_FILENO, [&](uint64_t key) {
        iaf.memory_access(key);
        ++n;
    }, guard);
    auto curve = iaf.get_success_function();
    std::array<uint64_t, 32> bins{};
    uint64_t cold = n;
    for (size_t i = 1; i < curve.size(); ++i) {
        if (curve[i] < curve[i - 1] || curve[i] > n)
            throw std::runtime_error("invalid hit count");
        uint64_t hits = curve[i] - curve[i - 1];
        cold -= hits;
        bins[std::min(31, 63 - __builtin_clzll(i))] += hits;
    }
    bins[31] += cold;
    double seconds = std::chrono::duration<double>(Clock::now() - start).count();
    guard.check();
    double rss = peakMiB();
    std::cout << "iaf," << n << ',' << cold << ',' << std::fixed << std::setprecision(6)
              << seconds << ',' << rss << ','; // no per-access digest available
    for (auto b : bins) std::cout << ',' << b;
    std::cout << std::endl;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
