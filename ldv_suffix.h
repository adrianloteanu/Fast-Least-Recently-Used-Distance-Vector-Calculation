#pragma once
#include <cstdint>
#if defined(__aarch64__) && defined(__ARM_NEON)
#include <arm_neon.h>
#endif

namespace ldv_stream {
// Reuse the identical in-leaf rank primitive in the matched controls.
template<unsigned Width, bool Neon>
inline uint64_t suffixRank(const uint64_t *words, uint64_t prev) {
    using U = uint64_t;
    U w = prev / 64;
#if defined(__aarch64__) && defined(__ARM_NEON)
    if (Neon) {
        // Keep the bit for prev itself. Drop earlier lanes, mask the
        // partial lane, then count all selected bytes in parallel.
        const U *p = words + (prev / Width) * (Width / 64);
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
} // namespace ldv_stream
