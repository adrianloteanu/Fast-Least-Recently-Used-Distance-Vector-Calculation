// Separate diagnostic replay. Time only the transaction at each capacity boundary.
#include "../binary.h"
#include "../ldv_aligned.h"
#include "../ldv_packed.h"
#include "guard.h"
#include "sweep.h"
#include <chrono>
#include <iomanip>
#include <iostream>
#include <string>

template<class Analyzer, class... Args>
void replay(Args... args) {
    using Clock = std::chrono::steady_clock;
    BenchmarkGuard guard;
    Analyzer a{args...};
    uint64_t digest = 0;
    readBinary(STDIN_FILENO, [&](uint64_t key) {
        uint64_t d;
        if (a.maintenanceDue()) {
            auto before = a.getCompactions();
            auto start = Clock::now();
            d = a.do_transaction(key);
            auto elapsed = Clock::now() - start;
            std::cout << a.getProcessedRefs() << ','
                      << (before == a.getCompactions() ? "grow" : "compact") << ','
                      << a.getCurrentInternalSize() << ',' << std::fixed << std::setprecision(3)
                      << std::chrono::duration<double, std::micro>(elapsed).count() << '\n';
        } else {
            d = a.do_transaction(key);
        }
        digest = digest * 1099511628211ULL + d;
    }, guard);
    guard.check();
    std::cout << a.getProcessedRefs() << ",end," << a.getCurrentInternalSize() << ',' << digest << '\n';
}

int main(int argc, char **argv) try {
    std::string name = argc == 2 ? argv[1] : "";
    auto limit = parseLimit(name);
    if (name == "parent") replay<LDVParent>();
    else if (name == "neon256") replay<LDVNeonWide>();
    else if (name == "compact") replay<LDVCompact>();
    else if (name == "neon256-flat") replay<LDVNeonWideFlat>();
    else if (name == "compact256-flat") replay<LDVCompactWideFlat>(_DEFAULT_TRACE_SIZE, limit);
    else if (name == "bk-stream-flat") replay<BKStreamFlat>();
    else if (name == "bk-compact-flat") replay<BKCompactFlat>(_DEFAULT_TRACE_SIZE, limit);
    else if (name == "fenwick-stream-flat") replay<FenwickStreamFlat>();
    else if (name == "fenwick-compact-flat") replay<FenwickCompactFlat>(_DEFAULT_TRACE_SIZE, limit);
    else if (name == "compact256") replay<LDVCompactWide>();
    else throw std::invalid_argument("usage: ldv-events METHOD (see bench/README.md)");
    return std::cout.flush() ? 0 : 1;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
