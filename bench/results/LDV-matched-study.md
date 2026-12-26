# Matched compaction for exact streaming reuse distance

**Compaction cut peak memory by 84–93% on both 100-million-reference traces.** All three methods finished with 262,144 timeline slots and peaked at 5.5–5.6 MiB when compaction was enabled. Without it they grew to 134,217,728 slots. The effect on time depends on the method and workload.

* **LDV won the hot set in both groups.** The ordinary flat-map NEON 256 scan processed 100 million references in 1.101 seconds. Repacking raised that to 1.245 seconds and cut peak RSS from 35.6 to 5.5 MiB. At comparable memory, compacting LDV took 10.7% less time than compacting Bennett–Kruskal and 11.6% less than compacting Fenwick.
* **Packed Fenwick won uniform in both groups.** Repacking reduced median time by 8.3% on uniform and 6.0% on the hot set. It finished ahead of its own growing version in every matched synthetic trial. Compaction increased LDV time in all ten of those comparisons. Bennett–Kruskal took 3.5% longer on the hot set and 1.9% less time on uniform.
* **The public inputs showed little memory benefit.** Twitter triggered six compactions. LDV and Fenwick had overlapping time ranges there. BERT triggered zero compactions because its live population was too large at each boundary. The small BERT time differences between paired builds cannot be attributed to reclaiming space. Packed Fenwick had the lowest BERT times.

Choose the growing LDV when hot-set throughput matters and space permits. The compact LDV is attractive on that workload when timeline memory is scarce. Compact Fenwick led on the uniform workload by a wide margin. The four traces do not support a universal winner.

## Median time in seconds / maximum peak RSS in MiB

| Algorithm · compaction | Hot set | Uniform | Twitter | BERT |
|:--|--:|--:|--:|--:|
| LDV NEON 256 · off | 1.1009 / 35.6 | 2.6351 / 35.7 | 0.2831 / 53.6 | 0.1662 / 101.6 |
| LDV NEON 256 · on | 1.2452 / 5.5 | 2.7662 / 5.5 | 0.2901 / 53.6 | 0.1656 / 101.5 |
| Bennett–Kruskal · off | 1.3484 / 72.6 | 4.0894 / 74.6 | 0.3195 / 55.6 | 0.1656 / 101.5 |
| Bennett–Kruskal · on | 1.3949 / 5.5 | 4.0097 / 5.6 | 0.3222 / 53.6 | 0.1640 / 101.5 |
| Packed Fenwick · off | 1.4991 / 34.6 | 2.2847 / 34.7 | 0.2872 / 53.6 | 0.1228 / 101.6 |
| Packed Fenwick · on | 1.4094 / 5.5 | 2.0955 / 5.5 | 0.2830 / 53.6 | 0.1221 / 101.6 |

## Change with compaction in elapsed time / peak RSS

Negative values indicate reductions relative to the same algorithm with compaction off.

| Algorithm | Hot set | Uniform | Twitter | BERT |
|:--|--:|--:|--:|--:|
| LDV NEON 256 | +13.1% / -84.5% | +5.0% / -84.5% | +2.5% / -0.1% | -0.3% / 0.0% |
| Bennett–Kruskal | +3.5% / -92.4% | -1.9% / -92.5% | +0.9% / -3.6% | -1.0% / 0.0% |
| Packed Fenwick | -6.0% / -84.0% | -8.3% / -84.1% | -1.5% / 0.0% | -0.6% / 0.0% |

## Observed time ranges in seconds

| Algorithm · compaction | Hot set | Uniform | Twitter | BERT |
|:--|--:|--:|--:|--:|
| LDV NEON 256 · off | 1.0913–1.1209 | 2.6314–2.6394 | 0.2741–0.2855 | 0.1607–0.1752 |
| LDV NEON 256 · on | 1.1911–1.2723 | 2.7523–2.8133 | 0.2839–0.3013 | 0.1618–0.1677 |
| Bennett–Kruskal · off | 1.2938–1.3820 | 3.9729–4.1678 | 0.3178–0.3328 | 0.1625–0.1738 |
| Bennett–Kruskal · on | 1.3734–1.4681 | 3.8864–4.0752 | 0.3211–0.3261 | 0.1632–0.1700 |
| Packed Fenwick · off | 1.4779–1.5552 | 2.2750–2.2978 | 0.2814–0.2912 | 0.1197–0.1244 |
| Packed Fenwick · on | 1.3902–1.4318 | 2.0743–2.1301 | 0.2800–0.2861 | 0.1203–0.1260 |

## Maintenance transactions in one separate replay

| Trace | Method | Event | Count | Final slots | Median µs | P95 µs | Max µs | Sum ms |
|:--|--:|--:|--:|--:|--:|--:|--:|--:|
| Hot set | LDV NEON 256 · off | grow | 15 | 134,217,728 | 12.0 | 2,126.4 | 2,126.4 | 3.98 |
| Hot set | LDV NEON 256 · on | grow | 6 | 262,144 | 0.5 | 4.5 | 4.5 | 0.01 |
| Hot set | LDV NEON 256 · on | compact | 525 | 262,144 | 284.4 | 307.0 | 380.1 | 146.65 |
| Hot set | Bennett–Kruskal · off | grow | 15 | 134,217,728 | 30.9 | 5,653.6 | 5,653.6 | 10.17 |
| Hot set | Bennett–Kruskal · on | grow | 6 | 262,144 | 2.9 | 6.6 | 6.6 | 0.02 |
| Hot set | Bennett–Kruskal · on | compact | 525 | 262,144 | 286.8 | 308.5 | 383.4 | 147.91 |
| Hot set | Packed Fenwick · off | grow | 15 | 134,217,728 | 8.0 | 1,863.0 | 1,863.0 | 3.37 |
| Hot set | Packed Fenwick · on | grow | 6 | 262,144 | 1.5 | 4.2 | 4.2 | 0.01 |
| Hot set | Packed Fenwick · on | compact | 525 | 262,144 | 285.2 | 314.9 | 579.9 | 147.97 |
| Uniform | LDV NEON 256 · off | grow | 15 | 134,217,728 | 15.0 | 2,335.8 | 2,335.8 | 4.44 |
| Uniform | LDV NEON 256 · on | grow | 6 | 262,144 | 0.8 | 5.4 | 5.4 | 0.01 |
| Uniform | LDV NEON 256 · on | compact | 508 | 262,144 | 284.4 | 300.1 | 329.6 | 145.64 |
| Uniform | Bennett–Kruskal · off | grow | 15 | 134,217,728 | 23.0 | 5,562.7 | 5,562.7 | 11.33 |
| Uniform | Bennett–Kruskal · on | grow | 6 | 262,144 | 2.6 | 16.6 | 16.6 | 0.03 |
| Uniform | Bennett–Kruskal · on | compact | 508 | 262,144 | 286.2 | 310.8 | 839.5 | 148.42 |
| Uniform | Packed Fenwick · off | grow | 15 | 134,217,728 | 11.2 | 2,616.8 | 2,616.8 | 4.60 |
| Uniform | Packed Fenwick · on | grow | 6 | 262,144 | 1.7 | 3.2 | 3.2 | 0.01 |
| Uniform | Packed Fenwick · on | compact | 508 | 262,144 | 288.0 | 305.2 | 330.4 | 147.33 |
| Twitter | LDV NEON 256 · off | grow | 12 | 16,777,216 | 7.0 | 161.5 | 161.5 | 0.40 |
| Twitter | LDV NEON 256 · on | grow | 10 | 4,194,304 | 3.0 | 60.7 | 60.7 | 0.14 |
| Twitter | LDV NEON 256 · on | compact | 6 | 4,194,304 | 1,375.1 | 6,053.2 | 6,053.2 | 12.68 |
| Twitter | Bennett–Kruskal · off | grow | 12 | 16,777,216 | 9.3 | 520.5 | 520.5 | 0.92 |
| Twitter | Bennett–Kruskal · on | grow | 10 | 4,194,304 | 4.5 | 158.5 | 158.5 | 0.31 |
| Twitter | Bennett–Kruskal · on | compact | 6 | 4,194,304 | 1,365.0 | 5,998.8 | 5,998.8 | 12.69 |
| Twitter | Packed Fenwick · off | grow | 12 | 16,777,216 | 5.0 | 169.5 | 169.5 | 0.32 |
| Twitter | Packed Fenwick · on | grow | 10 | 4,194,304 | 2.7 | 53.1 | 53.1 | 0.11 |
| Twitter | Packed Fenwick · on | compact | 6 | 4,194,304 | 1,379.3 | 6,041.6 | 6,041.6 | 12.68 |
| BERT | LDV NEON 256 · off | grow | 10 | 4,194,304 | 3.3 | 56.4 | 56.4 | 0.13 |
| BERT | LDV NEON 256 · on | grow | 10 | 4,194,304 | 3.4 | 57.8 | 57.8 | 0.13 |
| BERT | Bennett–Kruskal · off | grow | 10 | 4,194,304 | 4.4 | 98.1 | 98.1 | 0.24 |
| BERT | Bennett–Kruskal · on | grow | 10 | 4,194,304 | 5.7 | 97.2 | 97.2 | 0.22 |
| BERT | Packed Fenwick · off | grow | 10 | 4,194,304 | 3.4 | 40.1 | 40.1 | 0.10 |
| BERT | Packed Fenwick · on | grow | 10 | 4,194,304 | 3.4 | 37.4 | 37.4 | 0.10 |

P95 is the nearest-rank percentile among the events of the indicated type. On small samples it equals the maximum. Each timing covers the complete transaction crossing the boundary. It includes ordinary lookup and insertion, and excludes isolated map growth at other references. One replay is a diagnostic, not a latency guarantee. On Twitter the slowest compaction took roughly 6 ms for each method. On the hot set, growth without compaction could also pause for milliseconds, but occurred only 15 times.

## Why the throughput effects differ

A separate replay counted normal operations directly from the timestamps. The following figures are per reference, with compaction off → on.

| Selected operations | Hot set | Uniform |
| --- | ---: | ---: |
| LDV counter writes | 2.31 → 1.94 | 18.21 → 16.94 |
| BK counter writes | 4.60 → 4.22 | 22.20 → 20.93 |
| Fenwick prefix reads | 10.14 → 6.26 | 10.14 → 5.72 |
| Fenwick decrements | 1.15 → 1.09 | 5.55 → 5.59 |

Every set bit in the old Fenwick word index causes one prefix read. Repacking makes these indices smaller, cutting the reads by 38% on the hot set and 44% on uniform. The paired updates in LDV and BK already stop at the first shared ancestor. Their counter writes fell by 16% and 8% on the hot set, and 7% and 6% on uniform. Logical operations exclude rebuilding, bitmap work, map accesses and Fenwick appends. They help explain the timing results but do not measure cycles or memory stalls.

The three compacting algorithms each spent about 146–148 ms in boundary transactions on either synthetic input in the separate replay. This is comparable in magnitude to LDV's observed median penalty of 144 ms and 131 ms. The throughputs and diagnostic replays are separate samples, so subtraction would not isolate the precise cost of a rebuild.

## What was held constant

All six configurations use the same linear-probing map, 4,096 starting slots, unknown-length input, growth by doubling, exact per-access distances and a 32-bin histogram. On reaching capacity, the compacting versions repack if at most one quarter of slots are live. Otherwise they grow. Each keeps every distinct key, including a key that has remained dormant over multiple compactions. No maximum cache size is assumed.

All three use the same rank computation. A prefix count per 128 timestamp bits is written into the existing tree storage. The algorithm counts live bits before each key, replaces its timestamp with that rank, and rebuilds the bitmap as a dense prefix. LDV reconstructs its 256-position hierarchy and short-gap state. BK reconstructs its 64-position leaves and internal counts. Fenwick reconstructs completed-word counters and retains an open final word. The processed reference count is independent of the reusable cursor.

The new BK control grows on demand, so its peak includes old and new counter arrays during resizing. The prior BK benchmark used a known-length allocation. The new Fenwick pair uses explicit capacity reservations. Compare pairs within this study. These are local streaming implementations of the algorithms and the results are specific to the full code paths measured.

## Measurement and validation

* Apple M3, 8 GiB RAM, macOS arm64, Apple Clang 21, C++14 and -O3. Five runs per cell, 120 throughput trials in fresh single-threaded processes. The runner shuffled the method order with seed 42. All measurements ran serially, with compilation, tests, input preparation and diagnostics outside the timed suite. Idle sleep was inhibited. User-initiated QoS was verified, with placement controlled by macOS.
* The runner waited for at least 30% on the macOS memory pressure indicator, set MallocLargeCache=0, and sampled high-water RSS and physical footprint against a 2 GiB stop threshold. The maximum observed process peak was 74.6 MiB. This guard cannot impose a system-wide limit.
* Elapsed seconds cover construction, reads, analysis, histogram and ordered checksum. Startup, destruction and CSV formatting are excluded. Every method read the same regular file via stdin without querying its length. Separate CLI runs used actual pipes.
* All 120 trials matched earlier reference counts, cold counts, bins and ordered checksums. All 24 event replays matched those digests. All 3,369 measured boundaries matched the schedules of the earlier LDV study by reference, kind and capacity for their corresponding setting. Each algorithm also matched the other two. All 24 complete CLI pipe replays matched the reference histograms. Unit, randomized, exhaustive LRU oracle, before-EOF, growth, threshold, reset, sanitizer and portable-fallback tests passed.
* The two synthetic inputs use seed 42 and 65,536 keys. About 95% of the hot-set accesses select among 64 keys. Uniform samples the whole key range. The [Twitter cluster 52](https://github.com/twitter/cache-trace) data comprise 10 million requests with 897,664 distinct object IDs from Yang, Yue and Vinayak, OSDI 2020 (CC BY). The [CXL-flash BERT](https://zenodo.org/records/7916219) prefix contains three million virtual addresses with 2,014,941 distinct keys from Shao-Peng Yang, Minjae Kim, Sanghyun Nam and Juhyung Park (CC BY 4.0). All four SHA-256 values matched the archive.

[Raw trials](LDV-matched-runs.csv) · [Boundary transactions](LDV-matched-events.csv) · [Work counts](LDV-matched-work.csv)
