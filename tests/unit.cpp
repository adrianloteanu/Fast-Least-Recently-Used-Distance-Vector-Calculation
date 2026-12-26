#include "../bench/wide.h"
#include "../ldv_variants.h"
#include "../ldv_aligned.h"
#include "../ldv_packed.h"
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
void checkCompaction() {
    // Arrange duplicate final keys just before repacking, then reuse
    // the third-newest key. Test both sides of the 25% threshold.
    for (Key keys : {1, 2, 3, 63, 64, 65, 127, 128, 255, 256, 257, 1024, 1025}) {
        Analyzer a(4096);
        LDVAnalysis control;
        for (Key i = 0; i < 26000; ++i) {
            Key key = i % keys;
            if (i == 4095) key = 4094 % keys;
            if (i == 4096) key = 4092 % keys;
            require(a.do_transaction(key) == control.do_transaction(key), "relabel changed rank");
            if (i == 4096) {
                require(a.getCompactions() == (keys <= 1024 ? 1u : 0u), "wrong growth policy");
                require(a.getCurrentInternalSize() == (keys <= 1024 ? 4096u : 8192u), "capacity");
            }
        }
        require(a.getCompactions() > 1 && a.getProcessedRefs() == 26000, "repeated compaction");
        require(a.getDistanceVector() == control.getDistanceVector(), "compaction histogram");
        a.reset();
        require(!a.getCompactions() && a.do_transaction(0) == cold, "reset after compaction");
    }
    // Preserve a dormant key through multiple repacks, then force growth.
    Analyzer a(4096);
    LDVAnalysis control;
    for (Key i = 0; i < 24000; ++i) {
        Key key = (i == 0 || i == 23999) ? 0 : (i < 12000 ? 1 + i % 31 : i);
        require(a.do_transaction(key) == control.do_transaction(key), "growth after compaction");
    }
    require(a.getCompactions() >= 2 && a.getCurrentInternalSize() > 4096, "mixed workload");
}

template<class Analyzer>
void thresholds() {
    for (const auto &p : std::vector<std::pair<std::string, Key>>{
            {"12.5", 64}, {"25", 128}, {"50", 256}, {"75", 384}}) {
        for (Key n : {p.second - 1, p.second, p.second + 1}) {
            Analyzer a(512, ldv_stream::CompactionLimit(p.first));
            // With n keys in a loop the one-based position is always n.
            // Repeat after reset to catch a lost non-default threshold.
            for (int round = 0; round < 2; ++round) {
                for (Key i = 0; i < 4096; ++i) {
                    Key key = (i % n) ? i % n : UINT64_MAX;
                    require(a.do_transaction(key) == (i < n ? cold : n), "threshold rank");
                    if (i == 512 && round == 0) {
                        require(a.getCompactions() == Key(n <= p.second), "threshold decision");
                        require(a.getCurrentInternalSize() == (n <= p.second ? 512u : 1024u),
                                "threshold growth");
                    }
                }
                Key cap = n <= p.second ? 512 : 1024;
                require(a.getCompactions() == (4096 - n - 1) / (cap - n), "repack frequency");
                a.reset();
            }
        }
    }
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
    // Select keys whose initial bucket is zero even after the table
    // reaches 1024 slots. Rehashing must preserve the entire probe chain.
    LDVNeonWideFlat flat;
    std::vector<Key> collision;
    for (Key key = 0; collision.size() < 512; ++key) {
        if (((key ^ (key >> 32)) * 0x9e3779b97f4a7c15ULL) >> 54) continue;
        collision.push_back(key);
        require(flat.do_transaction(key) == cold, "collision on insert");
    }
    for (Key i = 0; i < 8192; ++i)
        require(flat.do_transaction(collision[i % 512]) == 512, "collision after growth");
    flat.reset();
    require(flat.do_transaction(0) == cold, "flat reset after rehash");
    thresholds<LDVCompactWideFlat>();
    thresholds<BKWideFlat>();
    thresholds<FenwickWideFlat>();
    thresholds<LDVCompactWide>();
    thresholds<BKCompactFlat>();
    thresholds<FenwickCompactFlat>();
    checkCompaction<LDVCompactWideFlat>();
    checkCompaction<BKWideFlat>();
    checkCompaction<FenwickWideFlat>();
    checkCompaction<BKCompactFlat>();
    checkCompaction<FenwickCompactFlat>();
    checkCompaction<LDVCompact>();
    checkCompaction<LDVCompactWide>();
    run<LDVAnalysis>("baseline");
    run<LDVPacked>("packed");
    run<LDVPruned>("pruned");
    run<LDVUnrolled>("unrolled");
    run<LDVPackedPruned>("packed-pruned");
    run<LDVCombined>("combined");
    run<LDVScan>("scan");
    run<LDVCompactWide>("compact256");
    run<LDVCompact>("compact");
    run<LDVNeonWideFlat>("neon256-flat");
    run<LDVCompactWideFlat>("compact256-flat");
    run<BKWideFlat>("bk256");
    run<FenwickWideFlat>("fenwick256");
    run<BKStreamFlat>("bk-stream-flat");
    run<BKCompactFlat>("bk-compact-flat");
    run<FenwickStreamFlat>("fenwick-stream-flat");
    run<FenwickCompactFlat>("fenwick-compact-flat");
    run<LDVNeonWide>("neon256");
    run<LDVNeon>("neon");
    run<LDVWide>("wide");
    run<LDVNarrow>("narrow");
    run<LDVParent>("parent");
    run<LDVAdjacent>("adjacent");
    run<LDVSuffix>("suffix");
    run<LDVFlat>("flat");
    run<LDVDeferred>("deferred");
    run<LDVFused>("fused");
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
