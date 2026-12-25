#include "../ldv_analysis.h"
#include "../bench/exact.h"
#include <algorithm>
#include <random>
#include <stdexcept>

using U = uint64_t;
void check(const vector<U> &trace) {
    LDVAnalysis stream(4), sized(trace.size());
    exact::Analyzer<exact::BennettKruskal> bk(trace.size());
    exact::Analyzer<exact::Fenwick> fenwick(trace.size());
    exact::Analyzer<exact::Online> online(0);
    vector<U> stack, bins(32);
    for (U key : trace) {
        auto p = find(stack.begin(), stack.end(), key);
        U expected = p == stack.end() ? UINT64_MAX : U(p - stack.begin()) + 1;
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
    // Force old occurrences to span several tree doublings and word edges.
    vector<U> trace;
    for (U i = 0; i < 4097; ++i) trace.push_back(i);
    for (U i = 0; i < 4097; ++i) trace.push_back(i);
    check(trace);
    cout << "Exact distances, bins, growth and reset passed\n";
}
