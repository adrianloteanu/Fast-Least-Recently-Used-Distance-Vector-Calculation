# Streaming LDV performance investigation

[Published implementation](https://github.com/adrianloteanu/Fast-Least-Recently-Used-Distance-Vector-Calculation/commit/5898c52dbc9021eb86dd774e3a4191cf201989de) · [Raw timings](LDV-focus.csv) · [Tree work counts](LDV-work.csv)

## Recommendation

**For the original LDV design, start with the aligned scan.** Changing just the general interval query cuts uniform time by 46.6%, from 8.070 to 4.308 seconds, with the same tree and 50.2 MiB peak RSS. It beats the standard packed Bennett–Kruskal implementation on uniform input, but trails it on the hot set. Pre-sizing combined LDV saved at most 0.5% on the two synthetic traces. Retain streaming.

**For raw throughput, test the flat-map hybrid.** Compared with the published combined implementation it was 1.66× faster on the hot set, 3.22× on uniform, 2.70× on Twitter and 3.06× on BERT. With matched flat maps it used 19.8% less elapsed time than packed Fenwick on the hot set and 9.1% more on uniform. Twitter and BERT timings were close, with overlapping ranges. Relative to Bennett–Kruskal with a flat map the median was lower on all four traces, though the hot-set ranges overlap. These results do not establish a universal winner.

**Next tests.** For LDV, try replacing the remaining per-level division and shift calculations with direct parent-index updates while keeping the scan and standard map. For the hybrid, compare 64- and 128-position blocks with the same map. Only 0.20% of uniform references use the neighboring-block shortcut, and the larger blocks require more bitmap work. Measure resize latency separately from throughput before making a real-time claim.

## Median elapsed seconds

Five runs per cell. Lower is faster. Bold marks the fastest measured median for each input. The 100-million-reference inputs are synthetic. The smaller Twitter and BERT inputs are public traces. Compare methods within a column.

| Method | Hot set | Uniform | Twitter | BERT |
|:--|--:|--:|--:|--:|
| Published combined LDV | 2.046 | 8.070 | 0.765 | 0.381 |
| Combined LDV, length known | 2.046 | 8.031 | 0.747 | 0.378 |
| LDV with aligned scan | 1.722 | 4.308 | 0.589 | 0.335 |
| Fused ascent | 1.608 | 4.804 | 0.549 | 0.330 |
| Right subtrees only | 1.538 | 3.707 | 0.552 | 0.313 |
| Deferred updates | 1.617 | 3.237 | 0.495 | 0.289 |
| Deferred + neighbor shortcut | 1.481 | 3.229 | 0.503 | 0.287 |
| Bennett–Kruskal | 1.389 | 4.576 | 0.537 | 0.329 |
| Packed online Fenwick | 1.681 | 2.778 | 0.486 | 0.280 |
| Neighbor shortcut + flat map | **1.235** | 2.505 | **0.284** | 0.124 |
| Bennett–Kruskal + flat map | 1.265 | 4.056 | 0.322 | 0.159 |
| Packed Fenwick + flat map | 1.541 | **2.296** | 0.294 | **0.123** |

## Why the gap exists

### 1. The previous LDV spends time locating intervals it does not need to split

The published combined variant first counts the suffix of a pair of 64-bit words. For more distant reuses it finds an aligned interval inside the rest of the range, expands left and right, then walks two separate update paths. In the original M3 assembly the interval routine contains unsigned division instructions inside both expansion loops. The update loops also perform work to derive the level and index. This is static assembly evidence. It does not measure cycles spent on division.

At the moment of a query the newest position has not yet been inserted. Every bit at or after that position is zero. Starting at the first untouched word index f, take the largest aligned block starting there (size equals the lowest set bit of f). Advance by that size and repeat until the range is covered. The last block can extend past the requested end, because all extra positions are zero. This is valid for online suffix queries. It cannot be assumed for arbitrary historical intervals.

The scan experiment changes only that general query. It retains the same map, bitmap, update order, growth policy and histogram code. The fraction of references that reach this routine is an important predictor of how much this change helps.

| Share of references (%) | Hot set | Uniform | Twitter | BERT |
|:--|--:|--:|--:|--:|
| First touch | 0.07 | 0.07 | 8.98 | 67.16 |
| Same block | 52.38 | 0.10 | 34.07 | 0.00 |
| Adjacent block | 36.34 | 0.20 | 12.56 | 0.01 |
| General interval | 11.21 | 99.64 | 44.40 | 32.83 |

### 2. Tree layout and update scheduling change the cost per access

Packed Bennett–Kruskal ascends from 64-position leaves, adds selected newer siblings and updates both paths in the same loop until the paths meet. It can write more logical counters than LDV and still finish earlier. The fused experiment uses that approach on growing 128-position LDV leaves. The right-only variant stores just those right children that a suffix query can read. It uses a mirrored binary indexed tree.

Packed online Fenwick appends a counter once per completed 64-position word. It never updates the insertion path on every access. The deferred experiment borrows this policy at 128-position granularity. It uses local population counts for same-block reuses. The adjacent variant can also count two bitmaps for neighboring blocks without a prefix walk. Both remain exact and return the answer immediately. These variants use Fenwick techniques and should be described as hybrids.

| Counter operations per reference | Hot set | Uniform | Twitter | BERT |
|:--|--:|--:|--:|--:|
| Combined, scan and fused writes | 3.27 | 20.20 | 9.12 | 17.35 |
| Bennett–Kruskal writes | 4.60 | 22.21 | 10.75 | 20.33 |
| Right-only writes | 1.63 | 10.10 | 4.58 | 8.82 |
| Packed online Fenwick writes | 1.16 | 5.57 | 2.29 | 2.33 |
| Deferred writes with or without shortcut | 0.82 | 5.06 | 1.97 | 2.16 |
| Fenwick prefix reads | 10.14 | 10.14 | 7.68 | 2.38 |
| Deferred prefix reads | 4.59 | 9.63 | 4.52 | 2.21 |
| Deferred prefix reads with shortcut | 1.08 | 9.61 | 3.53 | 2.21 |

The replay computes logical index operations directly from the traces. Tree writes include counter appends. Prefix reads exclude building new counters. Neither count includes bitmap operations, hash probes or resizing copies. These figures are not hardware cache misses, retired instructions or cycles. The study uses compiled assembly, operation counts and controlled elapsed-time comparisons. The machine has Command Line Tools without the full Xcode Instruments installation.

### 3. Finding the old position matters

The standard implementations use the same unordered map of keys to last positions. The flat variant replaces it with linear probing and contiguous key-position pairs. It grows at two-thirds occupancy. No key is reserved. To isolate the benefit, the study applies the identical map to both comparison algorithms. The comparison with the standard map can overstate the advantage of the distance algorithm, particularly on the high-cardinality BERT trace. The flat map also needs temporary extra memory when it grows.

## Controlled comparisons

Percentage change in median elapsed time. Negative values mean less time. The last two rows compare the same map on both sides. Pre-sizing tests only the published combined kernel. The other new methods always stream. The fused, right-only and deferred variants also use a header-defined driver and a native leading-zero count to select the histogram bin. They change several pieces of code together.

| Comparison | Hot set | Uniform | Twitter | BERT |
|:--|--:|--:|--:|--:|
| Pre-size the published tree | 0.0 | -0.5 | -2.4 | -0.7 |
| Change only the general interval query | -15.8 | -46.6 | -23.0 | -12.0 |
| Use a fused 128-position tree | -21.4 | -40.5 | -28.3 | -13.4 |
| Store only right subtrees | -24.8 | -54.1 | -27.9 | -17.7 |
| Shortcut for neighboring blocks | -8.4 | -0.2 | +1.7 | -0.9 |
| Flat map for deferred + neighbor | -16.6 | -22.4 | -43.6 | -56.7 |
| Flat map for Bennett–Kruskal | -8.9 | -11.4 | -40.1 | -51.5 |
| Flat map for packed Fenwick | -8.3 | -17.4 | -39.4 | -56.0 |
| New hybrid vs Fenwick, both flat | -19.8 | +9.1 | -3.7 | +0.8 |
| New hybrid vs Bennett–Kruskal, both flat | -2.3 | -38.3 | -12.0 | -22.0 |

## Speedup relative to the published streaming combined implementation

Numbers above 1 mean faster. Ratios divide medians. A small difference is not a claim of statistical significance.

| Method | Hot set | Uniform | Twitter | BERT |
|:--|--:|--:|--:|--:|
| Published combined LDV | 1.00 | 1.00 | 1.00 | 1.00 |
| Combined LDV, length known | 1.00 | 1.00 | 1.02 | 1.01 |
| LDV with aligned scan | 1.19 | 1.87 | 1.30 | 1.14 |
| Fused ascent | 1.27 | 1.68 | 1.39 | 1.15 |
| Right subtrees only | 1.33 | 2.18 | 1.39 | 1.22 |
| Deferred updates | 1.27 | 2.49 | 1.55 | 1.32 |
| Deferred + neighbor shortcut | 1.38 | 2.50 | 1.52 | 1.33 |
| Bennett–Kruskal | 1.47 | 1.76 | 1.42 | 1.16 |
| Packed online Fenwick | 1.22 | 2.91 | 1.58 | 1.36 |
| Neighbor shortcut + flat map | 1.66 | 3.22 | 2.70 | 3.06 |
| Bennett–Kruskal + flat map | 1.62 | 1.99 | 2.38 | 2.39 |
| Packed Fenwick + flat map | 1.33 | 3.52 | 2.60 | 3.09 |

## Peak resident memory in MiB

Largest reported high-water RSS of five trials. This includes map storage. Compression and page residency cause some variation. All trials passed the sampled 2 GiB checks.

| Method | Hot set | Uniform | Twitter | BERT |
|:--|--:|--:|--:|--:|
| Published combined LDV | 51.2 | 50.2 | 49.6 | 91.6 |
| Combined LDV, length known | 37.1 | 37.1 | 48.8 | 92.5 |
| LDV with aligned scan | 51.2 | 50.2 | 49.6 | 91.6 |
| Fused ascent | 60.3 | 60.5 | 49.4 | 91.6 |
| Right subtrees only | 42.6 | 42.2 | 47.5 | 91.6 |
| Deferred updates | 42.6 | 42.2 | 47.5 | 91.6 |
| Deferred + neighbor shortcut | 42.6 | 42.2 | 47.5 | 91.6 |
| Bennett–Kruskal | 53.1 | 53.1 | 50.8 | 93.0 |
| Packed online Fenwick | 35.2 | 34.3 | 48.0 | 91.7 |
| Neighbor shortcut + flat map | 42.6 | 42.7 | 53.6 | 101.5 |
| Bennett–Kruskal + flat map | 53.5 | 53.5 | 59.5 | 103.0 |
| Packed Fenwick + flat map | 34.6 | 34.7 | 53.6 | 101.6 |

## Timing range in seconds

Minimum through maximum of the five trials. These ranges give a sense of variability on this machine.

| Method | Hot set | Uniform | Twitter | BERT |
|:--|--:|--:|--:|--:|
| Published combined LDV | 2.033–2.076 | 7.750–8.297 | 0.732–0.779 | 0.366–0.425 |
| Combined LDV, length known | 2.033–2.149 | 7.784–8.421 | 0.727–0.760 | 0.368–0.391 |
| LDV with aligned scan | 1.705–1.780 | 4.245–4.384 | 0.579–0.640 | 0.328–0.353 |
| Fused ascent | 1.600–1.757 | 4.773–5.012 | 0.524–0.570 | 0.327–0.345 |
| Right subtrees only | 1.524–1.606 | 3.689–3.727 | 0.500–0.603 | 0.307–0.320 |
| Deferred updates | 1.593–1.640 | 3.210–3.261 | 0.484–0.598 | 0.280–0.301 |
| Deferred + neighbor shortcut | 1.466–1.511 | 3.206–4.044 | 0.476–0.534 | 0.286–0.300 |
| Bennett–Kruskal | 1.370–1.398 | 4.563–4.788 | 0.515–0.557 | 0.317–0.340 |
| Packed online Fenwick | 1.640–1.716 | 2.775–3.110 | 0.468–0.517 | 0.272–0.319 |
| Neighbor shortcut + flat map | 1.205–1.290 | 2.496–2.632 | 0.260–0.293 | 0.122–0.138 |
| Bennett–Kruskal + flat map | 1.256–1.357 | 4.039–4.153 | 0.310–0.333 | 0.156–0.176 |
| Packed Fenwick + flat map | 1.533–1.559 | 2.259–2.350 | 0.278–0.298 | 0.123–0.129 |

## Reproducibility and scope

* Apple M3, 8 GiB RAM, four performance and four efficiency cores, macOS arm64, Apple Clang 21, C++14 and -O3. Each method ran as one single-threaded process. The runner waited until it exited before starting another. All compilation, work counting and tests ran outside the timed suite. Each process requested and verified user-initiated QoS. macOS chose core placement, so P-core residency was uncontrolled.
* The runner set MallocLargeCache=0, checked memory pressure before each trial and sampled peak RSS and footprint with a 2 GiB stop threshold. These are process checks. They do not cap other applications or prevent a sudden allocation between checks.
* 12 methods × 4 traces × 5 trials = 240 timings. Method order was shuffled with seed 42 within each trace. Timing includes construction, binary reads, analysis, histogram accumulation and checksum. Startup, trace generation, destruction and CSV output are excluded. All methods read the same regular files on stdin. Only the two Bennett–Kruskal controls and pre-sized combined used the file length. Separate tests verified flush-before-EOF on actual pipes. The scan and flat modes also matched the uniform histogram on a real 100-million-reference pipe.
* All 240 trials matched the published reference run on all 32 bins, cold and total counts and the rolling per-position checksum. The checksum is a regression test. Exhaustive small traces and randomized growth cases were also checked directly against a linear LRU oracle. AddressSanitizer and UndefinedBehaviorSanitizer were run separately.
* Both synthetic traces have 65,536 distinct keys. The hot set draws about 95% of references from 64 keys. Uniform draws across the full range. The ten million [Twitter cluster 52](https://github.com/twitter/cache-trace) requests use object IDs from Yang, Yue and Vinayak, OSDI 2020 (CC BY). The first three million virtual addresses in the [CXL-flash BERT trace](https://zenodo.org/records/7916219) come from Shao-Peng Yang, Minjae Kim, Sanghyun Nam and Juhyung Park (CC BY 4.0). All inputs matched the earlier SHA-256 values.
* In the source archive, see bench/FOCUS.md for commands, the index model and implementation notes. The local Bennett–Kruskal comparator is a packed implementation of the [1975 method](https://doi.org/10.1147/rd.194.0353). The packed Fenwick comparator is the repository's implementation.
