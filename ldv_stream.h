#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

namespace ldv_stream {
using U = uint64_t;
constexpr U cold = UINT64_MAX;

// Capacities are powers of two >= 256. Compare in eighths so the
// boundary is exact and multiplication cannot overflow.
class CompactionLimit {
    unsigned eighths = 2;
public:
    CompactionLimit() = default;
    explicit CompactionLimit(const std::string &percent) {
        if (percent == "12.5") eighths = 1;
        else if (percent == "25") eighths = 2;
        else if (percent == "50") eighths = 4;
        else if (percent == "75") eighths = 6;
        else throw std::invalid_argument("expected compaction threshold 12.5, 25, 50 or 75");
    }
    bool accepts(U live, U capacity) const { return live <= capacity / 8 * eighths; }
};

// Bits mark the most recent reference to each live key. The current bit
// is set after the query. Higher positions in the current block are zero.
struct Block {
    U words[2]{};
    void add(U i) { words[i / 64 % 2] |= U(1) << (i % 64); }
    void erase(U i) { words[i / 64 % 2] &= ~(U(1) << (i % 64)); }
    U size() const {
        return __builtin_popcountll(words[0]) + __builtin_popcountll(words[1]);
    }
    U before(U i) const {
        U half = i / 64 % 2;
        U mask = (U(1) << (i % 64)) - 1;
        return __builtin_popcountll(words[half] & mask)
             + __builtin_popcountll(half ? words[0] : 0);
    }
    U suffix(U i) const {
        U half = i / 64 % 2;
        return __builtin_popcountll(words[half] >> (i % 64))
             + __builtin_popcountll(half ? 0 : words[1]);
    }
};

// Same 128-position leaves and counter hierarchy as packed LDV. Traverse
// from the leaves as in Bennett-Kruskal, including each right sibling
// before updating the corresponding two counts.
class Fused {
    std::vector<Block> blocks;
    std::vector<U> counts;

public:
    explicit Fused(U capacity) : blocks(capacity), counts(2 * capacity) {}
    void grow() {
        U n = blocks.size();
        std::vector<U> next(4 * n);
        next[2] = counts[2] + counts[3];
        for (U width = 2; width <= n; width *= 2)
            std::copy_n(counts.begin() + width, width, next.begin() + 2 * width);
        blocks.resize(2 * n);
        counts.swap(next);
    }
    U access(U prev, U now, U) {
        const U k = now / 128;
        U p = blocks.size() + k, d = cold;
        if (prev == cold) {
            for (; p > 1; p >>= 1) ++counts[p];
        } else {
            U old = prev / 128;
            Block &b = blocks[old];
            d = b.suffix(prev);
            b.erase(prev);
            for (U q = blocks.size() + old; q != p; q >>= 1, p >>= 1) {
                d += (q & 1) ? 0 : counts[q+1];
                --counts[q];
                ++counts[p];
            }
        }
        blocks[k].add(now);
        return d;
    }
};

// Completed 128-position blocks use Fenwick prefix counts. The current
// block is absent from the tree. Its insertions are just bit sets.
// Adjacent=true counts the current bitmap directly on a one-block reuse.
template<bool Adjacent>
class Deferred {
    std::vector<Block> blocks;
    std::vector<U> counts;
    void close(U end) {
        U sum = blocks[end - 1].size();
        for (U i = end - 1; i > (end & (end - 1)); i &= i - 1)
            sum += counts[i];
        counts[end] = sum;
    }
public:
    explicit Deferred(U capacity) : blocks(capacity), counts(capacity) {}
    void grow() {
        counts.resize(blocks.size() * 2);
        blocks.resize(blocks.size() * 2);
    }
    U access(U prev, U now, U distinct) {
        const U k = now / 128;
        if (now && !(now % 128)) close(k);
        U d = cold;
        if (prev != cold) {
            const U old = prev / 128;
            Block &b = blocks[old];
            if (old == k) {
                d = b.suffix(prev);
            } else {
                if (Adjacent && old + 1 == k) {
                    d = b.suffix(prev) + blocks[k].size();
                } else {
                    // Count active positions strictly before prev, then
                    // subtract them from the total number of live keys.
                    d = distinct - b.before(prev);
                    for (U i = old; i; i &= i - 1) d -= counts[i];
                }
                for (U i = old + 1; i <= k; i += i & -i) --counts[i];
            }
            b.erase(prev);
        }
        blocks[k].add(now);
        return d;
    }
};

// Only right children are read when an interval runs from an old
// timestamp to the end of the trace. A right child starts at block j>0
// and covers lowbit(j) blocks. Index it by j, independent of capacity.
// This is the suffix (mirror) form of a binary indexed tree.
class Suffix {
    std::vector<Block> blocks;
    std::vector<U> counts;
public:
    explicit Suffix(U capacity) : blocks(capacity), counts(capacity) {}
    void grow() {
        counts.resize(blocks.size() * 2);
        blocks.resize(blocks.size() * 2);
    }
    U access(U prev, U now, U) {
        U k = now / 128, d = cold, common = 0;
        if (prev != cold) {
            U old = prev / 128;
            d = blocks[old].suffix(prev);
            blocks[old].erase(prev);
            if (old == k) {
                blocks[k].add(now);
                return d;
            }
            // The last aligned interval may extend past k. Future bits
            // and counts are zero, so no explicit right-edge split.
            for (U j = old + 1; j <= k; j += j & -j) d += counts[j];
            unsigned split = 64 - __builtin_clzll(old ^ k);
            common = (old >> split) << split;
            for (U j = old; j > common; j &= j - 1) --counts[j];
        }
        for (U j = k; j > common; j &= j - 1) ++counts[j];
        blocks[k].add(now);
        return d;
    }
};

struct StandardPositions {
    std::unordered_map<U,U> last;
    U replace(U key, U pos) {
        auto hit = last.emplace(key, pos);
        U prev = hit.second ? cold : hit.first->second;
        hit.first->second = pos;
        return prev;
    }
    U size() const { return last.size(); }
    void clear() { last.clear(); }
};

// A position, never a key, denotes an empty slot. No deletions or
// tombstones are needed since every key retains one last occurrence.
class FlatPositions {
    struct Slot { U key = 0, pos = cold; };
    std::vector<Slot> slots = std::vector<Slot>(64);
    unsigned shift = 58;
    U used = 0;

    Slot &find(U key) {
        U i = ((key ^ (key >> 32)) * 0x9e3779b97f4a7c15ULL) >> shift;
        while (slots[i].pos != cold && slots[i].key != key)
            i = (i + 1) & (slots.size() - 1);
        return slots[i];
    }
    void grow() {
        std::vector<Slot> old(slots.size() * 2);
        slots.swap(old);
        --shift;
        for (const auto &s : old)
            if (s.pos != cold) find(s.key) = s;
    }
public:
    U replace(U key, U pos) {
        Slot *s = &find(key);
        U prev = s->pos;
        if (prev == cold) {
            if ((used + 1) * 3 > 2 * slots.size()) {
                grow();
                s = &find(key);
            }
            ++used;
            s->key = key;
        }
        s->pos = pos;
        return prev;
    }
    // At a full timeline, repack all active timestamps in recency order.
    // Use an existing counter per 128 bits for the number of preceding
    // live positions. The bitmap must stay unchanged until all ranks are set.
    void repack(std::vector<U> &bits, std::vector<U> &scratch) {
        if (bits.empty() || bits.size() % 2 || scratch.size() < bits.size() / 2 ||
            used >= bits.size() * 64)
            throw std::logic_error("invalid compacting bitmap");
        U live = 0;
        for (U w = 0; w < bits.size(); w += 2) {
            scratch[w / 2] = live;
            live += __builtin_popcountll(bits[w]) + __builtin_popcountll(bits[w + 1]);
        }
        for (Slot &s : slots) {
            if (s.pos == cold) continue;
            U w = s.pos / 64;
            U lower = (U(1) << (s.pos % 64)) - 1;
            U rank = scratch[w / 2] + __builtin_popcountll(bits[w] & lower);
            if (w & 1) rank += __builtin_popcountll(bits[w - 1]);
            s.pos = rank;
        }
        std::fill_n(bits.begin(), live / 64, UINT64_MAX);
        bits[live / 64] = (U(1) << (live % 64)) - 1;
        std::fill(bits.begin() + live / 64 + 1, bits.end(), 0);
    }
    U size() const { return used; }
    void clear() {
        used = 0;
        std::fill(slots.begin(), slots.end(), Slot{});
    }
};

template<class Tree, class Positions = StandardPositions>
class Analyzer {
    static U blockCount(U expected) {
        if (expected > (U(1) << 63)) throw std::length_error("trace too large");
        U n = 32;
        while (n * 128 < expected) n *= 2;
        return n;
    }
    U capacity, pos = 0;
    Tree tree;
    Positions last;
    std::array<U,32> bins{};
public:
    explicit Analyzer(U hint = 4096) : capacity(128 * blockCount(hint)), tree(capacity / 128) {}
    U do_transaction(U key) {
        if (pos == capacity) {
            if (capacity >= (U(1) << 63)) throw std::length_error("trace too large");
            tree.grow();
            capacity *= 2;
        }
        U prev = last.replace(key, pos);
        U d = tree.access(prev, pos++, last.size());
        ++bins[std::min(31, 63 - __builtin_clzll(d))];
        return d;
    }
    U getCurrentInternalSize() const { return capacity; }
    U getProcessedRefs() const { return pos; }
    std::vector<U> getDistanceVector() const { return {bins.begin(), bins.end()}; }
    void reset() {
        tree = Tree(capacity / 128);
        bins.fill(0);
        last.clear();
        pos = 0;
    }
};
}

using LDVFused = ldv_stream::Analyzer<ldv_stream::Fused>;
using LDVDeferred = ldv_stream::Analyzer<ldv_stream::Deferred<false>>;
using LDVAdjacent = ldv_stream::Analyzer<ldv_stream::Deferred<true>>;
using LDVFlat = ldv_stream::Analyzer<ldv_stream::Deferred<true>, ldv_stream::FlatPositions>;
using LDVSuffix = ldv_stream::Analyzer<ldv_stream::Suffix>;
