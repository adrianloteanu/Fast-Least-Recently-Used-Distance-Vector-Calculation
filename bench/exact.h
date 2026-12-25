#pragma once
#include <cstdint>
#include <vector>
#include <unordered_map>
#ifdef WITH_LIBCACHE
#include "splay.h"
#endif

namespace exact {
using U = uint64_t;
constexpr U cold = UINT64_MAX;

// All comparison methods use the same address-to-last-position table.
template<class Tree>
struct Analyzer {
    std::unordered_map<U,U> last;
    Tree tree;
    U pos = 0;
    explicit Analyzer(U n) : tree(n) {}
    U do_transaction(U key) {
        auto hit = last.emplace(key, pos);
        U old = hit.second ? cold : hit.first->second;
        hit.first->second = pos;
        return tree.access(old, pos++, last.size());
    }
};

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

struct Fenwick {
    std::vector<U> counts;
    explicit Fenwick(U n) : counts(n + 1) {}
    U access(U old, U now, U distinct) {
        U d = cold;
        if (old != cold) {
            d = distinct;
            // Count active timestamps strictly before the previous one.
            for (U i = old; i; i &= i - 1) d -= counts[i];
            for (U i = old + 1; i < counts.size(); i += i & -i) --counts[i];
        }
        for (U i = now + 1; i < counts.size(); i += i & -i) ++counts[i];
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

#ifdef WITH_LIBCACHE
// Adapt libCacheSim's get_stack_dist_add_req to the shared hash table.
// Link its original C implementation of the splay tree.
struct Splay {
    sTree *root = nullptr;
    explicit Splay(U) {}
    ~Splay() {
        // Avoid recursive destruction on a long chain.
        while (root) root = splay_delete(root->key, root);
    }
    U access(U old, U now, U) {
        U d = cold;
        if (old != cold) {
            root = splay(old, root);
            d = 1 + node_value(root->right);
            root = splay_delete(old, root);
        }
        root = insert(now, root);
        return d;
    }
};
#endif
}
