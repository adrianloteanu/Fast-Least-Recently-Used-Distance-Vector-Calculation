// Replay the index arithmetic without timing it. Count logical tree-counter
// writes, excluding bitmap edits, hash-table work, and copies during growth.
#include "../binary.h"
#include "guard.h"
#include <iostream>
#include <string>
#include <cstdint>
#include <sys/stat.h>
#include <unordered_map>
using U = uint64_t;

unsigned bits(U n) { return n ? 64 - __builtin_clzll(n) : 0; }

int main(int argc, char **argv) {
    bool updates = argc == 2 && std::string(argv[1]) == "--updates";
    if (argc != 1 && !updates) return 1;
    struct stat file{};
    if (fstat(STDIN_FILENO, &file) || !S_ISREG(file.st_mode) || file.st_size % 8)
        return 1;
    const U n = file.st_size / 8;
    const unsigned bkDepth = n ? bits((n-1)/64) + 1 : 1;
    BenchmarkGuard guard;
    std::unordered_map<U,U> last;
    U i=0, same=0, adjacent=0, general=0, ldv=0, bk=0, reads=0, edits=0;
    U dReads=0, dEdits=0, aReads=0, suffixWrites=0, suffixReads=0;
    U full=0, pruned=0, packedFull=0, paired128=0, paired256=0, same256=0;
    readBinary(STDIN_FILENO, [&](U key) {
        auto r = last.emplace(key, i);
        if (updates) {
            // For a capacity of 2^k, stored intervals range from 2 to 2^(k-1).
            unsigned depth = i < 4096 ? 11 : bits(i) - 1;
            full += (r.second ? 1 : 2) * depth;
            packedFull += (r.second ? 1 : 2) * (depth - 6);
            if (r.second) {
                pruned += depth;
                paired128 += depth - 6;
                paired256 += depth - 7;
            } else {
                U old = r.first->second;
                r.first->second = i;
                pruned += 2 * bits((old ^ i) >> 1);
                // Count the actual paired loop iterations independently of XOR.
                for (U a=old/128, b=i/128; a!=b; a>>=1, b>>=1) paired128 += 2;
                for (U a=old/256, b=i/256; a!=b; a>>=1, b>>=1) paired256 += 2;
                same += old/128 == i/128;
                same256 += old/256 == i/256;
            }
            ++i;
            return;
        }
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
    if (updates) {
        std::cout << i << ',' << last.size() << ',' << full << ',' << pruned << ','
                  << packedFull << ',' << paired128 << ',' << paired256 << ','
                  << same << ',' << same256 << '\n';
        return 0;
    }
    // The original online Fenwick appends just before the next word opens.
    std::cout << i << ',' << last.size() << ',' << same << ',' << adjacent << ',' << general
              << ',' << ldv << ',' << bk << ',' << reads << ',' << edits + (n ? (n-1)/64 : 0)
              << ',' << dReads << ',' << dEdits + (n ? (n-1)/128 : 0) << ',' << aReads
              << ',' << suffixWrites << ',' << suffixReads << '\n';
}
