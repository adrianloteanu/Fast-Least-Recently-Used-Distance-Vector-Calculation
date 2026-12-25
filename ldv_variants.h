#pragma once
#include "ldv_analysis.h"

// Opt-in experiments. The original LDVAnalysis remains the CLI default.
// In packed mode one unit of the base tree spans 64 input positions.
// The base tree stores counts for groups of two or more units.
template<bool Packed, bool Prune, bool Unroll, bool Scan = false>
class LDVVariant : private LDVAnalysis {
    using U = uint64_t;
    vector<U> words;

    U packedDistance(U prev, U now);
    template<int Delta> void adjust(U position, U span);

public:
    explicit LDVVariant(U expected = _DEFAULT_TRACE_SIZE);
    U do_transaction(U address);
    void reset();
    using LDVAnalysis::getDistanceVector;
    using LDVAnalysis::getProcessedRefs;
    U getCurrentInternalSize() const { return N * (Packed ? 64 : 1); }
};

using LDVPacked = LDVVariant<true, false, false>;
using LDVPruned = LDVVariant<false, true, false>;
using LDVUnrolled = LDVVariant<false, false, true>;
using LDVPackedPruned = LDVVariant<true, true, false>;
using LDVCombined = LDVVariant<true, true, true>;
using LDVScan = LDVVariant<true, true, true, true>;
