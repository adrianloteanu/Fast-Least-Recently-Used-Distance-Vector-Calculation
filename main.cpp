#include "ldv_variants.h"
#include "ldv_aligned.h"
#include "ldv_packed.h"
#include "ldv_stream.h"
#include "binary.h"

#include <cctype>
#include <cerrno>
#include <fcntl.h>
#include <memory>
#include <stdexcept>
#include <sys/stat.h>
#include <unistd.h>

namespace {
const char usage[] = R"(Usage: ldv [options] [TRACE|-]
Read unsigned 64-bit keys from TRACE or stdin. Emit 32 space-separated counts.
  -f, --format text|binary   Decimal/0x tokens (default) or raw little-endian u64
  -o, --output PATH|-        Histogram destination (default stdout)
  -d, --distances PATH|-     Also emit one reuse distance per line, cold = inf
      --one-based            Emit stack positions instead (immediate repeat = 1)
      --algorithm NAME       baseline (default), packed, pruned, unrolled,
                             packed-pruned, combined, scan, fused, suffix,
                             deferred, adjacent, flat, parent, narrow, wide,
                             neon, neon256, neon256-flat, compact, compact256,
                             compact256-flat, bk-stream-flat, bk-compact-flat,
                             fenwick-stream-flat or fenwick-compact-flat
      --compact-at PERCENT   With compacting modes, repack at or below
                             12.5, 25 (default), 50 or 75 percent live
      --stream               Grow on demand, even for a regular binary file
      --reserve N            Initial capacity hint in references
      --flush                Flush each debug distance for live consumers
  -h, --help                 Show this help

Text and pipes stream by default. A binary file supplies a size hint.
Bins 0..30 count 1-based stack positions [2^i, 2^(i+1)).
Bin 31 counts cold keys and positions >= 2^31. Use separate output paths.
)";

struct Options {
    string input = "-", output = "-", distances, algorithm = "baseline";
    bool binary = false, stream = false, oneBased = false, flush = false;
    uint64_t reserve = 0;
    ldv_stream::CompactionLimit limit;
    bool customLimit = false;
};

uint64_t positive(const string &s) {
    if (s.empty() || s.find_first_not_of("0123456789") != string::npos)
        throw invalid_argument("--reserve requires a positive integer");
    auto n = stoull(s);
    if (!n) throw invalid_argument("--reserve must be positive");
    return n;
}

Options parse(int argc, char **argv) {
    Options o;
    bool haveInput = false, positional = false;
    for (int i = 1; i < argc; ++i) {
        string arg = argv[i];
        auto value = [&]() -> string {
            if (++i == argc || !*argv[i]) throw invalid_argument("missing value for " + arg);
            return argv[i];
        };
        if (!positional && arg == "--") positional = true;
        else if (!positional && (arg == "-h" || arg == "--help")) {
            cout << usage;
            exit(0);
        } else if (!positional && (arg == "-f" || arg == "--format")) {
            auto fmt = value();
            if (fmt != "text" && fmt != "binary") throw invalid_argument("expected text or binary");
            o.binary = fmt == "binary";
        } else if (!positional && (arg == "-o" || arg == "--output")) o.output = value();
        else if (!positional && (arg == "-d" || arg == "--distances")) o.distances = value();
        else if (!positional && arg == "--algorithm") o.algorithm = value();
        else if (!positional && arg == "--compact-at") {
            o.limit = ldv_stream::CompactionLimit(value());
            o.customLimit = true;
        }
        else if (!positional && arg == "--one-based") o.oneBased = true;
        else if (!positional && arg == "--flush") o.flush = true;
        else if (!positional && arg == "--stream") o.stream = true;
        else if (!positional && arg == "--reserve") o.reserve = positive(value());
        else if (!positional && arg.size() > 1 && arg[0] == '-')
            throw invalid_argument("unknown option " + arg);
        else {
            if (haveInput) throw invalid_argument("expected only one trace");
            haveInput = true;
            o.input = arg;
        }
    }
    if (o.customLimit && o.algorithm.find("compact") == string::npos)
        throw invalid_argument("--compact-at requires a compacting algorithm");
    if (o.stream && o.reserve) throw invalid_argument("choose --stream or --reserve");
    if ((o.oneBased || o.flush) && o.distances.empty())
        throw invalid_argument("--one-based and --flush require --distances");
    if (o.output == o.distances) throw invalid_argument("use separate output destinations");
    return o;
}

struct File {
    FILE *fp;
    struct stat info{};
    explicit File(const string &path, bool input = false) {
        if (path == "-") fp = input ? stdin : stdout;
        else if (input) fp = fopen(path.c_str(), "rb");
        else {
            // Delay truncation until all descriptors have been checked for aliases.
            int fd = open(path.c_str(), O_WRONLY | O_CREAT, 0666);
            fp = fd == -1 ? nullptr : fdopen(fd, "w");
            if (!fp && fd != -1) close(fd);
        }
        if (!fp || fstat(fileno(fp), &info))
            throw runtime_error(path + ": " + strerror(errno));
    }
    bool aliases(const File &f) const {
        return S_ISREG(info.st_mode) && info.st_dev == f.info.st_dev && info.st_ino == f.info.st_ino;
    }
    void truncateOutput() {
        if (fp != stdout && S_ISREG(info.st_mode) && ftruncate(fileno(fp), 0))
            throw runtime_error("cannot truncate output");
    }
    void finish() {
        FILE *out = fp;
        fp = nullptr;
        bool failed = ferror(out);
        if (fclose(out) || failed) throw runtime_error("output write failed");
    }
    ~File() {
        if (fp && fp != stdin && fp != stdout) fclose(fp);
    }
};

// Bounded memory even for long runs of whitespace or leading zeros.
template<class Consume>
void readText(FILE *in, Consume consume) {
    uint64_t index = 0;
    int c = getc_unlocked(in);
    while (c != EOF) {
        if (isspace(c)) {
            c = getc_unlocked(in);
            continue;
        }
        ++index;
        unsigned base = 10;
        bool digits = false;
        uint64_t key = 0;
        if (c == '0') {
            c = getc_unlocked(in);
            if (c == 'x' || c == 'X') {
                base = 16;
                c = getc_unlocked(in);
            } else digits = true;
        }
        for (; c != EOF && !isspace(c); c = getc_unlocked(in)) {
            unsigned d = 16;
            if (c >= '0' && c <= '9') d = c - '0';
            else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
            else if (c >= 'A' && c <= 'F') d = c - 'A' + 10;
            if (d >= base || key > (UINT64_MAX - d) / base)
                throw runtime_error("invalid uint64 at reference " + to_string(index));
            digits = true;
            key = key * base + d;
        }
        if (!digits) throw runtime_error("missing hex digits at reference " + to_string(index));
        consume(key);
    }
    if (ferror(in)) throw runtime_error("text read failed");
}

template<class Analyzer, class... Args>
int analyze(const Options &o, File &in, uint64_t hint, Args... args) {
    Analyzer ldv(hint, args...);
    File out(o.output);
    unique_ptr<File> debug;
    if (!o.distances.empty()) debug.reset(new File(o.distances));
    if (in.aliases(out) || (debug && (in.aliases(*debug) || out.aliases(*debug))))
        throw invalid_argument("trace, histogram and distances must be separate files");
    if (debug) debug->truncateOutput();

    auto consume = [&](uint64_t key) {
        auto d = ldv.do_transaction(key);
        if (!debug) return;
        FILE *f = debug->fp;
        int result = d == UNSIGNED_INFINITY ? fputs("inf\n", f)
            : fprintf(f, "%llu\n", static_cast<unsigned long long>(d - !o.oneBased));
        if (result < 0 || (o.flush && fflush(f))) throw runtime_error("distance write failed");
    };
    if (o.binary) readBinary(fileno(in.fp), consume);
    else readText(in.fp, consume);
    if (debug) debug->finish();

    out.truncateOutput();
    auto bins = ldv.getDistanceVector();
    for (size_t i = 0; i < bins.size(); ++i)
        fprintf(out.fp, "%s%llu", i ? " " : "", static_cast<unsigned long long>(bins[i]));
    fputc('\n', out.fp);
    out.finish();
    return 0;
}

}

int main(int argc, char **argv) try {
    Options o = parse(argc, argv);
    File in(o.input, true);
    uint64_t hint = o.reserve ? o.reserve : _DEFAULT_TRACE_SIZE;
    if (o.binary && !o.stream && !o.reserve && o.input != "-" && S_ISREG(in.info.st_mode)) {
        if (in.info.st_size % 8) throw runtime_error("incomplete 8-byte binary record");
        hint = in.info.st_size / 8;
    }
    if (o.algorithm == "baseline") return analyze<LDVAnalysis>(o, in, hint);
    if (o.algorithm == "packed") return analyze<LDVPacked>(o, in, hint);
    if (o.algorithm == "pruned") return analyze<LDVPruned>(o, in, hint);
    if (o.algorithm == "unrolled") return analyze<LDVUnrolled>(o, in, hint);
    if (o.algorithm == "packed-pruned") return analyze<LDVPackedPruned>(o, in, hint);
    if (o.algorithm == "combined") return analyze<LDVCombined>(o, in, hint);
    if (o.algorithm == "scan") return analyze<LDVScan>(o, in, hint);
    if (o.algorithm == "compact256") return analyze<LDVCompactWide>(o, in, hint, o.limit);
    if (o.algorithm == "compact") return analyze<LDVCompact>(o, in, hint, o.limit);
    if (o.algorithm == "neon256-flat") return analyze<LDVNeonWideFlat>(o, in, hint);
    if (o.algorithm == "compact256-flat") return analyze<LDVCompactWideFlat>(o, in, hint, o.limit);
    if (o.algorithm == "bk-stream-flat") return analyze<BKStreamFlat>(o, in, hint);
    if (o.algorithm == "bk-compact-flat") return analyze<BKCompactFlat>(o, in, hint, o.limit);
    if (o.algorithm == "fenwick-stream-flat") return analyze<FenwickStreamFlat>(o, in, hint);
    if (o.algorithm == "fenwick-compact-flat") return analyze<FenwickCompactFlat>(o, in, hint, o.limit);
    if (o.algorithm == "neon256") return analyze<LDVNeonWide>(o, in, hint);
    if (o.algorithm == "neon") return analyze<LDVNeon>(o, in, hint);
    if (o.algorithm == "wide") return analyze<LDVWide>(o, in, hint);
    if (o.algorithm == "narrow") return analyze<LDVNarrow>(o, in, hint);
    if (o.algorithm == "parent") return analyze<LDVParent>(o, in, hint);
    if (o.algorithm == "fused") return analyze<LDVFused>(o, in, hint);
    if (o.algorithm == "suffix") return analyze<LDVSuffix>(o, in, hint);
    if (o.algorithm == "deferred") return analyze<LDVDeferred>(o, in, hint);
    if (o.algorithm == "adjacent") return analyze<LDVAdjacent>(o, in, hint);
    if (o.algorithm == "flat") return analyze<LDVFlat>(o, in, hint);
    throw invalid_argument("unknown algorithm " + o.algorithm);
} catch (const exception &e) {
    cerr << "ldv: " << e.what() << '\n';
    return 1;
}
