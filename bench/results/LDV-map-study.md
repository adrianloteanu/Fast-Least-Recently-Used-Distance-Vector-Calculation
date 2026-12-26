# Exact reuse distance with a flat last-position map

**The flat map reduced the 256-position LDV scan's median elapsed time by 15–48%.** It finished ahead of the same scan with the standard map in all 20 paired comparisons. The two public traces showed the largest gains and also needed more memory, roughly 8 MiB extra on Twitter and 10 MiB on BERT.

**The strongest result is the hot set.** The new `neon256-flat` processed 100 million accesses in 1.081 seconds, about 92.5 million references per second. It used 14.5% less time than packed Bennett–Kruskal and 28.8% less than packed online Fenwick with the same map. On uniform and BERT, packed online Fenwick led by clear margins. LDV took 16.4% and 39.2% longer respectively.

**Twitter was close.** The new scan had the lowest median by about 0.1% against the adjacent hybrid, but finished ahead of it in only two of five paired trials. Its timing range also overlapped packed online Fenwick. Treat these as comparable results for this sample.

**For small key sets and a tight memory budget**, the separate `compact256` variant used 5.2 MiB on both synthetic traces. It periodically renumbers active timestamps, so individual references can experience additional latency. The flat-map scan keeps the ordinary growing timeline.

## Time and memory

Median elapsed seconds / maximum peak RSS in MiB across 5 runs. Lower is better for both. Bold marks the lowest median time per trace.

| Method | Hot set | Uniform | Twitter | BERT |
|:--|--:|--:|--:|--:|
| LDV NEON 256 · flat | **1.0811** / 35.6 | 2.6259 / 35.7 | **0.2716** / 53.6 | 0.1630 / 101.6 |
| LDV NEON 256 · standard | 1.2682 / 36.9 | 3.2546 / 36.8 | 0.5149 / 45.5 | 0.3160 / 91.7 |
| LDV compact 256 · standard | 1.3270 / 5.2 | 3.2570 / 5.2 | 0.5252 / 45.7 | 0.3143 / 91.6 |
| Adjacent hybrid · flat | 1.2255 / 42.6 | 2.5071 / 42.7 | 0.2719 / 53.6 | 0.1220 / 101.6 |
| Adjacent hybrid · standard | 1.4547 / 42.6 | 3.1910 / 42.2 | 0.4757 / 47.5 | 0.2795 / 91.6 |
| Bennett–Kruskal · flat | 1.2645 / 53.5 | 4.0930 / 53.5 | 0.3166 / 59.5 | 0.1601 / 103.0 |
| Bennett–Kruskal · standard | 1.3903 / 53.1 | 4.6686 / 53.1 | 0.5288 / 50.8 | 0.3221 / 93.1 |
| Packed online Fenwick · flat | 1.5187 / 34.6 | **2.2563** / 34.7 | 0.2803 / 53.6 | **0.1171** / 101.6 |
| Packed online Fenwick · standard | 1.6493 / 35.2 | 2.7795 / 34.3 | 0.4800 / 48.0 | 0.2725 / 91.7 |
| Pre-sized Fenwick · standard | 6.3591 / 768.1 | 8.2195 / 767.6 | 0.7823 / 121.1 | 0.3478 / 114.5 |
| libCacheSim splay adapter | 12.3076 / 7.1 | 25.6838 / 7.1 | 2.4224 / 72.3 | 0.7406 / 153.3 |
| Serial Increment-and-Freeze | 14.0588 / 20.9 | 14.7696 / 26.4 | 1.7917 / 166.3 | 0.6482 / 191.4 |

### Effect of replacing the standard map with the flat map

Change in median time (%) / change in maximum peak RSS (MiB). Negative values indicate reductions.

| Kernel | Hot set | Uniform | Twitter | BERT |
|:--|--:|--:|--:|--:|
| LDV NEON 256 | -14.8% / -1.3 | -19.3% / -1.1 | -47.3% / +8.1 | -48.4% / +9.9 |
| Adjacent hybrid | -15.8% / 0.0 | -21.4% / +0.4 | -42.8% / +6.1 | -56.4% / +9.9 |
| Bennett–Kruskal | -9.0% / +0.3 | -12.3% / +0.3 | -40.1% / +8.7 | -50.3% / +9.9 |
| Packed online Fenwick | -7.9% / -0.6 | -18.8% / +0.4 | -41.6% / +5.6 | -57.0% / +9.9 |

### Observed elapsed time ranges in seconds

| Method | Hot set | Uniform | Twitter | BERT |
|:--|--:|--:|--:|--:|
| LDV NEON 256 · flat | 1.0671–1.1173 | 2.6160–2.6674 | 0.2687–0.2899 | 0.1585–0.1689 |
| LDV NEON 256 · standard | 1.2522–1.2873 | 3.2295–3.2652 | 0.5020–0.5511 | 0.3089–0.3306 |
| LDV compact 256 · standard | 1.3234–1.3529 | 3.2029–3.2666 | 0.5125–0.5401 | 0.3055–0.3304 |
| Adjacent hybrid · flat | 1.2177–1.2346 | 2.4769–2.5204 | 0.2612–0.2806 | 0.1213–0.1235 |
| Adjacent hybrid · standard | 1.4159–1.4616 | 3.1370–3.3502 | 0.4675–0.4905 | 0.2714–0.2940 |
| Bennett–Kruskal · flat | 1.2509–1.2817 | 3.9836–4.1279 | 0.3104–0.3215 | 0.1532–0.1619 |
| Bennett–Kruskal · standard | 1.3661–1.4603 | 4.5969–4.6880 | 0.5187–0.5435 | 0.3180–0.3298 |
| Packed online Fenwick · flat | 1.4733–1.5614 | 2.2458–2.2573 | 0.2744–0.2847 | 0.1147–0.1198 |
| Packed online Fenwick · standard | 1.6172–1.7041 | 2.7600–2.8040 | 0.4664–0.4914 | 0.2667–0.2732 |
| Pre-sized Fenwick · standard | 6.1074–6.4810 | 8.0064–8.2867 | 0.7661–0.8257 | 0.3425–0.3615 |
| libCacheSim splay adapter | 11.9947–12.4380 | 25.5924–25.9671 | 2.3386–2.4508 | 0.7296–0.7620 |
| Serial Increment-and-Freeze | 13.9746–14.2052 | 14.7479–15.0385 | 1.7882–1.8086 | 0.6443–0.6502 |

## What the comparison measures

Both LDV 256 modes call the same code to grow the arrays, scan aligned counts, count bits with NEON, update the two paths and accumulate bins. The map returns the old timestamp and records the new one before the distance calculation. The bitmap still marks the previous occurrence during the query. A cold access has no previous timestamp. The flat map reserves a timestamp value for its empty slots, so every 64-bit key, including zero and UINT64_MAX, remains valid.

The flat map stores contiguous key and timestamp pairs, uses linear probing and doubles above two-thirds occupancy. It can avoid separate node lookups, but a resize needs both tables temporarily. Timings measure the full effect of this implementation change, including allocation, growth and interaction with the tree. They do not measure time inside the hash map alone. Map lookup assumes ordinary input distributions. Long probe chains can slow it down.

### Comparators

* **Adjacent hybrid** is the earlier streaming method with 128-position bitmaps and a Fenwick index over completed blocks. It has a shortcut for neighboring leaves. The CLI names are `adjacent` and `flat`.
* **Bennett–Kruskal** uses the local packed implementation of the [1975 algorithm](https://doi.org/10.1147/rd.194.0353). It and ordinary pre-sized Fenwick use the final reference count. The separately listed **packed online Fenwick** grows incrementally without that hint.
* **libCacheSim splay** uses the [upstream C tree](https://github.com/cacheMon/libCacheSim/blob/f7c85f8a538e62129e55e90c0ce4c0f605bd78ba/libCacheSim/dataStructure/splay.c) with the standard last-position map in this harness. Results apply to this adapter.
* **Serial Increment-and-Freeze** uses the [authors' implementation](https://github.com/etwest/Increment-and-Freeze/tree/da5f4d368254d9d390b290b16922bf83caea987e) with its cumulative hit counts converted to exact bins. It produces an aggregate only. The other methods also return each individual distance.

### Traces and protocol

* The synthetic inputs have 100 million references each, generated with seed 42. Both touch 65,536 keys. The hot set draws about 95% of accesses from 64 keys. Uniform samples the full range.
* [Twitter cluster 52](https://github.com/twitter/cache-trace) contributes ten million object requests and 897,664 distinct keys, from Yang, Yue and Vinayak, OSDI 2020 (CC BY). The [CXL-flash BERT trace](https://zenodo.org/records/7916219) contributes its first three million virtual addresses and 2,014,941 distinct keys, from Shao-Peng Yang, Minjae Kim, Sanghyun Nam and Juhyung Park (CC BY 4.0). These results are specific to the selected prefixes and key definitions. All four input hashes matched the prior study.
* Apple M3 with 8 GiB RAM, macOS arm64 and Apple Clang 21 at -O3. Each measurement ran in its own single-threaded process. The runner waited for it to finish before starting another. Builds, tests and trace generation ran outside the timing suite. Per-access method order was shuffled with seed 42. IAF ran in a separate final block. Idle sleep was inhibited. User-initiated QoS was verified, with core placement left to macOS.
* Times are wall-clock seconds for construction, binary reads, analysis, bins and any per-access checksum. They exclude startup, teardown and output formatting. Every method read the same regular file on stdin. The streaming LDV variants started with 4,096 positions and no length hint.
* Memory is process high-water RSS, including the map and growth allocations as observed by the OS. The guard waited for at least 30% on the macOS memory pressure indicator, set MallocLargeCache=0 and sampled peak RSS and footprint against a 2 GiB stop threshold. This is a sampling guard, so it cannot bound total system memory or every single allocation.
* Validation covered 240 timed histograms and 220 ordered checksums against the preceding study. Separate checks used real input pipes, live output before EOF, a linear LRU oracle, forced hash collisions, growth, reset, sanitizer builds and the portable population-count fallback.

The source archive contains reproduction commands in `bench/README.md`. To regenerate these tables, run `python3 bench/map_report.py bench/results/LDV-map-runs.csv` in the source directory.

[Raw measurements](LDV-map-runs.csv)
