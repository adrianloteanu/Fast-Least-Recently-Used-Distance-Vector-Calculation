# Compaction thresholds and temporal locality

**LDV led on Hot 64. Packed Fenwick led when the hot set grew to 4,096 keys.** These two inputs have the same length, 65,536 distinct keys, random seed and probability of drawing from the hot set. Only its width changes. The median finite reuse distance increased from 36 to 2,296. This experiment brackets a change in the ranking for this workload family. It does not establish a general crossover distance.

**For LDV on Hot 64, choose 12.5% if memory matters.** The median was 1.126 s and peak RSS 5.52 MiB, compared with 1.080 s and 35.59 MiB without compaction. The 25% default took 1.199 s and 5.50 MiB. All three algorithms ran faster at 12.5% than at 25% in all five rounds on both hot-set inputs. The 12.5% policy reduced LDV rebuilds on Hot 64 from 525 to 225 and their separately measured total duration from 149 to 65 ms. No-compaction LDV still won on throughput.

**The result depends on the trace.** On uniform, Fenwick with 12.5% took 2.066 s versus 2.286 s with compaction off. On Twitter, LDV and Fenwick times were close and their ranges overlapped. The larger Twitter thresholds increased rebuild counts with little peak RAM benefit. BERT triggered no rebuilds at 12.5%, 25% or 50%, and only one at 75%. Its map held over two million keys. A larger threshold can reduce timeline capacity without appreciably changing process peak memory. The CLI default remains 25% for compatibility.

## What high locality means

Here locality means temporal reuse of the exact input key. In A B B C A, the second A has reuse distance 2 because only B and C intervened. It has a reference index gap of 4. Adjacent addresses need not be related. A short reuse distance is relative to a cache size. In an initially empty fully associative LRU cache holding K equal-sized keys, a repeat hits if its zero-based distance is less than K.

The following percentiles use nearest ranks among finite reuses only. Cold percentages use all references. “Below 256” is the share of repeats with distance 0–255. These statistics come from an exact per-distance count array in an untimed replay, independent of the logarithmic bins. A first touch has no finite distance.

| Trace | Refs | Keys | Cold | Below 256 | P50 | P90 | P95 | P99 | Max |
|:--|--:|--:|--:|--:|--:|--:|--:|--:|--:|
| Hot 64 | 100M | 65,536 | 0.07% | 95.08% | 36 | 70 | 90 | 51,979 | 65,535 |
| Hot 4,096 | 100M | 65,536 | 0.07% | 5.67% | 2,296 | 4,438 | 5,146 | 51,999 | 65,535 |
| Uniform | 100M | 65,536 | 0.07% | 0.39% | 32,753 | 58,971 | 62,253 | 64,879 | 65,535 |
| Twitter | 10M | 897,664 | 8.98% | 58.48% | 104 | 26,286 | 90,862 | 338,546 | 895,474 |
| BERT | 3M | 2,014,941 | 67.16% | 0.04% | 260,045 | 555,072 | 1,160,898 | 1,742,298 | 1,996,733 |
| Loop 65K | 100M | 65,536 | 0.07% | 0.00% | 65,535 | 65,535 | 65,535 | 65,535 | 65,535 |
| Loop 1M+ | 100M | 1,048,577 | 1.05% | 0.00% | 1,048,576 | 1,048,576 | 1,048,576 | 1,048,576 | 1,048,576 |

The 95% selection probability is a property of the generator. It does not guarantee that 95% of reuse distances are below 64. On Hot 64, 84.30% of repeats had distance below 64, while the 99th percentile was 51,979. Twitter also combines a small median with a long tail. BERT has many first touches and over a million distinct intervening keys at the 95th percentile of its repeats.

Loop 65K and Uniform use the same key population. Despite a longer median distance on Loop 65K, all three algorithms finished that loop faster than the uniform sequence. The order of map lookups, access regularity and distance distribution can all matter. The loops are synthetic controls. Moving from Loop 65K to Loop 1M+ changes both the number of distinct keys and the reuse distance.

## Median elapsed seconds

Five trials per cell. Bold marks the shortest median within each row. Small differences should be read alongside the ranges and within-round changes in the [summary](LDV-sweep-summary.csv).

| Trace | Index | Off | 12.5% | 25% | 50% | 75% |
|:--|--:|--:|--:|--:|--:|--:|
| Hot 64 | LDV | **1.0795** | 1.1264 | 1.1987 | 1.4776 | 1.4902 |
| Hot 64 | BK | **1.3148** | 1.3162 | 1.3947 | 1.6737 | 1.6892 |
| Hot 64 | Fenwick | 1.4827 | **1.3367** | 1.4005 | 1.6859 | 1.6854 |
| Hot 4,096 | LDV | **2.2942** | 2.3097 | 2.3650 | 2.6327 | 2.6509 |
| Hot 4,096 | BK | 3.0411 | **2.9762** | 3.0377 | 3.2856 | 3.3423 |
| Hot 4,096 | Fenwick | 2.1496 | **1.9983** | 2.0745 | 2.3087 | 2.3286 |
| Uniform | LDV | 2.6385 | **2.6348** | 2.7132 | 2.9774 | 2.9788 |
| Uniform | BK | 4.0763 | 4.0742 | **4.0404** | 4.1818 | 4.2114 |
| Uniform | Fenwick | 2.2862 | **2.0665** | 2.0875 | 2.2692 | 2.2841 |
| Twitter | LDV | **0.2615** | 0.2700 | 0.2697 | 0.2886 | 0.3572 |
| Twitter | BK | **0.3020** | 0.3120 | 0.3122 | 0.3322 | 0.3865 |
| Twitter | Fenwick | 0.2643 | **0.2637** | 0.2732 | 0.2951 | 0.3449 |
| BERT | LDV | 0.1574 | **0.1550** | 0.1554 | 0.1682 | 0.1621 |
| BERT | BK | 0.1590 | 0.1596 | **0.1578** | 0.1590 | 0.1643 |
| BERT | Fenwick | **0.1155** | 0.1164 | 0.1180 | 0.1213 | 0.1179 |
| Loop 65K | LDV | 1.4387 | **1.4175** | 1.4744 | 1.5719 | 1.5563 |
| Loop 65K | BK | 1.3266 | **1.3175** | 1.3380 | 1.4229 | 1.4392 |
| Loop 65K | Fenwick | 1.0803 | **0.9578** | 0.9642 | 1.0521 | 1.0703 |
| Loop 1M+ | LDV | 5.5477 | 5.4103 | **5.3566** | 5.6290 | 5.4461 |
| Loop 1M+ | BK | **4.4857** | 4.5397 | 4.5260 | 4.6514 | 4.7362 |
| Loop 1M+ | Fenwick | 4.0090 | **3.7808** | 3.7989 | 3.8399 | 3.9350 |

## Maximum peak RSS in MiB

| Trace | Index | Off | 12.5% | 25% | 50% | 75% |
|:--|--:|--:|--:|--:|--:|--:|
| Hot 64 | LDV | 35.59 | 5.52 | 5.50 | 5.47 | 5.47 |
| Hot 64 | BK | 72.67 | 5.52 | 5.52 | 5.53 | 5.52 |
| Hot 64 | Fenwick | 34.64 | 5.53 | 5.53 | 5.48 | 5.48 |
| Hot 4,096 | LDV | 35.58 | 5.53 | 5.50 | 5.47 | 5.47 |
| Hot 4,096 | BK | 74.39 | 5.52 | 5.52 | 5.52 | 5.52 |
| Hot 4,096 | Fenwick | 34.59 | 5.53 | 5.53 | 5.48 | 5.47 |
| Uniform | LDV | 35.64 | 5.59 | 5.50 | 5.47 | 5.47 |
| Uniform | BK | 74.69 | 5.61 | 5.58 | 5.53 | 5.53 |
| Uniform | Fenwick | 34.70 | 5.59 | 5.53 | 5.48 | 5.48 |
| Twitter | LDV | 53.61 | 53.62 | 53.61 | 53.56 | 53.56 |
| Twitter | BK | 55.66 | 55.62 | 53.61 | 53.61 | 53.59 |
| Twitter | Fenwick | 53.61 | 53.62 | 53.62 | 53.56 | 53.56 |
| BERT | LDV | 101.56 | 101.53 | 101.55 | 101.53 | 101.56 |
| BERT | BK | 101.58 | 101.55 | 101.55 | 101.59 | 101.55 |
| BERT | Fenwick | 101.59 | 101.56 | 101.56 | 101.56 | 101.56 |
| Loop 65K | LDV | 35.66 | 5.58 | 5.50 | 5.47 | 5.47 |
| Loop 65K | BK | 74.64 | 5.62 | 5.58 | 5.53 | 5.53 |
| Loop 65K | Fenwick | 34.66 | 5.59 | 5.53 | 5.48 | 5.48 |
| Loop 1M+ | LDV | 65.58 | 53.55 | 53.55 | 53.53 | 53.55 |
| Loop 1M+ | BK | 105.61 | 53.58 | 53.55 | 53.55 | 53.55 |
| Loop 1M+ | Fenwick | 65.59 | 53.56 | 53.56 | 53.56 | 53.56 |

## Number of repacks per algorithm

| Trace | Off | 12.5% | 25% | 50% | 75% |
|:--|--:|--:|--:|--:|--:|
| Hot 64 | 0 | 225 | 525 | 1,555 | 1,632 |
| Hot 4,096 | 0 | 220 | 514 | 1,536 | 1,600 |
| Uniform | 0 | 217 | 508 | 1,524 | 1,526 |
| Twitter | 0 | 1 | 6 | 21 | 52 |
| BERT | 0 | 0 | 0 | 0 | 1 |
| Loop 65K | 0 | 217 | 508 | 1,524 | 1,524 |
| Loop 1M+ | 0 | 6 | 13 | 31 | 94 |

## Final capacity in timestamp slots per algorithm

| Trace | Off | 12.5% | 25% | 50% | 75% |
|:--|--:|--:|--:|--:|--:|
| Hot 64 | 134,217,728 | 524,288 | 262,144 | 131,072 | 131,072 |
| Hot 4,096 | 134,217,728 | 524,288 | 262,144 | 131,072 | 131,072 |
| Uniform | 134,217,728 | 524,288 | 262,144 | 131,072 | 131,072 |
| Twitter | 16,777,216 | 8,388,608 | 4,194,304 | 2,097,152 | 2,097,152 |
| BERT | 4,194,304 | 4,194,304 | 4,194,304 | 4,194,304 | 4,194,304 |
| Loop 65K | 134,217,728 | 524,288 | 262,144 | 131,072 | 131,072 |
| Loop 1M+ | 134,217,728 | 16,777,216 | 8,388,608 | 4,194,304 | 2,097,152 |

At capacity, each implementation repacks when the live fraction is at or below its threshold, otherwise it doubles. The decision uses the population immediately before the next reference. The threshold affects the size and frequency of rebuilds, never the returned distance. All three algorithms reached identical maintenance decisions for each trace and threshold. Power-of-two growth can give two settings identical schedules. For example, Loop 65K at 50% and 75% fills 131,072 slots with 65,536 live keys and compacts on both settings.

## Median within-round time change versus compaction off (%)

The following values are the median of five percentage changes, each computed using the same algorithm, trace and round. Negative values mean less time. They can differ from a ratio of the two medians. This is useful on Loop 1M+, where times shifted appreciably between rounds across all algorithms. All trials were retained.

| Trace | Index | Off | 12.5% | 25% | 50% | 75% |
|:--|--:|--:|--:|--:|--:|--:|
| Hot 64 | LDV | 0.0 | +4.3 | +11.1 | +37.4 | +38.3 |
| Hot 64 | BK | 0.0 | +0.1 | +6.0 | +27.3 | +28.5 |
| Hot 64 | Fenwick | 0.0 | -10.1 | -5.6 | +12.9 | +13.7 |
| Hot 4,096 | LDV | 0.0 | +1.1 | +4.0 | +15.8 | +16.0 |
| Hot 4,096 | BK | 0.0 | -2.4 | -0.1 | +8.2 | +8.6 |
| Hot 4,096 | Fenwick | 0.0 | -7.0 | -4.3 | +7.2 | +8.0 |
| Uniform | LDV | 0.0 | +2.4 | +3.7 | +11.9 | +12.9 |
| Uniform | BK | 0.0 | -0.7 | -1.3 | +2.5 | +3.0 |
| Uniform | Fenwick | 0.0 | -9.5 | -8.7 | 0.0 | -0.1 |
| Twitter | LDV | 0.0 | +0.1 | +2.1 | +10.9 | +30.8 |
| Twitter | BK | 0.0 | +0.5 | +2.0 | +9.6 | +27.4 |
| Twitter | Fenwick | 0.0 | -0.4 | +1.8 | +10.1 | +30.5 |
| BERT | LDV | 0.0 | -0.1 | +0.2 | +3.2 | +3.0 |
| BERT | BK | 0.0 | +1.9 | +1.5 | +1.1 | +6.1 |
| BERT | Fenwick | 0.0 | +0.3 | 0.0 | +0.5 | +2.1 |
| Loop 65K | LDV | 0.0 | 0.0 | +1.5 | +7.5 | +7.8 |
| Loop 65K | BK | 0.0 | -0.5 | +0.9 | +7.4 | +7.5 |
| Loop 65K | Fenwick | 0.0 | -11.3 | -9.8 | -1.6 | -0.8 |
| Loop 1M+ | LDV | 0.0 | -0.8 | -1.4 | -2.5 | +0.4 |
| Loop 1M+ | BK | 0.0 | +1.6 | +0.8 | +0.5 | +5.4 |
| Loop 1M+ | Fenwick | 0.0 | -5.4 | -6.4 | -3.9 | -3.9 |

## Timing and validation

* Apple M3 with 8 GiB RAM, macOS arm64, Apple Clang 21, C++14 and -O3. Every method streamed without a length hint from 4,096 initial positions using the same flat map. LDV used a 256-position NEON aligned scan, BK a packed growing Bennett–Kruskal tree and Fenwick a packed online tree over completed words.
* 15 methods × 7 traces × 5 repetitions = 525 serialized trials in fresh single-threaded processes. The runner shuffled methods within each trace and round using seed 42. Elapsed time includes construction, input reads, analysis, bins and the rolling checksum. Startup, destruction and output formatting were excluded. No other study work ran during timing. Idle sleep was inhibited and user-initiated QoS verified. macOS chose the cores.
* The guard required at least 30% on the macOS memory pressure indicator, disabled large-allocation caching and checked RSS and physical footprint against a 2 GiB stop threshold. The highest observed process peak was 105.61 MiB. Sampling cannot enforce a system-wide cap.
* All trial totals, first-touch counts, bins and ordered digests agreed within each trace. The four archived profiles also matched the previous study. Another 105 diagnostic replays measured 47,670 growth and repack boundaries, checking each digest and the full schedule across algorithms. The previous off and 25% schedules were reproduced. Twelve full CLI pipe replays covered both threshold extremes for each algorithm on Hot 64 and Loop 1M+.
* One Fenwick event at 75% on Hot 64 took 527.266 ms at reference 38,215,410. The original is retained in the event CSV and summary. Three [separate replays](LDV-sweep-recheck.csv) gave 0.293, 0.287 and 0.290 ms at that reference and no compaction longer than 0.494 ms. The cause of the original delay is unresolved. No throughput measurement was replaced. Event times include the ordinary transaction and cannot establish worst-case latency.
* Hot 64, Hot 4,096 and Uniform use MT19937-64 seed 42. The first two take roughly 95% of draws from the designated hot set and the rest from the full 65,536-key range. The loops visit 65,536 or 1,048,577 keys in ascending order. The [Twitter cluster 52](https://github.com/twitter/cache-trace) sample uses object IDs from Yang, Yue and Vinayak, OSDI 2020 (CC BY). The [CXL-flash BERT](https://zenodo.org/records/7916219) prefix uses virtual addresses from Shao-Peng Yang, Minjae Kim, Sanghyun Nam and Juhyung Park (CC BY 4.0). The benchmark guide records input hashes and commands.

[Locality profiles](LDV-sweep-locality.csv) · [Summary and ranges](LDV-sweep-summary.csv) · [Trials](LDV-sweep-runs.csv) · [Boundary events](LDV-sweep-events.csv) · [Reproduction](../README.md)
