# Streaming LDV optimization study

[Baseline source](https://github.com/adrianloteanu/Fast-Least-Recently-Used-Distance-Vector-Calculation/commit/41b9397a78cf99b74ea0bd4d207d29dce5c01fa0) · [Raw trials](LDV-optimization-runs.csv) · [Reproduction guide](https://github.com/adrianloteanu/Fast-Least-Recently-Used-Distance-Vector-Calculation/blob/main/bench/README.md)

## Findings

**Packing gave the largest consistent gain.** It cut median elapsed time by 23–52% across the four traces. On the 100-million-reference hot set it reduced the maximum measured streaming LDV peak from 1,260 MiB to 51 MiB. The combined variant was the fastest LDV mode by median on all four workloads, with speedups over the streaming baseline of 3.58× on the hot set, 1.55× on uniform, 1.67× on Twitter and 1.33× on BERT.

Pruning helped most when repeated accesses were close. Adding it to packing saved another 41.5% of elapsed time on the hot set, compared with 7.6% on uniform. On BERT it increased the median by 3.5%. Manual unrolling alone changed both 100-million-reference medians by at most 3.1%. With packing and pruning already enabled, unrolling reduced the uniform median from 8.254 to 8.045 seconds. The ranges overlap on the other three workloads, so more trials would help separate small effects from noise.

**Recommendation.** Use the combined variant for further speed experiments and keep the original as the reference. The combined implementation beat the splay tree and serial Increment-and-Freeze on these inputs. Packed Bennett–Kruskal led the hot set and packed online Fenwick led the other three. The data support a memory and throughput improvement within LDV. A broader speed leadership claim would require new evidence.

## Median elapsed seconds

Three serial trials per method and workload. Lower is faster. **Bold** marks the fastest method in each column. All experimental LDV rows process the stream without a length hint. The pre-sized LDV row uses the same original implementation with a length hint.

| Method | Hot set | Uniform | Twitter | BERT |
|:--|--:|--:|--:|--:|
| LDV baseline, stream | 7.319 | 12.452 | 1.257 | 0.493 |
| Packing alone | 3.512 | 8.932 | 0.868 | 0.378 |
| Pruning alone | 6.148 | 12.213 | 1.310 | 0.444 |
| Unrolling alone | 7.095 | 12.489 | 1.262 | 0.440 |
| Packing + pruning | 2.056 | 8.254 | 0.765 | 0.391 |
| Packing + pruning + unrolling | 2.042 | 8.045 | 0.754 | 0.370 |
| LDV baseline, pre-sized | 7.172 | 12.617 | 1.311 | 0.476 |
| Packed Bennett–Kruskal | **1.367** | 4.691 | 0.556 | 0.324 |
| Pre-sized Fenwick | 6.135 | 8.179 | 0.841 | 0.365 |
| Packed online Fenwick | 1.645 | **2.835** | **0.487** | **0.275** |
| libCacheSim splay tree | 12.379 | 25.985 | 2.539 | 0.830 |
| Increment-and-Freeze | 13.979 | 14.735 | 1.794 | 0.654 |

## Speedup over streaming LDV

Divide the median time of the default streaming implementation by the variant's median. Above 1 means the variant was faster. Ratios near 1 should be interpreted in light of the observed timing ranges.

| Method | Hot set | Uniform | Twitter | BERT |
|:--|--:|--:|--:|--:|
| Packing alone | 2.08 | 1.39 | 1.45 | 1.31 |
| Pruning alone | 1.19 | 1.02 | 0.96 | 1.11 |
| Unrolling alone | 1.03 | 1.00 | 1.00 | 1.12 |
| Packing + pruning | 3.56 | 1.51 | 1.64 | 1.26 |
| Packing + pruning + unrolling | 3.58 | 1.55 | 1.67 | 1.33 |

## Impact of each additional change

Each cell shows the percentage change in median elapsed time versus the named comparator. Negative values mean less time. The first three comparisons isolate individual source changes. The last two measure the incremental impact as changes are combined.

| Method | Hot set | Uniform | Twitter | BERT |
|:--|--:|--:|--:|--:|
| Packing alone vs LDV baseline, stream | -52.0 | -28.3 | -31.0 | -23.4 |
| Pruning alone vs LDV baseline, stream | -16.0 | -1.9 | +4.2 | -9.9 |
| Unrolling alone vs LDV baseline, stream | -3.1 | +0.3 | +0.4 | -10.8 |
| Packing + pruning vs Packing alone | -41.5 | -7.6 | -11.9 | +3.5 |
| Packing + pruning + unrolling vs Packing + pruning | -0.7 | -2.5 | -1.5 | -5.5 |

## Maximum observed peak resident memory in MiB

| Method | Hot set | Uniform | Twitter | BERT |
|:--|--:|--:|--:|--:|
| LDV baseline, stream | 1,259.7 | 1,152.5 | 227.8 | 125.0 |
| Packing alone | 51.2 | 50.2 | 49.6 | 91.6 |
| Pruning alone | 1,224.3 | 1,161.9 | 227.8 | 125.0 |
| Unrolling alone | 1,182.8 | 1,133.5 | 227.8 | 125.0 |
| Packing + pruning | 51.2 | 50.2 | 49.6 | 91.6 |
| Packing + pruning + unrolling | 51.2 | 50.2 | 49.6 | 91.6 |
| LDV baseline, pre-sized | 1,029.0 | 1,029.0 | 172.8 | 123.5 |
| Packed Bennett–Kruskal | 53.1 | 53.1 | 50.8 | 93.0 |
| Pre-sized Fenwick | 768.0 | 768.0 | 121.0 | 114.4 |
| Packed online Fenwick | 35.2 | 34.3 | 48.0 | 91.6 |
| libCacheSim splay tree | 7.1 | 7.1 | 72.2 | 153.2 |
| Increment-and-Freeze | 20.9 | 26.5 | 166.3 | 191.3 |

Resident memory varies with paging and compression. At 100 million references the baseline allocates 1 GiB for its counter array. Packing uses two arrays of 2,097,152 64-bit entries for a total of 32 MiB. Growth also needs temporary storage. The map of last positions has one entry per distinct key. It accounts for a larger fraction of the footprint on BERT, with over two million distinct addresses.

## Median throughput in millions of references per second

| Method | Hot set | Uniform | Twitter | BERT |
|:--|--:|--:|--:|--:|
| LDV baseline, stream | 13.66 | 8.03 | 7.95 | 6.08 |
| Packing alone | 28.47 | 11.20 | 11.52 | 7.94 |
| Pruning alone | 16.26 | 8.19 | 7.63 | 6.75 |
| Unrolling alone | 14.09 | 8.01 | 7.92 | 6.82 |
| Packing + pruning | 48.65 | 12.11 | 13.07 | 7.67 |
| Packing + pruning + unrolling | 48.97 | 12.43 | 13.27 | 8.12 |
| LDV baseline, pre-sized | 13.94 | 7.93 | 7.63 | 6.30 |
| Packed Bennett–Kruskal | 73.15 | 21.32 | 17.99 | 9.26 |
| Pre-sized Fenwick | 16.30 | 12.23 | 11.89 | 8.21 |
| Packed online Fenwick | 60.80 | 35.28 | 20.52 | 10.90 |
| libCacheSim splay tree | 8.08 | 3.85 | 3.94 | 3.61 |
| Increment-and-Freeze | 7.15 | 6.79 | 5.57 | 4.59 |

## Observed elapsed time ranges in seconds

Minimum through maximum of the three trials per cell. The ranges describe these runs on this machine. They are not confidence intervals.

| Method | Hot set | Uniform | Twitter | BERT |
|:--|--:|--:|--:|--:|
| LDV baseline, stream | 7.029–7.370 | 12.449–12.672 | 1.210–1.356 | 0.464–0.539 |
| Packing alone | 3.510–3.565 | 8.921–9.107 | 0.817–0.876 | 0.369–0.392 |
| Pruning alone | 5.967–6.223 | 11.948–12.219 | 1.170–1.388 | 0.440–0.457 |
| Unrolling alone | 6.976–7.196 | 12.465–12.555 | 1.248–1.438 | 0.439–0.453 |
| Packing + pruning | 2.026–2.110 | 8.226–8.720 | 0.744–0.897 | 0.369–0.395 |
| Packing + pruning + unrolling | 2.026–2.051 | 7.982–8.076 | 0.736–0.865 | 0.368–0.372 |
| LDV baseline, pre-sized | 6.919–7.261 | 12.496–12.653 | 1.216–1.413 | 0.460–0.599 |
| Packed Bennett–Kruskal | 1.360–1.414 | 4.685–4.790 | 0.519–0.636 | 0.323–0.384 |
| Pre-sized Fenwick | 5.956–6.241 | 8.108–8.216 | 0.810–0.872 | 0.348–0.377 |
| Packed online Fenwick | 1.621–1.650 | 2.829–2.865 | 0.466–0.515 | 0.271–0.283 |
| libCacheSim splay tree | 12.243–12.401 | 25.861–26.587 | 2.472–2.891 | 0.753–0.852 |
| Increment-and-Freeze | 13.962–14.084 | 14.728–14.840 | 1.793–1.800 | 0.646–0.687 |

## Inputs

| Workload | References | Distinct keys | Key selection |
| --- | ---: | ---: | --- |
| Hot set | 100,000,000 | 65,536 | About 95% from 64 keys, remainder from 65,536 |
| Uniform | 100,000,000 | 65,536 | Uniform over the same 65,536 keys |
| Twitter | 10,000,000 | 897,664 | Cluster 52 object IDs, all requests in order |
| BERT | 3,000,000 | 2,014,941 | First three million virtual addresses in the published trace |

The synthetic traces use MT19937-64 seeded with 42. All four input files matched the SHA-256 values recorded in the reproduction guide. The real workloads are smaller than the two synthetic traces.

The [Twitter trace](https://github.com/twitter/cache-trace) is the libCacheSim cluster 52 sample from Yang, Yue and Vinayak, OSDI 2020 (CC BY). Only object IDs are used, ignoring sizes and TTLs. The [BERT input](https://zenodo.org/records/7916219) comes from *Memory Traces for the CXL-flash Simulator*, Shao-Peng Yang, Minjae Kim, Sanghyun Nam and Juhyung Park (CC BY 4.0). It uses field three from the processed virtual-address trace, including reads and writes.

## Implementation and checks

Packing replaces the counters for spans of 2 through 64 positions with bitmaps. On a repeat, population counts evaluate the suffix of the old pair of words. The original interval routine evaluates any remaining pairs through the current pair. Pruning starts both updates below the common ancestor of the two positions. Four-way unrolling exposes operations on four different levels within each update loop. These are elapsed time comparisons. They do not measure instructions per cycle directly.

The packed [Bennett–Kruskal](https://doi.org/10.1147/rd.194.0353) and two Fenwick baselines are local implementations. The splay-tree adapter links [libCacheSim's original tree](https://github.com/cacheMon/libCacheSim/tree/f7c85f8a538e62129e55e90c0ce4c0f605bd78ba) with the same last-occurrence map. [Increment-and-Freeze](https://github.com/etwest/Increment-and-Freeze/tree/da5f4d368254d9d390b290b16922bf83caea987e) uses the authors' serial implementation without an effective cache cutoff. The adapter differences cumulative hit counts to recover the position histogram.

All 144 trials matched on record counts, first touches and every histogram bin, including comparison with the earlier baseline run. All 132 trials that return per-reference results also matched an ordered 64-bit checksum. Increment-and-Freeze only reports aggregate counts. The digest is a regression check. Separate correctness tests check individual distances against a linear LRU stack.

## Protocol and limitations

Apple M3 with 4 performance cores, 4 efficiency cores and 8 GiB RAM, macOS 27.3 arm64. Apple Clang 21.0.0 with `-O3`, C++14 for the main harness, C++17 for the separate Increment-and-Freeze driver. The input order was hot set, uniform, Twitter and BERT. Per-reference methods used a seeded shuffle. Increment-and-Freeze ran as a separate final block. The order may affect timing.

The driver ran one trial at a time in fresh single-threaded processes and waited for each to exit. No competing benchmarks, builds or tests were launched during this suite. Timing includes construction, binary reads, analysis, checksum where available and histogram formation. It excludes startup, teardown, trace generation and printing. Every trial used a regular file on stdin. The five variants and the streaming baseline all started at 4,096 positions with no file-size lookup. Live pipes were checked separately.

Each trial requested and verified user-initiated QoS. [macOS selects the cores](https://developer.apple.com/documentation/apple-silicon/tuning-your-code-s-performance-for-apple-silicon/). P-core residency, clock speed and other applications were uncontrolled. The runner set `MallocLargeCache=0`, checked memory pressure before launches and sampled peak RSS and physical footprint with a 2 GiB stop threshold. All reported trials completed within the checks. A single large allocation can exceed the threshold between samples.
