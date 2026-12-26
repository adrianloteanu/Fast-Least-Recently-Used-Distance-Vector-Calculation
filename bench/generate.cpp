#include <cstdint>
#include <cstdio>
#include <string>
#include <random>

int main(int argc, char **argv) {
    if (argc < 3) return 1;
    std::string mode = argv[1];
    bool hot = mode == "hot";
    if (argc != (hot ? 5 : 3)) return 1;
    uint64_t width = hot ? std::stoull(argv[3]) : 0;
    if (hot && (!width || width > 65536 || (width & (width - 1)))) return 1;
    if (!hot && mode != "uniform" && mode != "local" && mode != "loop" &&
        mode != "warm" && mode != "loop1m") return 1;
    uint64_t n = std::stoull(argv[2]);
    std::mt19937_64 rng(hot ? std::stoull(argv[4]) : 42);
    uint64_t block[8192];
    for (uint64_t i = 0; i < n; ++i) {
        auto r = rng();
        uint64_t key = r & 65535;
        if (hot && (r >> 32) % 100 < 95) key &= width - 1;
        if (mode == "local" && (r >> 32) % 100 < 95) key &= 63;
        if (mode == "warm" && (r >> 32) % 100 < 95) key &= 4095;
        if (mode == "loop1m") key = i % 1048577;
        if (mode == "loop") key = i & 65535;
#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
        key = __builtin_bswap64(key);
#endif
        block[i % 8192] = key;
        if (i % 8192 == 8191 || i + 1 == n) {
            size_t count = i % 8192 + 1;
            if (std::fwrite(block, 8, count, stdout) != count) return 1;
        }
    }
    return std::fflush(stdout) != 0;
}
