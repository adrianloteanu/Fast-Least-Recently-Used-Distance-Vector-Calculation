#include "../binary.h"
#include "guard.h"
#include "wide.h"
#include "sweep.h"
#include "../ldv_variants.h"
#include "../ldv_aligned.h"
#include "../ldv_stream.h"
#include "exact.h"
#include <array>
#include <chrono>
#include <sys/resource.h>
#include <sys/stat.h>
#include <iomanip>

using Clock = std::chrono::steady_clock;
using U = uint64_t;

// Give both external comparison kernels the identical flat position map.
template<class Tree>
struct FlatControl {
    ldv_stream::FlatPositions last;
    Tree tree;
    U pos = 0;
    explicit FlatControl(U n) : tree(n) {}
    U do_transaction(U key) {
        U old = last.replace(key, pos);
        return tree.access(old, pos++, last.size());
    }
};

struct Results {
    array<U, 32> bins{};
    U n = 0, cold = 0, digest = 0;
    void record(U d) {
        ++n;
        cold += d == UINT64_MAX;
        digest = digest * 1099511628211ULL + d;
    }
    template<class Analyzer>
    void consume(Analyzer &a, U key) {
        U d = a.do_transaction(key);
        record(d);
        ++bins[min(31, 63 - __builtin_clzll(d))];
    }
    template<bool P, bool C, bool I, bool S>
    void consume(LDVVariant<P,C,I,S> &a, U key) {
        record(a.do_transaction(key));
    }
    template<class Tree, class Map>
    void consume(ldv_stream::Analyzer<Tree, Map> &a, U key) {
        record(a.do_transaction(key));
    }
    template<unsigned W, bool V, bool C>
    void consume(LDVAligned<W,V,C> &a, U key) {
        record(a.do_transaction(key));
    }
    template<bool C, bool F>
    void consume(LDVFlatScan<C, F> &a, U key) { record(a.do_transaction(key)); }
    template<class Tree, bool C>
    void consume(ldv_stream::PackedStream<Tree, C> &a, U key) { record(a.do_transaction(key)); }
    void consume(LDVAnalysis &a, U key) {
        record(a.do_transaction(key)); // LDV already accumulates its bins
    }
    template<class Analyzer> void finish(Analyzer &) {}
    template<bool P, bool C, bool I, bool S>
    void finish(LDVVariant<P,C,I,S> &a) { readBins(a); }
    template<class Tree, class Map>
    void finish(ldv_stream::Analyzer<Tree, Map> &a) { readBins(a); }
    template<unsigned W, bool V, bool C>
    void finish(LDVAligned<W,V,C> &a) { readBins(a); }
    template<bool C, bool F>
    void finish(LDVFlatScan<C, F> &a) { readBins(a); }
    template<class Tree, bool C>
    void finish(ldv_stream::PackedStream<Tree, C> &a) { readBins(a); }
    void finish(LDVAnalysis &a) { readBins(a); }
    template<class Analyzer>
    void readBins(Analyzer &a) {
        auto v = a.getDistanceVector();
        copy(v.begin(), v.end(), bins.begin());
    }
};

template<class Analyzer, class... Args>
void run(const string &name, U hint, Args... args) {
    Results results;
    BenchmarkGuard guard;
    auto start = Clock::now();
    Analyzer a(hint, args...);
    readBinary(STDIN_FILENO, [&](U key) { results.consume(a, key); }, guard);
    results.finish(a);
    double seconds = chrono::duration<double>(Clock::now() - start).count();
    guard.check();
    double rss = peakMiB();
    cout << name << ',' << results.n << ',' << results.cold << ','
         << fixed << setprecision(6) << seconds << ',' << rss << ',' << results.digest;
    for (auto b : results.bins) cout << ',' << b;
    cout << endl;
}

int main(int argc, char **argv) try {
    if (argc != 2) throw runtime_error("usage: ldv-bench METHOD < trace.bin");
    string method = argv[1];
    auto limit = parseLimit(method);
    U n = 0;
    if (method == "ldv" || method == "bk" || method == "fenwick" ||
        method == "bk-flat" || method == "combined-sized") {
        struct stat st{};
        if (fstat(STDIN_FILENO, &st) || !S_ISREG(st.st_mode) || st.st_size % 8)
            throw runtime_error("expected a regular uint64 file");
        n = st.st_size / 8;
    }
    if (method == "ldv") run<LDVAnalysis>(method, n);
    else if (method == "stream") run<LDVAnalysis>(method, _DEFAULT_TRACE_SIZE);
    else if (method == "packed") run<LDVPacked>(method, _DEFAULT_TRACE_SIZE);
    else if (method == "pruned") run<LDVPruned>(method, _DEFAULT_TRACE_SIZE);
    else if (method == "unrolled") run<LDVUnrolled>(method, _DEFAULT_TRACE_SIZE);
    else if (method == "packed-pruned") run<LDVPackedPruned>(method, _DEFAULT_TRACE_SIZE);
    else if (method == "combined") run<LDVCombined>(method, _DEFAULT_TRACE_SIZE);
    else if (method == "suffix") run<LDVSuffix>(method, _DEFAULT_TRACE_SIZE);
    else if (method == "scan") run<LDVScan>(method, _DEFAULT_TRACE_SIZE);
    else if (method == "compact256") run<LDVCompactWide>(method, _DEFAULT_TRACE_SIZE);
    else if (method == "compact") run<LDVCompact>(method, _DEFAULT_TRACE_SIZE);
    else if (method == "neon256-flat") run<LDVNeonWideFlat>(method, _DEFAULT_TRACE_SIZE);
    else if (method == "compact256-flat") run<LDVCompactWideFlat>(argv[1], _DEFAULT_TRACE_SIZE, limit);
    else if (method == "bk256") run<BKWideFlat>(argv[1], _DEFAULT_TRACE_SIZE, limit);
    else if (method == "fenwick256") run<FenwickWideFlat>(argv[1], _DEFAULT_TRACE_SIZE, limit);
    else if (method == "bk-stream-flat") run<BKStreamFlat>(method, _DEFAULT_TRACE_SIZE);
    else if (method == "bk-compact-flat") run<BKCompactFlat>(argv[1], _DEFAULT_TRACE_SIZE, limit);
    else if (method == "fenwick-stream-flat") run<FenwickStreamFlat>(method, _DEFAULT_TRACE_SIZE);
    else if (method == "fenwick-compact-flat") run<FenwickCompactFlat>(argv[1], _DEFAULT_TRACE_SIZE, limit);
    else if (method == "neon256") run<LDVNeonWide>(method, _DEFAULT_TRACE_SIZE);
    else if (method == "neon") run<LDVNeon>(method, _DEFAULT_TRACE_SIZE);
    else if (method == "wide") run<LDVWide>(method, _DEFAULT_TRACE_SIZE);
    else if (method == "narrow") run<LDVNarrow>(method, _DEFAULT_TRACE_SIZE);
    else if (method == "parent") run<LDVParent>(method, _DEFAULT_TRACE_SIZE);
    else if (method == "fused") run<LDVFused>(method, _DEFAULT_TRACE_SIZE);
    else if (method == "deferred") run<LDVDeferred>(method, _DEFAULT_TRACE_SIZE);
    else if (method == "adjacent") run<LDVAdjacent>(method, _DEFAULT_TRACE_SIZE);
    else if (method == "flat") run<LDVFlat>(method, _DEFAULT_TRACE_SIZE);
    else if (method == "combined-sized") run<LDVCombined>(method, n);
    else if (method == "bk-flat") run<FlatControl<exact::BennettKruskal>>(method, n);
    else if (method == "online-flat") run<FlatControl<exact::Online>>(method, 0);
    else if (method == "bk") run<exact::Analyzer<exact::BennettKruskal>>(method, n);
    else if (method == "fenwick") run<exact::Analyzer<exact::Fenwick>>(method, n);
    else if (method == "online") run<exact::Analyzer<exact::Online>>(method, 0);
#ifdef WITH_LIBCACHE
    else if (method == "splay") run<exact::Analyzer<exact::Splay>>(method, 0);
#endif
    else throw runtime_error("unknown or unbuilt benchmark method: " + method);
} catch (const exception &e) {
    cerr << e.what() << '\n';
    return 1;
}
