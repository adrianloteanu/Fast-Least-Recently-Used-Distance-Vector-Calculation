# Does a locality advantage survive matched implementations?

**The strongest result is a controlled comparison of exact streaming methods.** The evidence supports a short systems paper or a technical report with a reproducible software release. It does not support a claim that LDV is a new, generally faster algorithm. The wider Fenwick control developed here deserves further study, though its novelty remains unestablished.

Across both builds, Fenwick256 finished ahead of LDV in all 132 paired runs where both were present. That includes 42 default synthetic pairs, 18 synthetic pairs with link-time optimization, and 36 application pairs in each build. These are repeated measurements on one machine. The most efficient implementation still varies by trace. For example, BK64 led on Bwaves in the default build, and Fenwick64 led on BERT in both.

A possible title is *When Does Locality Help? A Controlled Study of Exact Streaming Reuse Distance on Apple Silicon*.

## Decision evidence

1. **The original advantage is reproducible.** Against the initial 64-position Fenwick implementation, LDV wins every pair through 512 hot keys and splits the six trials at 1,024. Fenwick wins every pair at the two largest widths.
2. **The advantage transfers.** A 256-position Fenwick implementation using the same SIMD counting routine and fast paths for close references beats LDV in all 42 expanded synthetic pairs. On Hot 64, time falls from 1.163 s for LDV to 0.961 s for Fenwick256 at comparable peak memory. This is an implementation result. The data cannot partition the gain between width, query shortcuts and compiler choices.
3. **New applications contradict a blanket high-locality claim.** On four previously unused application prefixes with median distances from one to four, LDV never has the shortest median. Neither the original crossover nor a single percentile predicts the best kernel for a new program.
4. **A useful contribution remains.** The release includes a reproducible benchmark, streaming exact implementations that preserve all keys during compaction, and an explanation of the overlap between LDV and the Bennett–Kruskal traversal. The paper should report how the ranking changes when optimizations transfer across implementations. The strongest remaining research question is whether this finding generalizes across architectures and program phases.

## Original comparison

Each entry is the median elapsed time in seconds over six trials. Bold shows the shortest median in each row, without implying statistical significance. Wins use paired times from the same input and round. Medians of reuse distance (RD) exclude first touches. For synthetic workloads the displayed RD is the median of the three seed medians.

| Hot keys | Median RD | LDV | BK64 | Fenwick64 | LDV wins vs Fenwick64 |
|:--|--:|--:|--:|--:|--:|
| 64 | 36 | **1.1477** | 1.3325 | 1.3542 | 6/6 |
| 128 | 72 | **1.2953** | 1.5906 | 1.5690 | 6/6 |
| 256 | 144 | **1.5121** | 1.8630 | 1.6471 | 6/6 |
| 512 | 289 | **1.6790** | 2.0836 | 1.7489 | 6/6 |
| 1,024 | 577 | 1.8341 | 2.3390 | **1.8314** | 3/6 |
| 2,048 | 1,152 | 2.1138 | 2.6999 | **1.9894** | 0/6 |
| 4,096 | 2,296 | 2.3221 | 3.0097 | **2.0671** | 0/6 |

The crossover against the 64-bit Fenwick control occurs around 1,024 hot keys. Its median and LDV's differ by less than 0.2% there. The median RD is about 577 distinct intervening keys. This is a property of this 95% hot-set generator and these implementations. A reuse distance of 577 by itself does not predict which method will win.

## What happens when the controls get wider leaves?

The two additional implementations share LDV's 256-bit NEON population count and short-gap handling. BK256 uses exactly LDV's data layout, initialization, histogram, compaction and paired updates, accumulating right-sibling counts while ascending. Fenwick256 uses completed 256-position blocks and handles same-block and adjacent-block queries directly. These are custom controls. Neither implements a separate published package. The change to Fenwick is a combination of optimizations, so it cannot identify the effect of width alone.

| Hot keys | Median RD | LDV | BK64 | Fenwick64 | BK256 | Fenwick256 | LDV wins vs Fenwick256 |
|:--|--:|--:|--:|--:|--:|--:|--:|
| 64 | 36 | 1.1631 | 1.3234 | 1.3535 | 1.1985 | **0.9610** | 0/6 |
| 128 | 72 | 1.2825 | 1.5833 | 1.5369 | 1.3481 | **1.1516** | 0/6 |
| 256 | 144 | 1.4848 | 1.8293 | 1.6436 | 1.4742 | **1.3695** | 0/6 |
| 512 | 289 | 1.6499 | 2.0784 | 1.7417 | 1.7145 | **1.5298** | 0/6 |
| 1,024 | 577 | 1.8233 | 2.3368 | 1.8402 | 1.9499 | **1.6901** | 0/6 |
| 2,048 | 1,152 | 2.0964 | 2.7078 | 1.9721 | 2.2712 | **1.8930** | 0/6 |
| 4,096 | 2,296 | 2.3109 | 3.0220 | **2.0492** | 2.6108 | 2.0679 | 0/6 |

LDV won 0 of 42 paired comparisons against Fenwick256. LDV had the shortest median at 0 of seven widths in this expanded comparison.

## Application inputs

The first four rows were new for this study. They are 10 million data-line references each, extracted from the public [SPEC CPU 2017 ChampSim Traces](https://doi.org/10.5281/zenodo.10960004) by Dimitrios Chasapis, CC BY 4.0. They use the first selected trace per program in lexicographic filename order. We process source slots before destinations, skip zeros, and take the starting 64-byte line of every data operand. They are sampled instruction streams, not complete program executions. The previously studied [Twitter cluster 52](https://github.com/twitter/cache-trace) prefix uses 10 million object IDs. The [CXL-flash BERT](https://zenodo.org/records/7916219) prefix uses 3 million virtual addresses. Input lengths and key meanings differ. Compare within each row.

| Input | Median RD | LDV | BK64 | Fenwick64 | BK256 | Fenwick256 | LDV wins vs Fenwick256 |
|:--|--:|--:|--:|--:|--:|--:|--:|
| Perlbench | 4 | 0.0831 | 0.0702 | 0.0839 | 0.0820 | **0.0681** | 0/6 |
| Bwaves | 1 | 0.0847 | **0.0655** | 0.0814 | 0.0849 | 0.0697 | 0/6 |
| MCF | 4 | 0.1250 | 0.1236 | 0.1259 | 0.1337 | **0.1091** | 0/6 |
| XZ | 2 | 0.1148 | 0.1014 | 0.1116 | 0.1157 | **0.1010** | 0/6 |
| Twitter | 104 | 0.2885 | 0.3281 | 0.2900 | 0.3183 | **0.2525** | 0/6 |
| BERT | 260,045 | 0.1683 | 0.1706 | **0.1267** | 0.1807 | 0.1272 | 0/6 |

LDV had the shortest median on 0 of six application inputs. In particular, the four SPEC traces all have median RD at most four. The median hides important differences. Perlbench and MCF both have median RD four, but their 95th percentiles are 36 and 10,005.

## Compiler sensitivity

The default build uses separate translation units. Fenwick is defined in a header and LDV's transaction logic in a separate source file. The compiler can have different inlining opportunities. We repeated all applications and three synthetic widths with link-time optimization (LTO). The comparison tests sensitivity to the whole build, including code layout. It cannot isolate the cost of a call.

| Hot keys | Median RD | LDV | BK64 | Fenwick64 | BK256 | Fenwick256 | LDV wins vs Fenwick256 |
|:--|--:|--:|--:|--:|--:|--:|--:|
| 64 | 36 | 1.0747 | 1.2828 | 1.3630 | 1.0950 | **0.9222** | 0/6 |
| 512 | 289 | 1.5959 | 2.0370 | 1.7314 | 1.6593 | **1.5209** | 0/6 |
| 4,096 | 2,296 | 2.2521 | 2.9170 | **2.0193** | 2.5012 | 2.0803 | 0/6 |

| Input | Median RD | LDV | BK64 | Fenwick64 | BK256 | Fenwick256 | LDV wins vs Fenwick256 |
|:--|--:|--:|--:|--:|--:|--:|--:|
| Perlbench | 4 | 0.0760 | 0.0656 | 0.0822 | 0.0744 | **0.0581** | 0/6 |
| Bwaves | 1 | 0.0773 | 0.0636 | 0.0815 | 0.0764 | **0.0594** | 0/6 |
| MCF | 4 | 0.1187 | 0.1209 | 0.1270 | 0.1256 | **0.1028** | 0/6 |
| XZ | 2 | 0.1071 | 0.0992 | 0.1120 | 0.1059 | **0.0905** | 0/6 |
| Twitter | 104 | 0.2890 | 0.3247 | 0.2828 | 0.2955 | **0.2509** | 0/6 |
| BERT | 260,045 | 0.1661 | 0.1676 | **0.1227** | 0.1677 | 0.1246 | 0/6 |

In that build LDV had the shortest median on 0 of three synthetic workloads and 0 of six application inputs. Results are descriptive. Six repeats on a machine are not six independent programs.

## Why proximity helps and what the scan changes

A position in the timeline represents one reference. A set bit denotes the last occurrence of one key. For a repeat, the live suffix starting at its earlier position counts that key once plus all intervening distinct keys. Subtract one to obtain zero-based RD. An order-preserving relabel of set bits leaves every live suffix rank unchanged, which is why the implementation can preserve dormant keys and produce exact distances on an open stream.

For nontrivial queries, write a and b for the old and current leaf indices. LDV starts at leaf a + 1 and advances by the lowest set bit of each current index until it passes b. At index j this covers a subtree of width lowbit(j), beginning at j. This is exactly the next right sibling encountered on an ascent from a. Once a and b share an ancestor there is no remaining live suffix. The final subtree can extend beyond b because future positions are zero. For adjacent leaves LDV reads just the current leaf while the BK sibling may include empty future leaves. Both read one count. For gaps up to three, both controls bypass the tree query. Both still update the two paths to their common ancestor.

This explains why a separate suffix scan can change instruction scheduling and branching while reading the same number of logical tree counters as the fused 256-bit ascent. An independent replay gave equal read counts on all 13 diagnostic inputs. The coverage test checks every ordered old/current leaf pair up to 1,024 leaves in power-of-two trees. These are logical counts rather than processor performance counters.

| Workload | Repeats within the same leaf | LDV and BK256 reads per access | Paired writes per access |
|:--|--:|--:|--:|
| Hot 64 | 70.60% | 0.552 | 2.008 |
| Hot 128 | 52.47% | 0.765 | 2.857 |
| Hot 256 | 33.64% | 1.071 | 4.081 |
| Hot 512 | 19.35% | 1.449 | 5.587 |
| Hot 1,024 | 10.43% | 1.870 | 7.265 |
| Hot 2,048 | 5.42% | 2.316 | 9.032 |
| Hot 4,096 | 2.77% | 2.771 | 10.832 |
| Perlbench | 86.06% | 0.149 | 0.569 |
| Bwaves | 93.17% | 0.079 | 0.398 |
| MCF | 81.33% | 0.588 | 2.704 |
| XZ | 85.41% | 0.278 | 1.118 |
| BERT | 0.02% | 1.986 | 16.020 |
| Twitter | 44.33% | 1.676 | 7.789 |

Synthetic diagnostics use seed 42. The replay includes cold-reference counter writes. It excludes the map, bitmap operations and rebuild work. When old and new positions fall in one leaf, neither tree path needs adjustment. RD counts distinct keys. Leaf membership depends on the number of timeline positions, alignment and compaction. They need not move together. In Fenwick, the current block is absent from the prefix tree until complete. A move can skip the new-position path altogether.

## Space and streaming

Starting with 4,096 positions, a full timeline of capacity C doubles only if the distinct key count D exceeds C/8. Thus the new capacity 2C is smaller than 16D. When repacking, the next full boundary is at least 7C/8 accesses away. After a growth there are C free positions. For a fresh stream this bounds capacity by max(4,096, 16D) and amortizes the linear maintenance work over subsequent accesses. An individual rebuild can still take linear time. The index grows with distinct keys. Nothing guarantees fixed memory for an unlimited number of distinct addresses.

The largest high-water process RSS in the timed runs was 101.61 MiB. Each entry below is maximum process RSS in MiB in the expanded default build.

| Input | LDV | BK64 | Fenwick64 | BK256 | Fenwick256 |
|:--|--:|--:|--:|--:|--:|
| Hot 64 | 5.56 | 5.58 | 5.55 | 5.56 | 5.53 |
| Hot 512 | 5.56 | 5.58 | 5.55 | 5.56 | 5.53 |
| Hot 4096 | 5.56 | 5.58 | 5.55 | 5.56 | 5.53 |
| Perlbench | 1.59 | 1.58 | 1.58 | 1.59 | 1.58 |
| Bwaves | 5.56 | 5.56 | 5.55 | 5.56 | 5.53 |
| MCF | 17.59 | 17.59 | 17.58 | 17.59 | 17.56 |
| XZ | 5.56 | 5.58 | 5.55 | 5.56 | 5.53 |
| Twitter | 53.66 | 55.69 | 53.64 | 53.66 | 53.62 |
| BERT | 101.59 | 101.61 | 101.58 | 101.59 | 101.56 |

## Study design and limits

All five implementations return the exact result immediately in the same unknown-length streaming interface. They use the same flat position map, initial capacity, occupancy rule, histogram, rolling checksum and buffered binary input. We timed setup, input reads, analysis, histogram and checksum, excluding process startup, destruction and text output. These measurements include input overhead. They are end-to-end times for this processing loop, not isolated CPU cycles.

* The original stage used the previous benchmark binary (547fb06). The expanded build extracts the NEON helper for shared use and adds BK256 and Fenwick256. The default flags were Apple Clang 21, C++14 and -O3. A separate sensitivity run used -flto. Build-to-build differences can reflect code generation and system state. All comparative claims here use methods measured within one build.
* Synthetic inputs use MT19937-64 seeds 42, 123 and 987. Each contains 100 million keys and 65,536 distinct keys. About 95% of draws select from the hot subset and the rest use the entire population. The same random draws are used across widths. The two runs per seed reverse method order. Each application trace uses six repetitions across three reversed pairs. Trace order is shuffled within rounds. Synthetic seeds are independent realizations of one model. Repetitions of a trace measure timing variation, not generalization to other programs.
* All 786 timed trials ran one at a time on an 8 GiB Apple M3 under macOS, with user-initiated QoS, no hard core pinning, and idle sleep inhibited. The runner required a 30% headroom reading before launching each process. The guard sampled process RSS and physical footprint with a 2 GiB stop threshold. This guards the benchmark, without enforcing a system-wide cap. No slow trials were deleted. Inputs were larger in aggregate than RAM. File-cache state and other system activity may affect results.
* Within each trace, reference counts, distinct counts, all 32 bins and the rolling ordered checksum agreed. The checksum is a consistency check, not a mathematical guarantee. Small-input validation compares the actual sequence with a linear LRU oracle. Separate profiling passes supply the exact finite-distance percentiles. Timing does not include those passes.
* The [summary](summary.csv) includes ranges, peak process RSS, paired wins and median paired throughput differences. The latter are 100 times the median of competitor time divided by LDV time, minus 100. Positive percentages favor LDV. Input identities and extraction choices appear in [inputs.sha256](inputs.sha256) and the [reproduction guide](../../README.md). There is one sampled region per new program, one architecture and one threshold. The study does not establish a general ranking or worst-case latency. The earlier [threshold study](../LDV-sweep-study.md) reports individual rebuilds and the retained timing outlier.

## Prior work and publication judgment

* [Bennett and Kruskal, LRU Stack Processing (1975)](https://doi.org/10.1147/rd.194.0353) established the active-position tree approach. [Thompson, section 4.3.3](https://www2.eecs.berkeley.edu/Pubs/TechRpts/1987/Archive/CSD-87-374.pdf#page=48) describes stopping the paired update at the common ancestor.
* [Olken (1981), PDF page 18](https://digital.library.unt.edu/ark:/67531/metadc1114401/m2/1/high_res_d/6051879.pdf#page=18) describes periodically packing the bitmap and rebuilding the tree for a bounded cache. These experiments preserve every live key, even if the key disappears across many compactions. Periodic packing itself has precedent.
* [Pibiri and Kanda, Rank/Select Queries over Mutable Bitmaps](https://pages.di.unipi.it/pibiri/papers/MutableBitmaps20.pdf) examine SIMD rank within 256- and 512-bit blocks. The problem is more general than an append-only reuse stream. Leaf width and vectorized rank alone are weak novelty claims.
* [Bender and colleagues, Increment–and–Freeze (2023)](https://people.csail.mit.edu/bradley/papers/BenderDeKu23.pdf) offer an important exact LRU hit-rate curve comparison. The earlier aggregate-only adapter does not meet this experiment's immediate, per-reference output contract. It was excluded from the matched timed arms. A separate offline comparison would be appropriate for a claim about aggregate curve construction.

This is a targeted literature review. It cannot establish priority for every implementation detail. A credible short paper would frame the question as how much of the measured gain transfers to another exact streaming data structure. Include the losing cases, disclose the controls as local implementations, and distinguish hot-set width from actual reuse distance and index displacement. The most useful independent replication would use disjoint program windows and a second architecture with a native vectorized kernel. A second implementation of the rank structures or a review by their authors would further strengthen the controls.

## Data

[Original three-way runs](base.csv) · [Expanded synthetic runs](wide.csv) · [Applications](apps.csv) · [Synthetic LTO](wide-lto.csv) · [Application LTO](apps-lto.csv) · [Profiles](profiles.csv) · [Diagnostic counts](work.csv) · [Summary](summary.csv)

### Timing variability

In the expanded default build one Hot 64 LDV trial took 1.800161 seconds. The other five took 1.124851–1.183411 seconds. The slow trial is retained. Even the five other paired comparisons favor Fenwick256. One Hot 1,024 LDV trial took 2.144269 seconds. See the complete ranges in the summary. These observations motivate using medians and avoiding strong conclusions from small differences.
