#pragma once
#include "../ldv_packed.h"
#include "../ldv_suffix.h"

namespace ldv_stream {
// One Fenwick node per completed 256-position leaf. The open leaf
// is queried directly, as is its predecessor for adjacent reuses.
struct WideFenwick {
    std::vector<U> words, sums;
    bool different = false;
    explicit WideFenwick(U capacity) { grow(capacity); }
    void grow(U capacity) {
        words.resize(capacity / 64);
        // Reuse the counter buffer as prefix-rank workspace on repack.
        sums.resize(capacity / 128);
    }
    void compact(FlatPositions &last) {
        last.repack(words, sums);
        for (U j = 1; j <= last.size() / 256; ++j) sums[j] = 256 * (j & -j);
        different = last.size() >= 2;
    }
    U suffix(U pos) const { return suffixRank<256, true>(words.data(), pos); }
    U access(U old, U now, U distinct) {
        U k = now / 256;
        if (now && !(now % 256)) {
            U n = suffix(now - 256);
            for (U i = k - 1; i > (k & (k - 1)); i &= i - 1) n += sums[i];
            sums[k] = n;
        }
        U d = cold;
        if (old != cold) {
            U j = old / 256, gap = now - old;
            if (gap <= 2) d = gap;
            else if (gap == 3) d = 2 + different;
            else if (j == k) d = suffix(old);
            else if (j + 1 == k) d = suffix(old) + suffix(k * 256);
            else {
                // Subtract live positions through the completed leaf,
                // adding back the part from old through its last bit.
                d = distinct + suffix(old);
                for (U i = j + 1; i; i &= i - 1) d -= sums[i];
            }
            words[old / 64] &= ~(U(1) << (old % 64));
            for (U i = j + 1; i <= k; i += i & -i) --sums[i];
        }
        different = old == cold || now - old != 1;
        words[now / 64] |= U(1) << (now % 64);
        return d;
    }
};
}
using FenwickWideFlat = ldv_stream::PackedStream<ldv_stream::WideFenwick, true>;
