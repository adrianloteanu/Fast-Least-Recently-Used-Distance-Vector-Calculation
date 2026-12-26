// Convert little-endian 64-byte ChampSim input_instr records to 64-byte
// data-line keys. Source slots precede destinations. Skip unused zeros.
#include <cstdint>
#include <cstdio>
#include <string>
#include <cstring>

int main(int argc, char **argv) {
    if (argc != 2) return 1;
    uint64_t left = std::stoull(argv[1]);
    uint64_t buf[4096][8], out[4096 * 6];
    while (left) {
        size_t n = std::fread(buf, sizeof buf[0], 4096, stdin);
        if (!n) return 1;
        size_t used = 0;
        for (size_t i = 0; i < n && left; ++i) {
            for (int j : {4, 5, 6, 7, 2, 3}) {
                uint64_t a = buf[i][j];
                if (a && left) {
#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
                    out[used++] = __builtin_bswap64(__builtin_bswap64(a) >> 6);
#else
                    out[used++] = a >> 6;
#endif
                    --left;
                }
            }
        }
        if (std::fwrite(out, 8, used, stdout) != used) return 1;
    }
    return std::fflush(stdout) != 0;
}
