#pragma once
#include "ldv_stream.h"

namespace ldv_stream {
// Bennett & Kruskal: active last occurrences as bits under a fixed
// binary count tree. Fuse the two update paths up to their common ancestor.
// Within a 64-bit leaf, popcount replaces the bottom six tree levels.
struct BennettKruskal {
    U base = 1;
    std::vector<U> bits, count;
    explicit BennettKruskal(U n) {
        while (base * 64 < n) base *= 2;
        bits.resize(base);
        count.resize(2 * base);
    }
    U access(U old, U now, U) {
        U p = base + now / 64;
        U d = cold;
        if (old == cold) {
            for (; p; p >>= 1) ++count[p];
        } else {
            U q = base + old / 64;
            U &word = bits[old / 64];
            d = __builtin_popcountll(word >> (old % 64)); // includes old
            word &= ~(U(1) << (old % 64));
            while (q != p) {
                if (!(q & 1)) d += count[q + 1];
                --count[q];
                ++count[p];
                q >>= 1;
                p >>= 1;
            }
        }
        bits[now / 64] |= U(1) << (now % 64);
        return d;
    }
};

// Online Fenwick variant. Append only completed 64-bit words to the
// prefix tree, so adding the newest bit costs amortized constant time.
struct Online {
    std::vector<U> words{0}, sums{0};
    explicit Online(U) {}
    U access(U old, U now, U distinct) {
        if (now / 64 == words.size()) {
            U end = words.size();
            U total = __builtin_popcountll(words.back());
            for (U i = end - 1; i > (end & (end - 1)); i &= i - 1)
                total += sums[i];
            sums.push_back(total);
            words.push_back(0);
        }
        U d = cold;
        if (old != cold) {
            U k = old / 64;
            U bit = U(1) << (old % 64);
            d = distinct - __builtin_popcountll(words[k] & (bit - 1));
            for (U i = k; i; i &= i - 1) d -= sums[i];
            words[k] &= ~bit;
            for (U i = k + 1; i < sums.size(); i += i & -i) --sums[i];
        }
        words.back() |= U(1) << (now % 64);
        return d;
    }
};

// Keep the original access routines shared with the pre-sized benchmark
// and the native append-only Fenwick control.
struct GrowingBK : BennettKruskal {
    explicit GrowingBK(U capacity) : BennettKruskal(capacity) {}

    void grow(U capacity) {
        bits.resize(capacity / 64);
        std::vector<U> next(4 * base);
        // Each old level becomes the left half of the next deeper level.
        for (U w = 1; w <= base; w *= 2)
            std::copy_n(count.begin() + w, w, next.begin() + 2 * w);
        next[1] = count[1];
        base *= 2;
        count.swap(next);
    }

    void compact(FlatPositions &last) {
        last.repack(bits, count);
        std::fill(count.begin(), count.end(), 0);
        U span = 64;
        for (U w = base; w; w >>= 1, span *= 2) {
            U full = last.size() / span;
            std::fill_n(count.begin() + w, full, span);
            count[w + full] = last.size() % span;
        }
    }
};

struct GrowingFenwick : Online {
    explicit GrowingFenwick(U capacity) : Online(0) { grow(capacity); }

    void grow(U capacity) {
        words.reserve(capacity / 64);
        sums.reserve(capacity / 64);
    }

    void compact(FlatPositions &last) {
        last.repack(words, sums);
        // Only completed words contribute to the Fenwick tree. Leave
        // one open word, even when the dense prefix ends on a boundary.
        U completed = last.size() / 64;
        words.resize(completed + 1);
        sums.resize(completed + 1);
        sums[0] = 0;
        for (U i = 1; i <= completed; ++i) sums[i] = 64 * (i & -i);
    }
};

template<class Tree, bool Compact>
class PackedStream {
    static U initial(U hint) {
        if (hint > (U(1) << 63)) throw std::length_error("trace capacity exhausted");
        U capacity = 512;
        while (capacity < hint) capacity *= 2;
        return capacity;
    }
    U capacity, cursor = 0, refs = 0, rebuilds = 0;
    Tree tree;
    CompactionLimit limit;
    FlatPositions last;
    std::array<U,32> bins{};
public:
    explicit PackedStream(U hint = 4096, CompactionLimit threshold = {})
        : capacity(initial(hint)), tree(capacity), limit(threshold) {}
    U do_transaction(U key) {
        if (cursor == capacity) {
            if (Compact && limit.accepts(last.size(), capacity)) {
                tree.compact(last);
                cursor = last.size();
                ++rebuilds;
            } else {
                if (capacity >= (U(1) << 63)) throw std::length_error("trace capacity exhausted");
                tree.grow(2 * capacity);
                capacity *= 2;
            }
        }
        U prev = last.replace(key, cursor);
        U d = tree.access(prev, cursor++, last.size());
        ++bins[std::min(31, 63 - __builtin_clzll(d))];
        ++refs;
        return d;
    }
    U getCurrentInternalSize() const { return capacity; }
    U getProcessedRefs() const { return refs; }
    U getCompactions() const { return rebuilds; }
    bool maintenanceDue() const { return cursor == capacity; }
    std::vector<U> getDistanceVector() const { return {bins.begin(), bins.end()}; }
    void reset() {
        tree = Tree(capacity);
        last.clear();
        cursor = refs = rebuilds = 0;
        bins.fill(0);
    }
};
} // namespace ldv_stream

using BKStreamFlat = ldv_stream::PackedStream<ldv_stream::GrowingBK, false>;
using BKCompactFlat = ldv_stream::PackedStream<ldv_stream::GrowingBK, true>;
using FenwickStreamFlat = ldv_stream::PackedStream<ldv_stream::GrowingFenwick, false>;
using FenwickCompactFlat = ldv_stream::PackedStream<ldv_stream::GrowingFenwick, true>;
