#pragma once
#include "ldv_analysis.h"

// N counts half-blocks. Heap nodes 2..N-1 are stored at offsets 0..N-3.
// The root is implicit. One leaf summarizes Width timestamp bits.
template<unsigned Width, bool Neon = false, bool Compact = false>
class LDVAligned : private LDVAnalysis {
    using U = uint64_t;
    static_assert(Width == 64 || Width == 128 || Width == 256, "invalid bitmap width");
    static constexpr U half = Width / 2;
    vector<U> words;
    U cursor = 0;
    U rebuilds = 0;

    U suffix(U prev) const;
    U query(U prev, U now) const;
    void compact();

public:
    explicit LDVAligned(U expected = _DEFAULT_TRACE_SIZE);
    U do_transaction(U address);
    void reset();
    using LDVAnalysis::getDistanceVector;
    using LDVAnalysis::getProcessedRefs;
    U getCurrentInternalSize() const { return N * half; }
    bool maintenanceDue() const {
        return (Compact ? cursor : addressesSoFar) == getCurrentInternalSize();
    }
    U getCompactions() const { return rebuilds; }
};

using LDVParent = LDVAligned<128>;
using LDVNarrow = LDVAligned<64>;
using LDVWide = LDVAligned<256>;
using LDVNeon = LDVAligned<128, true>;
using LDVNeonWide = LDVAligned<256, true>;
using LDVCompact = LDVAligned<128, false, true>;
using LDVCompactWide = LDVAligned<256, true, true>;
