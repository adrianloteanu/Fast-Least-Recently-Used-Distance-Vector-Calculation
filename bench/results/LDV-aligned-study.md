# Exact streaming LDV with aligned scans

**Use paired parent updates.** They simplified the code and reduced median time by 4.5% on the 100-million-reference hot set and 11.0% on uniform, compared with the earlier aligned scan. Both versions skip every shared counter. The paired loop computes fewer indices and needs no preliminary cutoff calculation. The uniform timings separated clearly. The other traces had overlapping ranges.

**On this M3, try `neon256` first.** Its median elapsed time was 27.1% lower than `scan` on the hot set, 20.7% lower on uniform, 10.5% lower on Twitter and 3.0% lower on BERT. It finished ahead of `scan` in all 20 matched trials, although public-trace timings varied across rounds. The original CLI default remains unchanged.

**Use `compact256` when the number of keys is small relative to stream length.** On the synthetic inputs it reduced peak RSS from about 37 MiB to 5.2 MiB. The hot-set median increased 3.5% and the uniform median changed by less than 0.1%. Rebuilding can delay a particular result. One Twitter rebuild took 15.1 ms.

## What changes in the update

Each counter counts active last occurrences in one aligned interval. The original `LDVAnalysis::do_transaction` queries the distance before it moves the active bit. On a repeat it calls `discountLogArray(prev)` and then `updateLogArray(i)`. Both start with intervals of size N/2 and finish with size 2. The implicit root has no stored counter. A block containing both timestamps gets two writes with zero net change.

For example, move a key from position 5 to 10, using zero-based positions and half-open intervals. The first shared block is [0, 16).

| Width | Subtract one | Add one |
| --- | --- | --- |
| 2 | [4, 6) | [10, 12) |
| 4 | [4, 8) | [8, 12) |
| 8 | [0, 8) | [8, 16) |
| 16 and above | Stop | Stop |

The previous `pruned` and `scan` variants compute the highest differing bit of the two indices and walk down from the largest nonshared intervals. The `parent` variant starts at the leaves and walks upward. Each parent index is a right shift. The array omits nodes 0 and 1, hence the offset of two.

```cpp
// N is the number of half-blocks. Width is 128 in the parent experiment.
auto p = N / 2 + i / Width;
auto q = N / 2 + prev / Width;
while (q != p) {
    --logArray[q - 2];
    ++logArray[p - 2];
    q >>= 1;
    p >>= 1;
}
```

On a first touch there is no old path, so the insertion updates every stored ancestor. On a repeat within one leaf the loop executes zero times. The bitmap still moves the active bit. This preserves exact per-access distances and requires no final length. The worst case is logarithmic even for nearby timestamps if they straddle a high-level boundary.

### How much work is avoided

Logical counter writes per reference, including cold references. Counts come from a separate replay of the same traces. They exclude hash probes, bitmap edits, growth copies and hardware cache behavior.

| Layout | Hot set | Uniform | Twitter | BERT |
| --- | ---: | ---: | ---: | ---: |
| Original full paths | 49.303 | 49.306 | 40.764 | 26.086 |
| Original with pruning | 13.865 | 32.197 | 18.867 | 25.318 |
| 128 positions, full paths | 37.307 | 37.310 | 29.303 | 18.116 |
| 128 positions, scan or parent | 3.265 | 20.203 | 9.123 | 17.348 |
| 256 positions, paired | 2.313 | 18.205 | 7.894 | 16.020 |

With the original two-position leaves, skipping shared ancestors removed 71.9% of writes on the hot set and 34.7% on uniform. The 128-position paired counts match the earlier XOR-based scan totals exactly. On the hot set, 70.5 million accesses fall within the same 256-position leaf. On uniform, only 193,859 do. The latter still needs about 18.2 counter writes per reference, compared with about 5.6 for the packed online Fenwick implementation in the earlier replay. Fenwick maintains completed words and avoids walking a separate insertion path on every access. These counts help explain the remaining uniform gap. They do not directly measure cycles.

## Median elapsed seconds

Five trials per cell. Lower is faster. The first eight rows are the aligned family. Each starts with 4,096 positions and the same standard hash map. The two 100-million-reference inputs have 65,536 distinct keys. The hot set draws about 95% of accesses from 64 keys. The public Twitter sample has 10 million requests and 897,664 keys. The BERT prefix has 3 million addresses and 2,014,941 distinct keys.

| Method | Hot set | Uniform | Twitter | BERT |
|:--|--:|--:|--:|--:|
| scan | 1.7178 | 4.2363 | 0.5685 | 0.3260 |
| parent | 1.6404 | 3.7713 | 0.5500 | 0.3155 |
| narrow | 1.6854 | 3.5299 | 0.5558 | 0.3172 |
| wide | 1.6641 | 3.9093 | 0.5339 | 0.3171 |
| neon | 1.4422 | 3.4498 | 0.5342 | 0.3207 |
| neon256 | 1.2527 | 3.3596 | 0.5088 | 0.3162 |
| compact | 1.7079 | 3.6989 | 0.5483 | 0.3165 |
| compact256 | 1.2969 | 3.3574 | 0.5177 | 0.3101 |
| bk | 1.3985 | 4.5880 | 0.5235 | 0.3151 |
| online | 1.6189 | 2.7514 | 0.4700 | 0.2728 |
| fenwick | 6.3791 | 8.1956 | 0.8121 | 0.3544 |
| splay | 12.2992 | 25.7088 | 2.3831 | 0.7467 |
| iaf | 13.8942 | 14.5675 | 1.7934 | 0.6252 |
| flat | 1.2177 | 2.4900 | 0.2580 | 0.1208 |
| bk-flat | 1.2675 | 4.0914 | 0.3151 | 0.1600 |
| online-flat | 1.4917 | 2.2473 | 0.2790 | 0.1269 |

`bk` is the local packed [Bennett–Kruskal implementation](https://doi.org/10.1147/rd.194.0353), `online` is packed streaming Fenwick, and `fenwick` is a pre-sized counter per position. `splay` uses the libCacheSim tree with the shared map. `iaf` is the authors’ serial Increment-and-Freeze aggregate. It provides no ordered distances. The last three rows use a different, flat hash table. The earlier `flat` hybrid uses a Fenwick-based index. Its results show why holding the map fixed matters, particularly on the public traces.

With the same map, `neon256` beat Bennett–Kruskal on both synthetic traces. Their ranges overlapped on both public traces. Packed streaming Fenwick took longer on the hot set and won the other three comparisons in all five rounds. For the next experiment, keep the 256-position NEON scan and substitute the same flat map used by the controls. The current results measure the map change only for the other algorithms.

## One change at a time

Each entry is 100 × (first median / second median − 1). Negative values indicate less elapsed time. The initial eight rows isolate one factor. The remaining rows compare complete implementations.

| Elapsed time change | Hot set | Uniform | Twitter | BERT |
|:--|--:|--:|--:|--:|
| parent vs scan | -4.5% | -11.0% | -3.2% | -3.2% |
| narrow vs parent | +2.7% | -6.4% | +1.0% | +0.5% |
| wide vs parent | +1.4% | +3.7% | -2.9% | +0.5% |
| neon vs parent | -12.1% | -8.5% | -2.9% | +1.6% |
| neon256 vs wide | -24.7% | -14.1% | -4.7% | -0.3% |
| neon256 vs neon | -13.1% | -2.6% | -4.8% | -1.4% |
| compact vs parent | +4.1% | -1.9% | -0.3% | +0.3% |
| compact256 vs neon256 | +3.5% | -0.1% | +1.7% | -1.9% |
| neon256 vs scan | -27.1% | -20.7% | -10.5% | -3.0% |
| compact256 vs scan | -24.5% | -20.7% | -8.9% | -4.9% |
| neon256 vs bk | -10.4% | -26.8% | -2.8% | +0.3% |
| neon256 vs online | -22.6% | +22.1% | +8.2% | +15.9% |
| compact256 vs bk | -7.3% | -26.8% | -1.1% | -1.6% |
| compact256 vs online | -19.9% | +22.0% | +10.1% | +13.6% |

* **Update path.** `parent` keeps the 128-position scan and ordinary population counts. It replaces the two top-down unrolled updates with the loop above.
* **Leaf width.** `narrow` halves the width and `wide` doubles it. Narrowing helped uniform. Widening alone showed no consistent benefit.
* **Suffix count.** `neon` and `neon256` mask the old leaf, count live bits per byte, then widen the reduction to accommodate a full 256-bit leaf. The ordinary C++ controls use compiler popcounts, which can also produce vector instructions. The explicit 256-position version cut the hot-set median by 24.7% against `wide`. Other architectures take the portable path.
* **Reusing space.** `compact` adds compaction to `parent`. `compact256` adds it to `neon256`. No input ordering, length hint or trace buffer is required.

## Space and pause lengths

Maximum peak process RSS in MiB among the five retained trials.

| Method | Hot set | Uniform | Twitter | BERT |
|:--|--:|--:|--:|--:|
| scan | 51.22 | 50.28 | 49.66 | 91.67 |
| parent | 51.22 | 50.28 | 49.66 | 91.67 |
| narrow | 76.23 | 74.27 | 53.41 | 92.28 |
| wide | 36.89 | 36.77 | 45.50 | 91.66 |
| neon | 51.22 | 50.28 | 49.66 | 91.67 |
| neon256 | 36.89 | 36.77 | 45.50 | 91.67 |
| compact | 5.23 | 5.23 | 45.64 | 91.70 |
| compact256 | 5.17 | 5.17 | 45.69 | 91.64 |
| bk | 53.12 | 53.12 | 50.80 | 93.06 |
| online | 35.23 | 34.30 | 48.05 | 91.66 |
| fenwick | 767.58 | 742.30 | 121.08 | 114.45 |
| splay | 7.12 | 7.12 | 72.28 | 153.28 |
| iaf | 20.89 | 26.45 | 166.33 | 191.36 |
| flat | 42.59 | 42.64 | 53.59 | 101.53 |
| bk-flat | 53.47 | 53.47 | 59.50 | 102.98 |
| online-flat | 34.62 | 34.69 | 53.61 | 101.55 |

When the timestamp array fills with at most one quarter of its positions active, the compacting variants compute cumulative leaf populations in the existing counter array. Each map value becomes its zero-based rank among active timestamps. Subtracting the inclusive suffix from the cumulative count through the end of that leaf gives precisely the number of live positions before the key. The code fills a dense prefix, reconstructs the tree and short-gap flags, and appends the incoming reference. Every key keeps its relative order. The total processed count and histogram do not reset.

If more than one quarter is live, the array doubles. With 4,096 starting slots, the capacity stays at most the larger of 4,096 and eight times the number of distinct keys. Repacking takes linear time in capacity and frees at least three quarters of it. A named binary input may supply its full length as a hint, so use `--stream` to get the space benefit. A stream of new keys still needs a growing map.

A separate replay timed the transaction crossing each boundary, including its ordinary work. The P95 is the nearest-rank 95th percentile over events of that kind, so small samples can have P95 equal to the maximum. These figures describe one replay and provide no latency guarantee. BERT never compacted. Twitter compacted six times but the map dominated peak memory.

| Trace / method | Event | Count | Final slots | Median µs | P95 µs | Max µs | Sum ms |
|:--|--:|--:|--:|--:|--:|--:|--:|
| Hot set / parent | grow | 15 | 134,217,728 | 20.2 | 2,799.5 | 2,799.5 | 5.43 |
| Hot set / neon256 | grow | 15 | 134,217,728 | 15.5 | 2,472.0 | 2,472.0 | 4.62 |
| Hot set / compact | grow | 6 | 262,144 | 1.2 | 5.2 | 5.2 | 0.01 |
| Hot set / compact | compact | 525 | 262,144 | 307.2 | 338.7 | 854.5 | 158.31 |
| Hot set / compact256 | grow | 6 | 262,144 | 0.9 | 3.6 | 3.6 | 0.01 |
| Hot set / compact256 | compact | 525 | 262,144 | 194.8 | 210.4 | 1,019.4 | 98.52 |
| Uniform / parent | grow | 15 | 134,217,728 | 22.3 | 3,531.9 | 3,531.9 | 6.94 |
| Uniform / neon256 | grow | 15 | 134,217,728 | 16.5 | 2,306.5 | 2,306.5 | 4.44 |
| Uniform / compact | grow | 6 | 262,144 | 1.7 | 4.6 | 4.6 | 0.01 |
| Uniform / compact | compact | 508 | 262,144 | 303.0 | 328.0 | 430.3 | 157.05 |
| Uniform / compact256 | grow | 6 | 262,144 | 1.1 | 3.0 | 3.0 | 0.01 |
| Uniform / compact256 | compact | 508 | 262,144 | 176.8 | 204.0 | 226.4 | 93.16 |
| Twitter / parent | grow | 12 | 16,777,216 | 5.4 | 304.5 | 304.5 | 0.58 |
| Twitter / neon256 | grow | 12 | 16,777,216 | 3.9 | 163.7 | 163.7 | 0.37 |
| Twitter / compact | grow | 10 | 4,194,304 | 4.0 | 69.2 | 69.2 | 0.17 |
| Twitter / compact | compact | 6 | 4,194,304 | 1,116.4 | 14,424.8 | 14,424.8 | 20.05 |
| Twitter / compact256 | grow | 10 | 4,194,304 | 3.5 | 70.0 | 70.0 | 0.14 |
| Twitter / compact256 | compact | 6 | 4,194,304 | 855.3 | 15,131.0 | 15,131.0 | 21.30 |
| BERT / parent | grow | 10 | 4,194,304 | 4.1 | 73.3 | 73.3 | 0.17 |
| BERT / neon256 | grow | 10 | 4,194,304 | 3.8 | 63.2 | 63.2 | 0.15 |
| BERT / compact | grow | 10 | 4,194,304 | 4.1 | 73.5 | 73.5 | 0.17 |
| BERT / compact256 | grow | 10 | 4,194,304 | 3.1 | 59.2 | 59.2 | 0.13 |

## Observed time ranges in seconds

| Method | Hot set | Uniform | Twitter | BERT |
|:--|--:|--:|--:|--:|
| scan | 1.7097–1.7295 | 4.1479–4.2890 | 0.5051–0.6086 | 0.2919–0.3382 |
| parent | 1.6240–1.8933 | 3.6994–3.8288 | 0.4898–0.6052 | 0.2877–0.3437 |
| narrow | 1.6745–1.7032 | 3.4370–3.5402 | 0.4942–0.6009 | 0.2881–0.3594 |
| wide | 1.6296–1.7728 | 3.7885–4.0208 | 0.4858–0.5440 | 0.2865–0.3236 |
| neon | 1.4288–1.4488 | 3.2055–3.5103 | 0.4732–0.5574 | 0.2889–0.3340 |
| neon256 | 1.2407–1.2720 | 3.2830–3.4432 | 0.4634–0.5503 | 0.2799–0.3289 |
| compact | 1.6940–1.7168 | 3.5853–3.7277 | 0.4897–0.5853 | 0.2860–0.3292 |
| compact256 | 1.2893–1.3150 | 3.2603–3.4098 | 0.4574–0.5780 | 0.2799–0.3278 |
| bk | 1.3474–1.5083 | 4.4796–4.7240 | 0.4610–0.5480 | 0.2855–0.3186 |
| online | 1.5873–1.6746 | 2.5173–2.7688 | 0.4134–0.4954 | 0.2519–0.2763 |
| fenwick | 6.3036–6.5491 | 7.7098–8.2337 | 0.7233–0.8420 | 0.3199–0.3695 |
| splay | 12.1121–12.4132 | 25.3827–26.0171 | 2.1160–2.4669 | 0.6832–0.8151 |
| iaf | 13.7347–13.9367 | 14.3035–14.6854 | 1.7409–1.8626 | 0.6181–0.6534 |
| flat | 1.1987–1.2281 | 2.4468–2.4984 | 0.2458–0.2657 | 0.1131–0.1256 |
| bk-flat | 1.2536–1.2822 | 3.7749–4.1797 | 0.2980–0.3201 | 0.1496–0.1740 |
| online-flat | 1.4768–1.5399 | 2.2147–2.2989 | 0.2628–0.2869 | 0.1114–0.1351 |

## Protocol and validation

* Apple M3, 8 GiB, macOS arm64, Apple Clang 21, C++14 and -O3, with C++17 for IAF. Each trial used a fresh single-threaded child. All trials, builds, tests and diagnostic replays ran serially. The guard requested and verified user-initiated QoS. macOS controlled core selection. There was no hard P-core pin.
* Before each trial the runner required at least 30% on the macOS memory pressure indicator and set MallocLargeCache=0. It sampled RSS and physical footprint with a 2 GiB stop threshold. The highest reported peak was 767.6 MiB. Sampling cannot cap other applications or allocations between checks.
* The runner shuffled methods with seed 42 for each trace, with IAF in a separate serial block. Construction, stdin reads, analysis, histogram and any ordered checksum were timed. Startup, destruction, trace preparation and CSV printing were excluded. All read the same regular files through stdin. Only `bk`, `bk-flat` and `fenwick` used input length.
* System sleep intervals coincided with anomalous hot-set Fenwick (927.7 s), hot-set Bennett–Kruskal (431.8 s) and uniform IAF (282.6 s) trials. Both complete affected rounds were repeated with idle sleep inhibited via `caffeinate -i`. Hot-set run 5 and uniform run 3 in the main CSV are those replacements. The original 32 rows remain in the replaced-rounds CSV. Every affected median moved by less than 1%. The study retains 320 of 352 full measurements.
* All 352 trials matched prior totals, cold counts and 32 bins. All 330 per-access trials and the 16 event replays matched the ordered rolling checksum. Direct checks covered all 19,683 length-nine sequences over three keys, randomized traces and growth across boundaries. Unit tests covered repeated compaction, exact threshold cases, dormant keys and reset. AddressSanitizer and UndefinedBehaviorSanitizer passed. The portable fallback passed the oracle suite with the NEON path disabled. Separate pipe checks matched all 100 million uniform references by histogram for `parent`, `neon256` and `compact256`. CLI tests verified output before EOF.
* Public inputs are [Twitter cluster 52](https://github.com/twitter/cache-trace) object IDs from Yang, Yue and Vinayak, OSDI 2020 (CC BY), and the first three million virtual addresses from the [CXL-flash BERT trace](https://zenodo.org/records/7916219) by Shao-Peng Yang, Minjae Kim, Sanghyun Nam and Juhyung Park (CC BY 4.0). The source archive includes conversion commands and input hashes in `bench/README.md`.

[Retained trials](LDV-aligned-runs.csv) · [Replaced rounds](LDV-aligned-replaced.csv) · [Maintenance events](LDV-aligned-events.csv) · [Update counts](LDV-aligned-updates.csv)
