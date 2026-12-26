#pragma once
#include "../ldv_packed.h"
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

using ldv_stream::BennettKruskal;
using ldv_stream::Online;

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
