# Reproducing the exact comparisons

Run from the repository root on macOS or Linux. C++14, Make and Python 3
cover the local methods. The optional upstream comparisons need a C compiler
and C++17. Third-party checkouts and large input files can live outside
this repository. Set `DATA` to an empty scratch directory with several GiB
free. The examples assume a POSIX shell.

## Inputs

```sh
DATA=$(mktemp -d)
make test bench
./ldv-generate local 100000000 > "$DATA/local.bin"
./ldv-generate uniform 100000000 > "$DATA/uniform.bin"
```

Each file holds 100 million little-endian uint64 keys (800 MB). Both use
MT19937-64 with seed 42. Uniform takes the low 16 bits. Local uses just
the low 6 bits when the high 32 bits modulo 100 are below 95, and the low
16 bits otherwise. The optional `loop` mode cycles through 65,536 keys.

Two public traces provide independent workload types. Keep attribution
with results and check the source terms before republishing any data.

* [Twitter cluster 52](https://github.com/twitter/cache-trace) (CC BY).
  Yang, Yue and Vinayak, *A Large Scale Analysis of Hundreds of In-Memory
  Cache Clusters at Twitter*, OSDI 2020. Use the [libCacheSim sample](https://github.com/cacheMon/libCacheSim/blob/f7c85f8a538e62129e55e90c0ce4c0f605bd78ba/data/twitter_cluster52_10m.csv.zst).
  Keep every request in order and extract only the object ID. Ignore
  object sizes, times, and next-access annotations. These are keys in an
  object cache. The experiment does not simulate a byte capacity or TTL.
* [Memory Traces for the CXL-flash Simulator](https://zenodo.org/records/7916219)
  (CC BY 4.0), Shao-Peng Yang, Minjae Kim, Sanghyun Nam and Juhyung Park.
  Take the first three million records of `bert_v.trace` in `bert_v.zip`.
  Keep the third field, the decimal virtual address, including both
  reads and writes. See the [translator](https://github.com/spypaul/trace_translation/blob/main/Source.cpp).
  The published stream has already been processed by the trace tools.
  Do not assume it contains every application load or store.

```sh
git clone https://github.com/cacheMon/libCacheSim.git "$DATA/libcache"
git -C "$DATA/libcache" checkout f7c85f8a538e62129e55e90c0ce4c0f605bd78ba
python3 -m venv "$DATA/venv"
"$DATA/venv/bin/python" -m pip install zstandard==0.25.0
"$DATA/venv/bin/python" bench/twitter.py "$DATA/libcache/data/twitter_cluster52_10m.csv.zst" > "$DATA/twitter.bin"
curl -fL 'https://zenodo.org/records/7916219/files/bert_v.zip?download=1' -o "$DATA/bert_v.zip"
python3 bench/bert.py "$DATA/bert_v.zip" > "$DATA/bert.bin"
```

For longer public traces, [cacheMon](https://github.com/cacheMon/cache_dataset)
hosts additional block and object datasets. Record the trace name, window,
key granularity and any filtering. The packed oracleGeneral records have
multiple fields and must be converted to keys before using `-f binary`.

## Methods

* `ldv` uses the number of references as a capacity hint. `stream` uses
  the same LDV class starting at 4,096 with no length hint.
* `bk` is a local implementation of [Bennett and Kruskal (1975)](https://doi.org/10.1147/rd.194.0353).
  It stores active timestamps in 64-bit words, counts bits in a word by
  popcount, and ascends a fixed binary count tree to the lowest common
  ancestor. See [the binary tree description in Section 4.3.3](https://www2.eecs.berkeley.edu/Pubs/TechRpts/1987/Archive/CSD-87-374.pdf#page=48).
* `fenwick` and `online` are two local implementations of a binary indexed
  tree over active positions. The first allocates one counter per timestamp.
  The second keeps one bit per position, plus one Fenwick counter per
  completed 64-bit word. The append operation constructs one new counter
  by combining existing partial sums, so it needs no final trace length.
* `splay` links [libCacheSim's C splay tree](https://github.com/cacheMon/libCacheSim/blob/f7c85f8a538e62129e55e90c0ce4c0f605bd78ba/libCacheSim/dataStructure/splay.c).
  The adapter reproduces the [stack-distance operation](https://github.com/cacheMon/libCacheSim/blob/f7c85f8a538e62129e55e90c0ce4c0f605bd78ba/libCacheSim/profiler/dist.c)
  using the same C++ last-position map as the other per-access methods.
  This measures the tree under the shared harness. Full libCacheSim throughput may differ.
* `iaf` calls the authors' [Increment-and-Freeze](https://github.com/etwest/Increment-and-Freeze)
  implementation ([SPAA 2023](https://doi.org/10.1145/3558481.3591085)).
  The default BoundedIAF configuration accepts chunks without a practical
  cache cutoff. A separate serial driver omits the unused OpenMP header
  and compiles without OpenMP. It differences the cumulative hit curve to
  recover exact position counts, and derives cold count from remaining misses.
  This method does not emit per-access distances.

The optional libraries remain in their own checkouts under their original
licenses. The main CLI requires neither.

## Running

For a quick local comparison run `python3 bench/run.py "$DATA/local.bin"`.
For the complete suite, first finish all compilation, extraction and tests.
Then launch just one runner. It uses blocking subprocess calls, waits for
each process to exit, and stops at the first discrepancy. Do not run
other performance jobs concurrently.

```sh
git clone https://github.com/etwest/Increment-and-Freeze.git "$DATA/iaf"
git -C "$DATA/iaf" checkout da5f4d368254d9d390b290b16922bf83caea987e
make bench-splay LIBCACHE="$DATA/libcache"
make bench-iaf IAF="$DATA/iaf"
python3 bench/run.py --exe ./ldv-bench-splay --splay --iaf --runs 3 \
  "$DATA/local.bin" "$DATA/uniform.bin" "$DATA/twitter.bin" "$DATA/bert.bin" > "$DATA/results.csv"
```

The runner shuffles the per-access methods deterministically with seed 42
and runs IAF separately at the end. Each timed interval includes analyzer
construction, input reads, analysis, histogram and any ordered checksum.
It excludes process startup, teardown, CSV printing and trace preparation.
For methods with per-access results, the digest is a rolling unsigned
64-bit checksum, starting at zero and multiplying by 1099511628211 before
adding each one-based position (UINT64_MAX for cold). This is a regression
check. Direct comparisons with a linear LRU stack are in `make test`.

`peak_mib` is the process high-water RSS at the end of analysis from
`getrusage`. It can differ from allocated bytes due to paging and compression.
Use medians and retain all raw runs. Timings include cached file reads.
The runner supplies a regular file on stdin to every method to keep input
costs comparable. Only the three pre-sized algorithms query its length.
Check live pipe behavior separately with `make test`.

For the 8 GiB Mac test machine add `--guard` to the full runner command.
On macOS this waits for at least 30% reported by `memory_pressure -Q`
before launching each child, with a one-minute timeout. This percentage is
a system pressure indicator. It includes reclaimable memory. The
driver sets and checks user-initiated QoS. The runner sets
`MallocLargeCache=0` for child processes to release old large allocations. [Apple's scheduler](https://developer.apple.com/documentation/apple-silicon/tuning-your-code-s-performance-for-apple-silicon/)
selects the cores. Placement on performance cores is not guaranteed.
The driver checks peak RSS and, on macOS, current physical footprint
before every 64th block and after analysis. At 2 GiB it stops the run.
These checks sample memory usage. For larger traces or more distinct
keys, estimate space before starting since a single allocation can exceed
the threshold between samples. The guard applies only to the benchmarks.

### SHA-256 of the four converted inputs

```text
f4d942b382e98351afb73e2587a3c2a3847ec4d3d1677d49f93e634c92173c14  local.bin
aa55a2ec9b9f391da600c60ed00764ccf1b3fd7eaaeb7b59e54790d507ae0b3d  uniform.bin
37c396dc6430415b9023a1a1c3be8b6f0c789322f85a5b78d2dde037e5b6b49d  twitter.bin
be15ab149b81371570ce93cbf7ea86828519091de6b2181ac16c31bdfb1a56ea  bert.bin
```

## Comparing individual LDV changes

Add `--variants` to include three individual changes and two combinations.
All five start with 4,096 positions and receive no trace length. Compare
to `stream` for the effect of each change. The `ldv` row is a separate
reference showing the baseline with a known length. The same driver
validates every count and every available order-sensitive digest.

```sh
python3 bench/run.py --guard --variants --exe ./ldv-bench-splay --splay --iaf --runs 3 \
  "$DATA/local.bin" "$DATA/uniform.bin" "$DATA/twitter.bin" "$DATA/bert.bin" > "$DATA/variants.csv"
```

* `packed` replaces the lower levels with active-position bitmaps. Popcount
  processes the suffix of the old pair of words. The original interval
  calculation counts the remaining full pairs through the current pair.
  The current bit is inserted after the query, so rounding up the right
  endpoint includes only zeros.
* `pruned` starts the two top-down updates at the children of the lowest
  common ancestor. The highest differing bit of the old and new positions
  determines the span. If both are in one pair no aggregate count changes.
  Cold references always update the entire path.
* `unrolled` spells out four independent levels in each update loop, with a
  scalar remainder. This tests the wall-clock effect of manual scheduling.
  The comparison does not collect hardware performance counters.
* `packed-pruned` adds pruning to packing. `combined` adds unrolling to
  that pair. Compare these consecutive steps to test interactions.

The CLI can also pre-size each variant. The benchmark intentionally tests
the unknown-length case for all experimental methods. The method names
in the CSV match the CLI names except `ldv` and `stream`, which both refer
to `--algorithm baseline` with different capacity hints.

## Comparing aligned scans

Use the build instructions for `bench-splay` and `bench-iaf` above and the same
four input files. Finish builds, tests and trace conversion first. Run each
command to completion before starting the next one.

```sh
make test bench ldv-events
python3 bench/run.py --aligned --guard --exe ./ldv-bench-splay --splay --iaf --runs 5 \
  "$DATA/local.bin" "$DATA/uniform.bin" "$DATA/twitter.bin" "$DATA/bert.bin" > "$DATA/aligned.csv"
python3 bench/run.py --events --guard --runs 1 \
  "$DATA/local.bin" "$DATA/uniform.bin" "$DATA/twitter.bin" "$DATA/bert.bin" > "$DATA/events.csv"
```

For a dependency-free comparison omit `--exe ./ldv-bench-splay --splay --iaf`.
The aligned suite uses the 4,096-position streaming default for the LDV
experiments. Only `fenwick`, `bk` and `bk-flat` look up the input length.
The ordinary comparisons use the same standard last-position map. The
`flat`, `bk-flat` and `online-flat` controls use the flat map from the
[previous study](FOCUS.md). IAF computes an aggregate histogram separately.

| Experiment | Compare with | Change |
| --- | --- | --- |
| `parent` | `scan` | Shift both update indices upward together, stopping where they meet. |
| `narrow`, `wide` | `parent` | Change the 128-position leaf to 64 or 256 positions. |
| `neon`, `neon256` | `parent`, `wide` respectively | Explicit AArch64 NEON suffix counts for the same leaf width. |
| `compact`, `compact256` | `parent`, `neon256` respectively | Reuse space when at most 25% of positions are still live. |

The separate event replay checks the ordered digest across four methods and
times only the transaction that crosses each capacity boundary. Each CSV row
contains its one-based reference number, event kind, capacity in positions
after the event, duration in microseconds and final digest for that replay.
An input that never fills the starting capacity produces no event rows.
The event timer includes the ordinary lookup and update on that reference.
The throughput driver has no event timer or per-access maintenance probe.

See [the aligned scan study](results/LDV-aligned-study.md),
[raw trials](results/LDV-aligned-runs.csv) and
[maintenance events](results/LDV-aligned-events.csv).

On macOS you can prefix a runner command with `caffeinate -i` to inhibit
idle sleep for the duration of the command. The archived study keeps the
[original rounds affected by sleep](results/LDV-aligned-replaced.csv)
separate from the five reported repetitions.

To reproduce the [logical counter writes](results/LDV-aligned-updates.csv),
run the following outside the timed suite. The columns count references,
first touches, writes in the original hierarchy before and after pruning,
unpruned packed writes, paired 128- and 256-position writes, then repeats
within the same 128- or 256-position leaf. No bitmap, map or resize writes
are included. The 128-position totals can be checked against `ldv_writes`
in [the earlier replay](results/LDV-work.csv).

```sh
make ldv-work
for name in local uniform twitter bert; do
    printf '%s,' "$name"
    LDV_BENCH_GUARD=1 MallocLargeCache=0 ./ldv-work --updates < "$DATA/$name.bin"
done
```

## Comparing last-position maps

Use the input preparation and optional upstream builds above. The
`--maps` run compares the standard and flat maps for the aligned NEON
256 scan, adjacent-block hybrid, Bennett–Kruskal and packed online
Fenwick. It includes compact 256 and pre-sized Fenwick as additional
memory and time controls. The optional flags add the splay adapter and
serial Increment-and-Freeze. Only the Bennett–Kruskal pair and pre-sized
Fenwick read the trace length.

```sh
python3 bench/run.py --guard --maps --exe ./ldv-bench-splay --splay --iaf --runs 5 \
  "$DATA/local.bin" "$DATA/uniform.bin" "$DATA/twitter.bin" "$DATA/bert.bin" > "$DATA/maps.csv"
python3 bench/map_report.py "$DATA/maps.csv"
```

On macOS, prefix the runner command with `caffeinate -i` to inhibit idle
sleep during measurement. Omit `--exe ./ldv-bench-splay --splay --iaf` if
using only the local implementations. The report checks for missing
runs, mismatched bins and inconsistent ordered checksums before printing
the Markdown tables.

See the [time and memory comparison](results/LDV-map-study.md)
and [raw timings](results/LDV-map-runs.csv).

## Matched streaming compaction

The six `--matched` methods start at 4,096 positions and use the same flat
last-position map. No method receives the input length. Each pair has a
growing control and a variant that repacks if the live population is at
most 25% of capacity before the next reference. All keys are retained.

| Index | Compaction off | Compaction on |
| --- | --- | --- |
| Aligned LDV, 256-position leaves | `neon256-flat` | `compact256-flat` |
| Packed Bennett–Kruskal | `bk-stream-flat` | `bk-compact-flat` |
| Packed Fenwick | `fenwick-stream-flat` | `fenwick-compact-flat` |

The earlier `bk-flat` is pre-sized. The earlier `online-flat` lets its
vectors grow on demand. Both remain available for the older studies.
The new Fenwick pair explicitly reserves each doubled capacity and
builds counters only as words complete.

Build and test before timing. On macOS, prefix each Python runner with
`caffeinate -i` to prevent idle sleep. Use the four files described above
and run these commands sequentially.

```sh
make test bench ldv-events ldv-compaction-work
set -- "$DATA/local.bin" "$DATA/uniform.bin" "$DATA/twitter.bin" "$DATA/bert.bin"
python3 bench/run.py --matched --guard --runs 5 "$@" > "$DATA/trials.csv"
python3 bench/run.py --matched --events --guard --runs 1 "$@" > "$DATA/events.csv"
python3 bench/compaction_report.py "$DATA/trials.csv" "$DATA/events.csv"
echo 'trace,compaction,refs,distinct,compactions,ldv_writes,bk_writes,fenwick_prefix_reads,fenwick_decrements' > "$DATA/work.csv"
for input in "$@"; do
    LDV_BENCH_GUARD=1 MallocLargeCache=0 ./ldv-compaction-work < "$input" | sed "s/^/$(basename "$input"),/" >> "$DATA/work.csv"
done
```

The report expects exactly one separate event replay per method and input.
It compares the growth and compaction schedules across all three algorithms
for each setting. The final untimed arithmetic replay counts selected
logical operations. It excludes the cost of rebuilding, the last-position
map, bitmap edits and Fenwick counter construction.

See [the matched study](results/LDV-matched-study.md), [timings](results/LDV-matched-runs.csv),
[boundary events](results/LDV-matched-events.csv) and [work counts](results/LDV-matched-work.csv).

## Occupancy and locality sweep

Build `make test bench ldv-events ldv-locality` and prepare the four
original inputs as above. Add three 100-million-reference inputs.

```sh
for t in warm loop loop1m; do
    ./ldv-generate "$t" 100000000 > "$DATA/$t.bin"
done
set -- "$DATA/local.bin" "$DATA/warm.bin" "$DATA/uniform.bin" "$DATA/twitter.bin" \
  "$DATA/bert.bin" "$DATA/loop.bin" "$DATA/loop1m.bin"
```

* `warm` uses the same generated values, selection rule and 65,536-key
  universe as `local`, replacing its 64-key hot set with 4,096 keys.
* `loop` cycles through the same 65,536 keys in order. `loop1m` cycles
  through 1,048,577 keys. After the first pass their zero-based reuse
  distances are exactly 65,535 and 1,048,576.
* The original and additional binary inputs are unsigned 64-bit keys.
  The new checksums for these lengths are below.

```text
224ee7cf9a20f8b2755944c28d0a9db3e1e3112e918c72fc6bee49dfaeef4d97  warm.bin
28cb41b55667f62223cdd4b488bf6b780ec31140754c9ccfc703903fcecc38ec  loop.bin
c9286ea2e5a102636bf4e3ae4200706cb1089bd1075eb0d83681d9a5c65afab9  loop1m.bin
```

Run the following in order in the same shell. On macOS prefix the Python
runner commands with `caffeinate -i` to avoid idle sleep. Do not run other
performance jobs at the same time.

```sh
(
  set -e
  first=1
  for input in "$@"; do
    LDV_BENCH_GUARD=1 MallocLargeCache=0 ./ldv-locality < "$input" > "$DATA/profile.tmp"
    if [ "$first" = 1 ]; then
      printf 'trace,'
      head -1 "$DATA/profile.tmp"
      first=0
    fi
    printf '%s,' "$(basename "$input")"
    tail -1 "$DATA/profile.tmp"
  done
) > "$DATA/locality.csv"
python3 bench/run.py --sweep --guard --runs 5 "$@" > "$DATA/trials.csv"
python3 bench/run.py --sweep --events --guard --runs 1 "$@" > "$DATA/events.csv"
python3 bench/sweep_report.py "$DATA/trials.csv" "$DATA/events.csv" "$DATA/locality.csv" > "$DATA/summary.csv"
```

The locality pass builds counts for each finite reuse distance, using
space proportional to the maximum distance in addition to the online
Fenwick analyzer. It does not store the input. The `ltK` columns count
finite distances strictly below K. Percentiles are nearest-rank over
repeats and are blank when every reference is cold. The total number of
finite distances is `refs - distinct`. Distances are zero-based even though
the CLI’s logarithmic histogram uses one-based stack positions.

The sweep compares the three matched controls with compaction disabled
and the three compacting variants at each of 12.5%, 25%, 50% and 75%.
For these benchmark labels `@P` sets a percentage, e.g. `compact256-flat@50`.
The CLI equivalent is `--algorithm compact256-flat --compact-at 50`.
Results use an inclusive comparison when the timeline first fills, before
adding the next key. No live key is discarded. A full rebuild frees at
least 25% of slots at the highest allowed threshold. The other four
compacting CLI modes accept the same option. When omitted, the previous
25% policy remains in effect.

[Study](results/LDV-sweep-study.md) · [Summary](results/LDV-sweep-summary.csv) ·
[Locality](results/LDV-sweep-locality.csv) · [Trials](results/LDV-sweep-runs.csv) ·
[Events](results/LDV-sweep-events.csv)

## Locality crossover and width-matched controls

See the [publication assessment and measurements](results/crossover/README.md).
The 256-position BK and Fenwick implementations are benchmark-only. The CLI
interface and defaults are unchanged. Reuse distances use keys, so a line,
an object and a virtual address describe different experiments.

### Inputs

Use a dedicated scratch directory with at least 18 GB of free disk space.
Prepare `twitter.bin` and `bert.bin` as above. The runner builds 21 hot sets
of 100 million references. For example, `./ldv-generate hot 100000000 512 123`
uses a 512-key hot set with seed 123. The generator takes a power-of-two
width from 1 to 65,536. For each draw from MT19937-64, use the low bits of
the random number to choose a hot key when the high half modulo 100 is
below 95. Otherwise use the low 16 bits. The cold pool overlaps the hot set.
Seeds 42, 123 and 987 are shared across widths. The 64- and 4096-key
versions with seed 42 match the previous local and warm files byte for byte.

The script downloads and decodes prefixes from four [SPEC CPU 2017 ChampSim
Traces](https://doi.org/10.5281/zenodo.10960004), Dimitrios Chasapis,
2024, CC BY 4.0. The selected labels are in [champsim.py](champsim.py).
The standard little-endian [input_instr layout](https://github.com/ChampSim/ChampSim/blob/master/inc/trace_instruction.h)
has 64 bytes per instruction. [champsim.cpp](champsim.cpp) extracts nonzero
source addresses in slot order, then nonzero destinations. It emits the
starting 64-byte line of each operand, preserving repeats. The record format
does not give the complete within-instruction execution order or operand
sizes. No instruction fetches, split accesses, or timing simulation are
added. We take the first 10,000,000 emitted keys each. This transformation
and the 64-byte line size are experimental choices. The extractor stops the
transfer after the prefix. Verify the converted data using [the SHA-256
list](results/crossover/inputs.sha256).

### Run serially

The two initial generator fixtures and logical coverage check are in
`make crossover-test`. The test suite also exercises repeated compaction,
growth, reset and per-access agreement with a simple LRU oracle.
For the original three-way build, supply a benchmark executable built
from the previous commit. Without BASE_EXE the script reruns the original
three methods from the new binary. The paths below are examples. The
input directory must be dedicated to this replay. The script regenerates
its synthetic files and requires a new results directory.

```sh
mkdir -p "$DATA/initial"
git archive 547fb06 | tar -xf - -C "$DATA/initial"
make -C "$DATA/initial" bench
export BASE_EXE="$DATA/initial/ldv-bench"
caffeinate -i bash bench/crossover.sh "$DATA" "$DATA/replay"
```

Run without `caffeinate -i` outside macOS. The extractor requires curl and
Python 3 with lzma. The sensitivity check needs compiler and linker support
for `-flto`. The guard checks macOS memory headroom and sets user-initiated
QoS. macOS selects the core. Keep other timing jobs and builds idle.
The benchmark process has a sampled 2 GiB stop threshold. Input size and key
count remain the main safeguards.

Replay one diagnostic or timing stage independently with `ldv-locality`,
`ldv-crossover-work` or `bench/run.py --guard --crossover --wide-controls --runs 6`
followed by file paths. The runner shuffles trace and method order with
seed 42. Each even round reverses the previous method order for that
input. The compiler comparison is a separate stage. Results should be
compared within each build. Check the retained CSVs without input files
or running new timings with the following commands.

```sh
python3 bench/crossover_report.py bench/results/crossover > summary-check.csv
cmp summary-check.csv bench/results/crossover/summary.csv
```
