#include "../binary.h"
#include "guard.h"
#include "../ldv_analysis.h"
#include "exact.h"
#include <array>
#include <chrono>
#include <sys/resource.h>
#include <sys/stat.h>
#include <iomanip>

using Clock = std::chrono::steady_clock;
using U = uint64_t;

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
    void consume(LDVAnalysis &a, U key) {
        record(a.do_transaction(key)); // LDV already accumulates its bins
    }
    template<class Analyzer> void finish(Analyzer &) {}
    void finish(LDVAnalysis &a) {
        auto v = a.getDistanceVector();
        copy(v.begin(), v.end(), bins.begin());
    }
};

template<class Analyzer>
void run(const string &name, U hint) {
    Results results;
    BenchmarkGuard guard;
    auto start = Clock::now();
    Analyzer a(hint);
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
    U n = 0;
    if (method == "ldv" || method == "bk" || method == "fenwick") {
        struct stat st{};
        if (fstat(STDIN_FILENO, &st) || !S_ISREG(st.st_mode) || st.st_size % 8)
            throw runtime_error("expected a regular uint64 file");
        n = st.st_size / 8;
    }
    if (method == "ldv") run<LDVAnalysis>(method, n);
    else if (method == "stream") run<LDVAnalysis>(method, _DEFAULT_TRACE_SIZE);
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
