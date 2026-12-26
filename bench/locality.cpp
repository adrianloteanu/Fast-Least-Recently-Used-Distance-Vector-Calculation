// Exact zero-based reuse-distance distribution for a diagnostic replay.
// Keep an array of counts, never a list of the individual references.
#include "../binary.h"
#include "../ldv_packed.h"
#include "guard.h"
#include <iostream>
#include <vector>

int main() try {
    using U = uint64_t;
    BenchmarkGuard guard;
    FenwickStreamFlat tree;
    std::vector<U> counts;
    U cold = 0, digest = 0;
    readBinary(STDIN_FILENO, [&](U key) {
        U d = tree.do_transaction(key);
        digest = digest * 1099511628211ULL + d;
        if (d == UINT64_MAX) ++cold;
        else {
            if (counts.size() < d) counts.resize(d);
            ++counts[d - 1];
        }
    }, guard);
    guard.check();
    U finite = tree.getProcessedRefs() - cold;
    std::cout << "refs,distinct,digest,lt64,lt256,lt4096,lt65536,lt1000000,p50,p90,p95,p99,p999,max\n"
              << tree.getProcessedRefs() << ',' << cold << ',' << digest;
    U cumulative = 0, i = 0;
    for (U bound : {64, 256, 4096, 65536, 1000000}) {
        while (i < counts.size() && i < bound) cumulative += counts[i++];
        std::cout << ',' << cumulative;
    }
    cumulative = i = 0;
    for (U p : {500, 900, 950, 990, 999, 1000}) {
        U rank = (finite / 1000) * p + ((finite % 1000) * p + 999) / 1000;
        while (cumulative < rank) cumulative += counts[i++];
        std::cout << ',';
        if (finite) std::cout << i - 1;
    }
    std::cout << '\n';
    return std::cout.flush() ? 0 : 1;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
