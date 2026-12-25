#include "../ldv_variants.h"
#include "../ldv_stream.h"
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using Key = uint64_t;
constexpr Key cold = UINT64_MAX;

void require(bool condition, const std::string &message) {
    if (!condition) throw std::runtime_error(message);
}

template<class Analyzer>
void referenceExample() {
    Analyzer a;
    const Key keys[] = {1, 2, 3, 1, 1, 4, 5, 2, 1};
    const Key expected[] = {cold, cold, cold, 3, 1, cold, cold, 5, 4};
    for (size_t i = 0; i < 9; ++i)
        require(a.do_transaction(keys[i]) == expected[i], "example position " + std::to_string(i));
    std::vector<Key> bins(32);
    bins[0] = bins[1] = 1;
    bins[2] = 2;
    bins[31] = 5;
    require(a.getDistanceVector() == bins, "example histogram");
}

template<class Analyzer>
void shortGapsAndFullWidthKeys() {
    Analyzer a;
    // A, B, B, A has one distinct intervening key. A, B, C, A has two.
    require(a.do_transaction(UINT64_MAX) == cold, "maximum key must be accepted");
    require(a.do_transaction(0) == cold, "zero key must be accepted");
    require(a.do_transaction(0) == 1, "immediate repeat");
    require(a.do_transaction(UINT64_MAX) == 2, "duplicate intervening key");
    require(a.do_transaction(0) == 2, "gap of two");
    require(a.do_transaction(Key(1) << 63) == cold, "high bit must be preserved");
    require(a.do_transaction(UINT64_MAX) == 3, "two distinct intervening keys");
}

template<class Analyzer>
void histogramEdges() {
    // All keys are distinct, then the oldest key is reused. Its one-based
    // position must equal the number of distinct keys in the prefix.
    struct Case { Key count; unsigned bin; };
    const Case cases[] = {{1,0}, {2,1}, {3,1}, {4,2}, {7,2}, {8,3},
                          {63,5}, {64,6}, {65,6}, {127,6}, {128,7}, {129,7},
                          {255,7}, {256,8}, {257,8}, {4095,11}, {4096,12}, {4097,12}};
    for (Case c : cases) {
        Analyzer a(4);
        for (Key i = 0; i < c.count; ++i)
            require(a.do_transaction(i) == cold, "first touch");
        require(a.do_transaction(0) == c.count, "position at " + std::to_string(c.count));
        std::vector<Key> bins(32);
        bins[c.bin] = 1;
        bins[31] = c.count;
        require(a.getDistanceVector() == bins, "bin at " + std::to_string(c.count));
    }
}

template<class Analyzer>
void growthAndReset() {
    Analyzer a(4096);
    for (Key i = 0; i < 4096; ++i) a.do_transaction(i);
    require(a.getCurrentInternalSize() == 4096, "grew before capacity");
    require(a.do_transaction(0) == 4096, "oldest position across growth");
    require(a.getCurrentInternalSize() == 8192, "did not double");
    require(a.do_transaction(4095) == 2, "newest old position across growth");
    require(a.getProcessedRefs() == 4098, "lost references while growing");
    a.reset();
    require(a.getProcessedRefs() == 0, "reset count");
    require(a.getDistanceVector() == std::vector<Key>(32), "reset histogram");
    require(a.do_transaction(4095) == cold, "stale last occurrence");
    require(a.do_transaction(4095) == 1, "first repeat after reset");
}

template<class Analyzer>
void run(const std::string &name) {
    try {
        referenceExample<Analyzer>();
        shortGapsAndFullWidthKeys<Analyzer>();
        histogramEdges<Analyzer>();
        growthAndReset<Analyzer>();
    } catch (const std::exception &e) {
        throw std::runtime_error(name + ": " + e.what());
    }
    std::cout << "Passed four unit tests for " << name << '\n';
}
}

int main() try {
    run<LDVAnalysis>("baseline");
    run<LDVPacked>("packed");
    run<LDVPruned>("pruned");
    run<LDVUnrolled>("unrolled");
    run<LDVPackedPruned>("packed-pruned");
    run<LDVCombined>("combined");
    run<LDVScan>("scan");
    run<LDVAdjacent>("adjacent");
    run<LDVSuffix>("suffix");
    run<LDVFlat>("flat");
    run<LDVDeferred>("deferred");
    run<LDVFused>("fused");
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
