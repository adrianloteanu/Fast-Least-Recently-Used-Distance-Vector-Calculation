// Untimed replay. Count ordinary tree work separately from rebuilding,
// bitmap operations, map accesses, and Fenwick counter construction.
#include "../binary.h"
#include "../ldv_stream.h"
#include "guard.h"
#include <iostream>

using U = uint64_t;

struct Replay {
    ldv_stream::FlatPositions last;
    U capacity = 4096, cursor = 0, rebuilds = 0;
    std::vector<U> bits = std::vector<U>(capacity / 64), scratch;
    U lWrites = 0, bWrites = 0, fReads = 0, fWrites = 0;
    void step(U key, bool compact) {
        if (cursor == capacity) {
            if (compact && last.size() <= capacity / 4) {
                scratch.resize(capacity / 128);
                last.repack(bits, scratch);
                cursor = last.size();
                ++rebuilds;
            } else {
                capacity *= 2;
                bits.resize(capacity / 64);
            }
        }
        U old = last.replace(key, cursor);
        U end = cursor / 64;
        if (old == UINT64_MAX) {
            lWrites += __builtin_ctzll(capacity / 256);
            bWrites += __builtin_ctzll(capacity / 64) + 1;
        } else {
            bits[old / 64] &= ~(U(1) << (old % 64));
            for (U a = old / 256, b = cursor / 256; a != b; a >>= 1, b >>= 1)
                lWrites += 2;
            for (U a = old / 64, b = end; a != b; a >>= 1, b >>= 1)
                bWrites += 2;
            // The online tree holds completed words 1..end only.
            fReads += __builtin_popcountll(old / 64);
            for (U j = old / 64 + 1; j <= end; j += j & -j) ++fWrites;
        }
        bits[end] |= U(1) << (cursor % 64);
        ++cursor;
    }
};

int main() {
    BenchmarkGuard guard;
    Replay off, on;
    U n = 0;
    readBinary(STDIN_FILENO, [&](U key) {
        off.step(key, false);
        on.step(key, true);
        ++n;
    }, guard);
    guard.check();
    for (auto *a : {&off, &on})
        std::cout << (a == &on ? "on" : "off") << ',' << n << ',' << a->last.size() << ','
                  << a->rebuilds << ',' << a->lWrites << ',' << a->bWrites << ','
                  << a->fReads << ',' << a->fWrites << '\n';
}
