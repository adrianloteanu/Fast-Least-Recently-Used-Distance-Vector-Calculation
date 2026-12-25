// Replay the index arithmetic without timing it. Count logical tree-counter
// writes, excluding bitmap edits, hash-table work, and copies during growth.
#include "../binary.h"
#include "guard.h"
#include <iostream>
#include <cstdint>
#include <sys/stat.h>
#include <unordered_map>
using U = uint64_t;

unsigned bits(U n) { return n ? 64 - __builtin_clzll(n) : 0; }

int main() {
    struct stat file{};
    if (fstat(STDIN_FILENO, &file) || !S_ISREG(file.st_mode) || file.st_size % 8)
        return 1;
    const U n = file.st_size / 8;
    const unsigned bkDepth = n ? bits((n-1)/64) + 1 : 1;
    BenchmarkGuard guard;
    std::unordered_map<U,U> last;
    U i=0, same=0, adjacent=0, general=0, ldv=0, bk=0, reads=0, edits=0;
    U dReads=0, dEdits=0, aReads=0, suffixWrites=0, suffixReads=0;
    readBinary(STDIN_FILENO, [&](U key) {
        auto r = last.emplace(key, i);
        if (r.second) {
            ldv += i < 4096 ? 5 : bits(i / 64) - 1;
            bk += bkDepth;
            suffixWrites += __builtin_popcountll(i/128);
        } else {
            U prev = r.first->second;
            r.first->second = i;
            U a = prev/128, b = i/128;
            same += a == b;
            adjacent += b == a + 1;
            general += b > a + 1;
            ldv += 2 * bits(a ^ b);
            bk += 2 * bits(prev/64 ^ i/64);
            reads += __builtin_popcountll(prev/64);
            for (U j = prev/64 + 1; j <= i/64; j += j & -j) ++edits;
            if (a != b) {
                dReads += __builtin_popcountll(a);
                if (b > a + 1) aReads += __builtin_popcountll(a);
                U common = (a >> bits(a ^ b)) << bits(a ^ b);
                suffixWrites += __builtin_popcountll(a ^ common) + __builtin_popcountll(b ^ common);
                for (U j = a+1; j <= b; j += j & -j) ++suffixReads;
                for (U j = a + 1; j <= b; j += j & -j) ++dEdits;
            }
        }
        ++i;
    }, guard);
    guard.check();
    if (i != n) return 1;
    // The original online Fenwick appends just before the next word opens.
    std::cout << i << ',' << last.size() << ',' << same << ',' << adjacent << ',' << general
              << ',' << ldv << ',' << bk << ',' << reads << ',' << edits + (n ? (n-1)/64 : 0)
              << ',' << dReads << ',' << dEdits + (n ? (n-1)/128 : 0) << ',' << aReads
              << ',' << suffixWrites << ',' << suffixReads << '\n';
}
