#include "../bench/wide.h"
#include "../ldv_variants.h"
#include "../ldv_aligned.h"
#include "../ldv_stream.h"
#include "../bench/exact.h"
#include <algorithm>
#include <random>
#include <stdexcept>

using U = uint64_t;
template<class Variant>
void checkVariant(const vector<U> &trace, const vector<U> &distances,
                  const vector<U> &bins, const char *name) {
    for (U hint : {U(4), U(trace.size())}) {
        Variant v(hint);
        for (size_t i = 0; i < trace.size(); ++i) {
            if (v.do_transaction(trace[i]) != distances[i])
                throw runtime_error(string(name) + " mismatch at " + to_string(i));
        }
        if (v.getProcessedRefs() != trace.size() || v.getDistanceVector() != bins)
            throw runtime_error(string(name) + " histogram mismatch");
        v.reset();
        if (v.getProcessedRefs() || v.getDistanceVector() != vector<U>(32))
            throw runtime_error(string(name) + " reset failed");
        for (size_t i = 0; i < min<size_t>(trace.size(), 300); ++i)
            if (v.do_transaction(trace[i]) != distances[i])
                throw runtime_error(string(name) + " stale state after reset");
    }
}

void check(const vector<U> &trace) {
    LDVAnalysis stream(4), sized(trace.size());
    exact::Analyzer<exact::BennettKruskal> bk(trace.size());
    exact::Analyzer<exact::Fenwick> fenwick(trace.size());
    exact::Analyzer<exact::Online> online(0);
    vector<U> stack, bins(32), distances;
    for (U key : trace) {
        auto p = find(stack.begin(), stack.end(), key);
        U expected = p == stack.end() ? UINT64_MAX : U(p - stack.begin()) + 1;
        distances.push_back(expected);
        if (p != stack.end()) stack.erase(p);
        stack.insert(stack.begin(), key);
        unsigned bin = 0;
        while (bin < 31 && (U(2) << bin) <= expected) ++bin;
        ++bins[bin];
        if (stream.do_transaction(key) != expected || sized.do_transaction(key) != expected ||
            bk.do_transaction(key) != expected || fenwick.do_transaction(key) != expected ||
            online.do_transaction(key) != expected)
            throw runtime_error("distance mismatch at reference " + to_string(stream.getProcessedRefs()));
    }
    checkVariant<LDVPacked>(trace, distances, bins, "packed");
    checkVariant<LDVPruned>(trace, distances, bins, "pruned");
    checkVariant<LDVUnrolled>(trace, distances, bins, "unrolled");
    checkVariant<LDVPackedPruned>(trace, distances, bins, "packed-pruned");
    checkVariant<LDVCombined>(trace, distances, bins, "combined");
    checkVariant<LDVScan>(trace, distances, bins, "scan");
    checkVariant<LDVCompactWide>(trace, distances, bins, "compact256");
    checkVariant<LDVCompact>(trace, distances, bins, "compact");
    checkVariant<LDVNeonWideFlat>(trace, distances, bins, "neon256-flat");
    checkVariant<LDVCompactWideFlat>(trace, distances, bins, "compact256-flat");
    checkVariant<BKWideFlat>(trace, distances, bins, "bk256");
    checkVariant<FenwickWideFlat>(trace, distances, bins, "fenwick256");
    checkVariant<BKStreamFlat>(trace, distances, bins, "bk-stream-flat");
    checkVariant<BKCompactFlat>(trace, distances, bins, "bk-compact-flat");
    checkVariant<FenwickStreamFlat>(trace, distances, bins, "fenwick-stream-flat");
    checkVariant<FenwickCompactFlat>(trace, distances, bins, "fenwick-compact-flat");
    checkVariant<LDVNeonWide>(trace, distances, bins, "neon256");
    checkVariant<LDVNeon>(trace, distances, bins, "neon");
    checkVariant<LDVWide>(trace, distances, bins, "wide");
    checkVariant<LDVNarrow>(trace, distances, bins, "narrow");
    checkVariant<LDVParent>(trace, distances, bins, "parent");
    checkVariant<LDVAdjacent>(trace, distances, bins, "adjacent");
    checkVariant<LDVSuffix>(trace, distances, bins, "suffix");
    checkVariant<LDVFlat>(trace, distances, bins, "flat");
    checkVariant<LDVDeferred>(trace, distances, bins, "deferred");
    checkVariant<LDVFused>(trace, distances, bins, "fused");
    for (auto a : {&stream, &sized}) {
        if (a->getProcessedRefs() != trace.size() || a->getDistanceVector() != bins)
            throw runtime_error("counter mismatch");
        a->reset();
        if (a->getProcessedRefs() || a->getDistanceVector() != vector<U>(32) ||
            a->do_transaction(0) != UINT64_MAX || a->do_transaction(0) != 1)
            throw runtime_error("reset failed");
    }
}

int main() {
    check({});
    check({1, 2, 3, 1, 1, 4, 5, 2, 1});
    check({0, UINT64_MAX, UINT64_MAX, 0, UINT64_MAX, 0});
    // Exhaust every length-9 trace over three keys.
    for (unsigned code = 0; code < 19683; ++code) {
        vector<U> trace;
        unsigned x = code;
        for (int i = 0; i < 9; ++i, x /= 3) trace.push_back(x % 3);
        check(trace);
    }
    mt19937_64 random(42);
    for (U m : {1, 2, 3, 7, 31, 63, 64, 65, 257, 1024}) {
        vector<U> trace(32769);
        for (auto &key : trace) key = random() % m;
        check(trace);
    }
    // Exercise full-width, aligned keys across multiple map and tree
    // resizes, including an old key near the start of each power of two.
    vector<U> aligned;
    for (U i = 0; i < 17000; ++i) {
        aligned.push_back((random() % 700) << 48);
        if ((i & (i + 1)) == 0) aligned.push_back(UINT64_MAX);
    }
    check(aligned);
    // Force old occurrences to span several tree doublings and word edges.
    vector<U> trace;
    for (U i = 0; i < 4097; ++i) trace.push_back(i);
    for (U i = 0; i < 4097; ++i) trace.push_back(i);
    check(trace);
    cout << "Exact distances, bins, growth and reset passed\n";
}
