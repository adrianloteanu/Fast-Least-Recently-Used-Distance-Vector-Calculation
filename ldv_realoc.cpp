// Implementation of a fast "Least Recently Used Distance Vector" calculation - .cpp file
// Code written by Adrian Loteanu - adrianloteanu@yahoo.com
// Version 2.0

#include "ldv_analysis.h"

#include <algorithm>
#include <stdexcept>

LDVAnalysis::LDVAnalysis() : LDVAnalysis(_DEFAULT_TRACE_SIZE) {}

LDVAnalysis::LDVAnalysis(uint64_t expectedRefs)
    : N(4), addressesSoFar(0), An_1(0), An_2(0), distanceVector(_DISTANCE_BINS, 0)
{
    if (expectedRefs > logArray.max_size())
        throw length_error("trace size exceeds tree capacity");
    while (N < expectedRefs)
        N *= 2;
    logArray.resize(N);
}

void LDVAnalysis::reset()
{
    addressesSoFar = An_1 = An_2 = 0;
    fill(logArray.begin(), logArray.end(), 0);
    fill(distanceVector.begin(), distanceVector.end(), 0);
    reference_map.clear();
}

void LDVAnalysis::reallocate()
{
    // Level w occupies [w-2, 2w-2). Move it to the left half of
    // level 2w. The right half starts empty for future references.
    vector<uint64_t> grown(2 * N);
    for (uint64_t w = N / 2; w >= 2; w /= 2)
        copy_n(logArray.begin() + (w - 2), w, grown.begin() + (2 * w - 2));
    grown[0] = logArray[0] + logArray[1];
    logArray.swap(grown);
    N *= 2;
}

uint64_t LDVAnalysis::log2_64 (uint64_t value)
{
	const uint64_t deBruijn = 0x07EDD5E59A4E28C2;
	value |= value >> 1;
	value |= value >> 2;
	value |= value >> 4;
	value |= value >> 8;
	value |= value >> 16;
	value |= value >> 32;
	return conversion_table[((uint64_t)((value - (value >> 1))*deBruijn)) >> 58];
}

uint64_t LDVAnalysis::getCurrentInternalSize()
{
	return N;
}


vector<uint64_t> LDVAnalysis::getInternalVector()
{
	return logArray;
}


vector<uint64_t> LDVAnalysis::getDistanceVector()
{
	return distanceVector;
}

uint64_t LDVAnalysis::getProcessedRefs()
{
	return addressesSoFar;
}

uint64_t LDVAnalysis::calculateIntervalDistance(uint64_t a,uint64_t b)
{
	uint64_t refDist = b-a; // inter reference interval distance
	uint64_t logRefDist = log2_64(refDist); // log base 2 of the inter reference distance
	uint64_t start,end;
	uint64_t sum= 0;
	uint64_t offset = a%(1ULL<<logRefDist);

	if(offset!=0)
		start = a - offset + (1ULL<<logRefDist);
	else
		start = a;
	end = start + (1ULL<<logRefDist);

	// A block extending past b is safe because future positions are empty.
	if(end > b)
		{
		logRefDist=logRefDist - 1;
		end = start + (1ULL<<logRefDist);
		}

	//start and end now mark one alligned 2^p-th zone of our reference array
	uint64_t Kth = N/(1ULL<<logRefDist);
	uint64_t P = start/(1ULL<<logRefDist);

	//In logarray the Kths start from K-2
	sum += logArray[Kth-2 + P];

	uint64_t h = 1ULL<<logRefDist;

	//Now keep expanding left
		while(h!=1)
			{
			// second condition checks for overflow
			if((start -h) < a || (start-h)>start )
				h=h>>1;
			else
				{
				start = start-h;
				sum+= logArray[N/h -2 + start/h];
				}
			}
	// And now right
			h = 1ULL<<logRefDist;
			while(h!=1)
			{
			if((end +h) > b)
				h=h>>1;
			else
				{
				sum+= logArray[N/h -2 + end/h];
				end = end+h;
				}

			}
	//Finally kill the possible corner cases
	if(start > a ) sum++;
	if(end < b) sum++;

	return sum;
}

void LDVAnalysis::discountLogArray(uint64_t position)
{
	uint64_t M = N>>1;
	//uint64_t p=1; // N/2^p
	uint64_t pow2_p = 1;
	while (M != 1)
		{
		uint64_t K = position/M;
		pow2_p=pow2_p<<1;
		//K Represents the K-th M/2p-th (half,quarter,eith,etc...)
		uint64_t logIndex = pow2_p-2;
		logIndex+=K;
		logArray[logIndex]--;
		M=M>>1;
		//p++;
		}
	return;
}

void LDVAnalysis::updateLogArray(uint64_t position)
{

	uint64_t M = N>>1;
	//uint64_t p=1; // N/2^p
	uint64_t pow2_p = 1;
	while (M != 1)
		{
		uint64_t K = position/M;
		pow2_p=pow2_p<<1;
		//K Represents the K-th M/2p-th (half,quarter,eith,etc...)
		uint64_t logIndex = pow2_p-2;
		logIndex+=K;
		logArray[logIndex]++;
		M=M>>1;
		//p++;
		}
	return;
}

uint64_t LDVAnalysis::do_transaction(uint64_t address)
{
    const uint64_t i = addressesSoFar;
    if (i == N)
        reallocate();

    auto entry = reference_map.emplace(address, i);
    uint64_t stackDistance = UNSIGNED_INFINITY;
    if (!entry.second) {
        const uint64_t prev = entry.first->second;
        const uint64_t gap = i - prev;
        if (gap <= 2)
            stackDistance = gap;
        else if (gap == 3)
            stackDistance = 1 + An_1 + An_2;
        else
            stackDistance = calculateIntervalDistance(prev, i);

        An_2 = (gap != 1);
        discountLogArray(prev);
        entry.first->second = i;
    } else {
        An_2 = 1;
    }
    An_1 = 1;
    updateLogArray(i);
    ++addressesSoFar;
    ++distanceVector[min<uint64_t>(log2_64(stackDistance), _DISTANCE_BINS - 1)];
    return stackDistance;
}

void LDVAnalysis::print_stats(unsigned core_no)
{
	std::vector<uint64_t> dv = this->getDistanceVector();

	// Print the feature vector in SimPoint format
	{
		std::cout << "T:";
		for(int i=0; i<_DISTANCE_BINS; i++)
		{
			if(i == (_DISTANCE_BINS - 1)) {
				std::cout << i + 1 <<":"<< dv[i];
			}
			else {
				std::cout << i + 1 <<":"<< dv[i] << " ";
			}
		}
		std::cout << std::endl << std::endl;
	}

	// Print the feature vector in SimPoint format
	std::cout << "-----------Core No: " << core_no << "-----------" << std::endl;
	std::cout << "-----------LRU Stack Distances Vector-----------" << std::endl;
	for(int i=0;i<_DISTANCE_BINS;i++)
	{
		std::cout << "d[2^" << i <<"]= "<< dv[i] << std::endl;
	}
	std::cout << "-----------LRU Stack Distances Vector-----------\n" << std::endl;
}

void LDVAnalysis::write_stats(const char *file_name, unsigned core_no)
{
	if(file_name == NULL) {
		perror("The filename is invalid or null\n");
	}

	// Redirect the STDOUT to a file
	std::ofstream out(file_name, std::ofstream::out | std::ofstream::app);
	std::streambuf *coutbuf = std::cout.rdbuf();
	std::cout.rdbuf(out.rdbuf());

	// Print statistics to stdout (captured by this function in a file)
	this->print_stats(core_no);

	// Output to STDOUT again
	std::cout.rdbuf(coutbuf);
}

// Experimental policies share the baseline translation unit so the compiler
// can inline the same distance, growth and counter routines in every case.
#include "ldv_variants.h"

template<bool Packed, bool Prune, bool Unroll, bool Scan>
LDVVariant<Packed, Prune, Unroll, Scan>::LDVVariant(U expected)
    : LDVAnalysis(Packed ? expected / 64 + (expected % 64 != 0) : expected),
      words(Packed ? N : 0) {}

template<bool Packed, bool Prune, bool Unroll, bool Scan>
void LDVVariant<Packed, Prune, Unroll, Scan>::reset() {
    LDVAnalysis::reset();
    fill(words.begin(), words.end(), 0);
}

template<bool Packed, bool Prune, bool Unroll, bool Scan>
uint64_t LDVVariant<Packed, Prune, Unroll, Scan>::packedDistance(U prev, U now) {
    U w = prev / 64;
    // The old bit is still active. All positions from now on are zero.
    U d = __builtin_popcountll(words[w] >> (prev % 64));
    if ((w & 1) == 0) d += __builtin_popcountll(words[w + 1]);

    // Query complete pairs after the old pair through the current one.
    // Even endpoints avoid the baseline's implicit single-position leaves.
    U first = (w | 1) + 1;
    U end = ((now / 64) | 1) + 1;
    if (first == end) return d;
    if (end - first == 2) return d + logArray[N / 2 - 2 + first / 2];
    if (Scan) {
        // The largest aligned block at first has size lowbit(first).
        // Its count sits at N/size - 2 + first/size. The final block
        // can run past end because no later position is active yet.
        while (first < end) {
            d += logArray[((N + first) >> __builtin_ctzll(first)) - 2];
            first += first & -first;
        }
        return d;
    }
    return d + calculateIntervalDistance(first, end);
}

// Preserve the two independent paths and their top-down traversal. Only
// the start level changes for pruning. The unrolled body issues four
// distinct counter operations without changing which counters are touched.
template<bool Packed, bool Prune, bool Unroll, bool Scan>
template<int Delta>
void LDVVariant<Packed, Prune, Unroll, Scan>::adjust(U position, U span) {
    U width = Prune ? N / span : 2;
    if (Unroll) {
        while (span >= 16) {
            logArray[width - 2 + position / span] += Delta;
            logArray[2 * width - 2 + position / (span / 2)] += Delta;
            logArray[4 * width - 2 + position / (span / 4)] += Delta;
            logArray[8 * width - 2 + position / (span / 8)] += Delta;
            span /= 16;
            width *= 16;
        }
    }
    for (; span > 1; span /= 2, width *= 2)
        logArray[width - 2 + position / span] += Delta;
}

template<bool Packed, bool Prune, bool Unroll, bool Scan>
uint64_t LDVVariant<Packed, Prune, Unroll, Scan>::do_transaction(U address) {
    const U i = addressesSoFar;
    const U now = Packed ? i / 64 : i;
    if (now == N) {
        if (Packed) words.resize(2 * N);
        reallocate();
    }

    auto entry = reference_map.emplace(address, i);
    U distance = UNSIGNED_INFINITY;
    U span = N / 2;
    if (!entry.second) {
        const U prev = entry.first->second;
        const U old = Packed ? prev / 64 : prev;
        const U gap = i - prev;
        if (gap <= 2) distance = gap;
        else if (gap == 3) distance = 1 + An_1 + An_2;
        else if (Packed) distance = packedDistance(prev, i);
        else distance = calculateIntervalDistance(prev, i);

        // Highest differing bit selects the children of the lowest
        // common ancestor. Shared counts have zero net change. When
        // both units are in one pair there is no counter to change.
        if (Prune) {
            const U diff = old ^ now;
            span = diff < 2 ? 1 : U(1) << (63 - __builtin_clzll(diff));
        }
        An_2 = (gap != 1);
        if (Packed) words[old] &= ~(U(1) << (prev % 64));
        if (Prune || Unroll) adjust<-1>(old, span);
        else discountLogArray(old);
        entry.first->second = i;
    } else {
        An_2 = 1;
    }

    An_1 = 1;
    if (Packed) words[now] |= U(1) << (i % 64);
    if (Prune || Unroll) adjust<1>(now, span);
    else updateLogArray(now);
    ++addressesSoFar;
    ++distanceVector[min<U>(log2_64(distance), _DISTANCE_BINS - 1)];
    return distance;
}

template class LDVVariant<true, false, false>;
template class LDVVariant<false, true, false>;
template class LDVVariant<false, false, true>;
template class LDVVariant<true, true, true>;
template class LDVVariant<true, true, false>;
template class LDVVariant<true, true, true, true>;

#include "ldv_aligned.h"
#if defined(__aarch64__) && defined(__ARM_NEON)
#include <arm_neon.h>
#endif

template<unsigned Width, bool Neon, bool Compact>
LDVAligned<Width, Neon, Compact>::LDVAligned(U expected, ldv_stream::CompactionLimit threshold)
    : LDVAnalysis(expected / half + (expected % half != 0)),
      words((N / 2) * (Width / 64)), limit(threshold) {}

template<unsigned Width, bool Neon, bool Compact>
void LDVAligned<Width, Neon, Compact>::reset() {
    LDVAnalysis::reset();
    fill(words.begin(), words.end(), 0);
    cursor = rebuilds = 0;
}

template<unsigned Width, bool Neon, bool Compact>
uint64_t LDVAligned<Width, Neon, Compact>::suffix(U prev) const {
    U w = prev / 64;
#if defined(__aarch64__) && defined(__ARM_NEON)
    if (Neon) {
        // Keep the bit for prev itself. Drop earlier lanes, mask the
        // partial lane, then count all selected bytes in parallel.
        const U *p = words.data() + (prev / Width) * (Width / 64);
        U partial = UINT64_MAX << (prev % 64);
        uint64x2_t mask = {(w & 1) ? 0 : partial, (w & 1) ? partial : UINT64_MAX};
        uint64x2_t lo = vld1q_u64(p);
        if (Width == 128) {
            uint64x2_t live = vandq_u64(lo, mask);
            return vaddlvq_u8(vcntq_u8(vreinterpretq_u8_u64(live)));
        }
        uint64x2_t hi = vld1q_u64(p + 2);
        uint64x2_t first = vdupq_n_u64((w & 2) ? 0 : UINT64_MAX);
        lo = vandq_u64(lo, vandq_u64(mask, first));
        hi = vandq_u64(hi, vorrq_u64(mask, first));
        uint8x16_t sum = vaddq_u8(vcntq_u8(vreinterpretq_u8_u64(lo)),
                                 vcntq_u8(vreinterpretq_u8_u64(hi)));
        return vaddlvq_u8(sum); // widen: 256 live positions are possible
    }
#endif
    U d = __builtin_popcountll(words[w] >> (prev % 64));
    if (Width >= 128 && !(w & 1)) d += __builtin_popcountll(words[w + 1]);
    if (Width == 256 && !(w & 2)) {
        U tail = (w & ~U(3)) + 2;
        d += __builtin_popcountll(words[tail]) + __builtin_popcountll(words[tail + 1]);
    }
    return d;
}

template<unsigned Width, bool Neon, bool Compact>
uint64_t LDVAligned<Width, Neon, Compact>::query(U prev, U now) const {
    U d = suffix(prev);
    // Identical aligned suffix scan, measured in half-blocks. The current
    // bit is still unset, so overshooting the end adds only zeros.
    U first = (prev / half | 1) + 1;
    U end = (now / half | 1) + 1;
    if (first == end) return d;
    if (end - first == 2) return d + logArray[N / 2 - 2 + first / 2];
    while (first < end) {
        d += logArray[((N + first) >> __builtin_ctzll(first)) - 2];
        first += first & -first;
    }
    return d;
}

// Both map layouts renumber live positions without sorting. Flat scans
// share the same bitmap compactor as streaming BK and packed Fenwick.
template<unsigned Width, bool Neon, bool Compact>
void LDVAligned<Width, Neon, Compact>::compact(ldv_stream::FlatPositions *flat) {
    U live = 0;
    if (flat) {
        flat->repack(words, logArray);
        live = flat->size();
    } else {
        for (U b = 0; b < N / 2; ++b) {
            live += suffix(b * Width);
            logArray[b] = live;
        }
        for (auto &kv : reference_map) {
            U old = kv.second;
            kv.second = logArray[old / Width] - suffix(old);
        }
        fill(words.begin(), words.end(), 0);
        fill_n(words.begin(), live / 64, UINT64_MAX);
        words[live / 64] = (U(1) << (live % 64)) - 1;
    }
    // Occupancy stays below 100%, leaving a boundary slot at every level.
    fill(logArray.begin(), logArray.end(), 0);
    U span = Width;
    for (U width = N / 2; width >= 2; width /= 2, span *= 2) {
        U full = live / span;
        fill_n(logArray.begin() + (width - 2), full, span);
        logArray[width - 2 + full] = live % span;
    }
    cursor = live;
    // Short-gap shortcuts must describe the new dense sequence.
    An_1 = (live >= 1);
    An_2 = (live >= 2);
    ++rebuilds;
}

template<unsigned Width, bool Neon, bool Compact>
uint64_t LDVAligned<Width, Neon, Compact>::prepare(ldv_stream::FlatPositions *flat) {
    U i = Compact ? cursor : addressesSoFar;
    if (i == N * half) {
        if (Compact && limit.accepts(flat ? flat->size() : reference_map.size(), i)) {
            compact(flat);
            i = cursor;
        } else {
            if (N >= UINT64_MAX / Width) throw length_error("trace capacity exhausted");
            words.resize(words.size() * 2);
            reallocate();
        }
    }

    return i;
}

template<unsigned Width, bool Neon, bool Compact>
uint64_t LDVAligned<Width, Neon, Compact>::do_transaction(U address) {
    U i = prepare();
    auto entry = reference_map.emplace(address, i);
    U prev = entry.second ? UNSIGNED_INFINITY : entry.first->second;
    if (!entry.second) entry.first->second = i;
    return apply(i, prev);
}

template<bool Compact>
uint64_t LDVFlatScan<Compact>::do_transaction(uint64_t address) {
    uint64_t i = this->prepare(&positions);
    return this->apply(i, positions.replace(address, i));
}

template<unsigned Width, bool Neon, bool Compact>
uint64_t LDVAligned<Width, Neon, Compact>::apply(U i, U prev) {
    U d = UNSIGNED_INFINITY;
    U p = N / 2 + i / Width;
    if (prev != UNSIGNED_INFINITY) {
        U gap = i - prev;
        if (gap <= 2) d = gap;
        else if (gap == 3) d = 1 + An_1 + An_2;
        else d = query(prev, i);

        An_2 = (gap != 1);
        words[prev / 64] &= ~(U(1) << (prev % 64));
        // Walk both paths together. Every shared ancestor has net delta
        // zero. Neither the root nor the shared part is read or written.
        for (U q = N / 2 + prev / Width; q != p; q >>= 1, p >>= 1) {
            --logArray[q - 2];
            ++logArray[p - 2];
        }
    } else {
        An_2 = 1;
        for (; p > 1; p >>= 1) ++logArray[p - 2];
    }
    An_1 = 1;
    words[i / 64] |= U(1) << (i % 64);
    ++addressesSoFar;
    if (Compact) cursor = i + 1;
    ++distanceVector[min<U>(log2_64(d), _DISTANCE_BINS - 1)];
    return d;
}

template class LDVAligned<128>;
template class LDVAligned<64>;
template class LDVAligned<256>;
template class LDVAligned<128, true>;
template class LDVAligned<256, true>;
template class LDVAligned<128, false, true>;
template class LDVAligned<256, true, true>;

template class LDVFlatScan<false>;
template class LDVFlatScan<true>;
