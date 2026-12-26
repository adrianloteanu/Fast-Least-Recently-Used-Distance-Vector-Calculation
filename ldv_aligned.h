#pragma once
#include "ldv_analysis.h"
#include "ldv_stream.h"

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
    ldv_stream::CompactionLimit limit;

    U suffix(U prev) const;
    U query(U prev, U now) const;
    void compact(ldv_stream::FlatPositions *flat);
    U prepare(ldv_stream::FlatPositions *flat = nullptr);
    template<bool Fused = false> U apply(U i, U prev);
    template<bool, bool> friend class LDVFlatScan;

public:
    explicit LDVAligned(U expected = _DEFAULT_TRACE_SIZE, ldv_stream::CompactionLimit limit = {});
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

// Reuse the exact same 256-position kernel and growth policy. The inherited
// standard map stays empty. Repacking also uses the flat position map.
template<bool Compact, bool Fused = false>
class LDVFlatScan : private LDVAligned<256, true, Compact> {
    using Base = LDVAligned<256, true, Compact>;
    ldv_stream::FlatPositions positions;
public:
    using Base::Base;
    using Base::getDistanceVector;
    using Base::getProcessedRefs;
    using Base::getCurrentInternalSize;
    using Base::getCompactions;
    using Base::maintenanceDue;
    uint64_t do_transaction(uint64_t address);
    void reset() {
        Base::reset();
        positions.clear();
    }
};

using LDVNeonWideFlat = LDVFlatScan<false>;
using LDVCompactWideFlat = LDVFlatScan<true>;
// A matched Bennett–Kruskal traversal with LDV's exact 256-bit leaves.
using BKWideFlat = LDVFlatScan<true, true>;
