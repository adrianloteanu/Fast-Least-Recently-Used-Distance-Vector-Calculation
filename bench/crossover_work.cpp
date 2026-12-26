// Untimed 12.5% replay of timeline positions. No map probes, bitmap
// operations, or maintenance work included in the logical counter totals.
#include "../binary.h"
#include "../ldv_stream.h"
#include "guard.h"
#include <iostream>

int main() {
    using U = uint64_t;
    ldv_stream::FlatPositions map;
    BenchmarkGuard guard;
    U cap = 4096, pos = 0, n = 0, same = 0, adjacent = 0, shortGap = 0;
    U writes = 0, reads = 0, fused = 0, repacks = 0;
    std::vector<U> words(cap / 64), scratch;
    readBinary(STDIN_FILENO, [&](U key) {
        if (pos == cap) {
            if (map.size() <= cap / 8) {
                scratch.resize(cap / 128);
                map.repack(words, scratch);
                pos = map.size();
                ++repacks;
            } else {
                cap *= 2;
                words.resize(cap / 64);
            }
        }
        U old = map.replace(key, pos);
        if (old == UINT64_MAX) writes += __builtin_ctzll(cap / 256);
        else {
            U a = old / 256, b = pos / 256;
            same += (a == b);
            adjacent += (a + 1 == b);
            shortGap += (pos - old <= 3);
            for (U i = a, j = b; i != j; i >>= 1, j >>= 1) {
                writes += 2;
                if (pos - old > 3 && !(i & 1)) ++fused;
            }
            if (pos - old > 3)
                for (U i = a + 1; i <= b; i += i & -i) ++reads;
            words[old / 64] &= ~(U(1) << (old % 64));
        }
        words[pos / 64] |= U(1) << (pos % 64);
        ++pos;
        ++n;
    }, guard);
    guard.check();
    std::cout << "refs,distinct,same,adjacent,gap_le3,writes,ldv_reads,bk256_reads,repacks,capacity\n"
              << n << ',' << map.size() << ',' << same << ',' << adjacent << ',' << shortGap
              << ',' << writes << ',' << reads << ',' << fused << ',' << repacks << ',' << cap << '\n';
}
