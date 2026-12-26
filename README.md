# Exact LRU distance vectors

`ldv` reads a sequence of unsigned 64-bit keys and prints a 32-bin LRU
stack-distance histogram. It can also report the exact reuse distance of
each access as it arrives. Input can be a file or an open-ended stream,
including a pipe from an emulator.

Adrian Loteanu wrote the original algorithm in 2013. The
[baseline implementation](https://github.com/adrianloteanu/Fast-Least-Recently-Used-Distance-Vector-Calculation/commit/41b9397a78cf99b74ea0bd4d207d29dce5c01fa0)
remains the default. This experimental branch adds streaming algorithms
and [locality and threshold measurements](bench/results/LDV-sweep-study.md).
The [crossover study](bench/results/crossover/README.md) compares LDV with
both original and width-matched implementations on synthetic and application traces.
The new controls are benchmark-only.
See the [benchmark guide](bench/README.md) for reproduction steps.

## Quick start

Build on macOS or Linux with Make and a C++14 compiler such as Clang or
GCC. The CLI has no third-party dependencies.

```sh
# From the root of the extracted source archive or this branch
make
./ldv --help
printf '1 2 3 1 1 4 5 2 1\n' | ./ldv
```

The last command prints one row of 32 counts.

```text
1 1 2 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 5
```

To see individual distances on stdout and save the histogram to a file, run

```sh
printf '1 2 3 1 1 4 5 2 1\n' | ./ldv --distances - -o vector.txt
```

The nine output lines are `inf`, `inf`, `inf`, `2`, `0`, `inf`, `inf`,
`4`, `3`. The first reuse of key 1 has two distinct intervening keys,
2 and 3. Its next reuse is immediate.

## Input and output

Each record represents one access to one key. Keys can be addresses,
cache-line numbers, pages or object IDs. The tool applies no alignment or
filtering. For 64-byte cache lines, convert byte addresses to line numbers
with integer division by 64 before feeding them to the tool.

* **Text** is the default. Use whitespace-separated unsigned decimal or
  `0x` hexadecimal tokens. Leading zeros are decimal. There is no header.
* **Binary** is a sequence of little-endian unsigned 64-bit values without
  a header. Python's `struct.pack("<Q", key)` writes one record.

```sh
./ldv trace.txt -o vector.txt --distances distances.txt
./ldv -f binary trace.bin
cat trace.bin | ./ldv --stream -f binary --algorithm packed-pruned -o vector.txt
```

| Argument | Behavior |
| --- | --- |
| `[TRACE]` | Read one file, or use `-` or no path for stdin. Use `--` before a path beginning with a dash. |
| `-f, --format text\|binary` | Select the input encoding. |
| `-o, --output PATH` | Send the histogram to PATH. The default is stdout (`-`). |
| `-d, --distances PATH` | Also write one distance per reference. Use `-` for stdout with a separate histogram file. |
| `--one-based` | Write stack positions in the distance log. Requires `--distances`. |
| `--flush` | Flush each distance for a live reader. Requires `--distances` and may reduce throughput. |
| `--algorithm NAME` | Choose one of the algorithms below. |
| `--compact-at PERCENT` | In compacting modes, set the inclusive live occupancy limit to 12.5, 25 (default), 50 or 75. |
| `--stream` | Use a small initial capacity even for a named binary file. |
| `--reserve N` | Use a positive reference count as the initial capacity hint. Mutually exclusive with `--stream`. |
| `-h, --help` | Show usage and exit. |

The histogram is emitted at EOF. Use separate destinations for both
outputs and the input. Named outputs are overwritten. Invalid tokens,
partial binary records and I/O failures produce a nonzero exit code.
A failed run can leave a partial distance log.

### Distance conventions

The **zero-based reuse distance** is the number of distinct other keys
since the previous access. Immediate repeats have distance 0. First
touches are always `inf`. The **one-based stack position** is the finite
reuse distance plus one. The histogram always uses stack positions,
regardless of the distance log setting.

| Bin index | Stack positions |
| --- | --- |
| 0 | 1 |
| 1 | 2–3 |
| 2 | 4–7 |
| i from 0 to 30 | 2^i through 2^(i+1) − 1 |
| 31 | First touches and finite positions at least 2^31 |

The counts sum to the number of references.

## Choosing an implementation

All 25 modes support streaming, capacity hints and live distance output.
They maintain a map of last occurrences and a hierarchy of counts over
reference positions.

| `--algorithm` | Change from baseline |
| --- | --- |
| `baseline` | Original counter hierarchy and two full updates on a repeat. Default. |
| `packed` | Store 64 active timestamps per word and use population counts at the edges. |
| `pruned` | Skip shared ancestors whose net change is zero. |
| `unrolled` | Issue four levels of each counter update per loop iteration. |
| `packed-pruned` | Combine packing and pruning. |
| `combined` | Combine packing, pruning and unrolling. |
| `scan` | Keep the combined algorithm and replace its general interval query with an aligned scan. |
| `parent` | Scan with paired parent-index updates and 128-position leaves. |
| `narrow`, `wide` | Use 64 or 256 positions per leaf with the same updates. |
| `neon`, `neon256` | Count the suffix of a 128- or 256-position leaf with AArch64 NEON. |
| `neon256-flat` | Use the 256-position NEON scan with a linear-probing last-position map. |
| `compact`, `compact256` | Reclaim stale positions in `parent` or `neon256` on sparse streams. |
| `compact256-flat` | Repack live timestamps in the same flat-map NEON 256 scan. |
| `bk-stream-flat`, `bk-compact-flat` | Growing packed Bennett–Kruskal with the flat map, without or with compaction. |
| `fenwick-stream-flat`, `fenwick-compact-flat` | Packed online Fenwick with the flat map, without or with compaction. |
| `fused` | Count and update in one bottom-up walk on a growing tree. |
| `suffix` | Store just right-child counts in a mirrored binary indexed tree. |
| `deferred` | Maintain Fenwick counts over completed 128-position blocks. |
| `adjacent` | Add a shortcut for a reuse in the immediately preceding block. |
| `flat` | Use the adjacent kernel with a flat last-position map. |

To try the wider aligned scan with live input, run

```sh
./ldv --stream -f binary --algorithm neon256 < trace.bin
./ldv --stream -f binary --algorithm neon256-flat < trace.bin
./ldv --stream -f binary --algorithm compact256-flat trace.bin
./ldv --stream -f binary --algorithm bk-compact-flat trace.bin
./ldv --stream -f binary --algorithm fenwick-compact-flat trace.bin
```

The NEON modes fall back to ordinary C++ population counts on other
architectures. Try `neon256-flat` for throughput. It keeps one entry per
distinct key in a table that grows at two-thirds occupancy. Rehashing
temporarily needs the old and new tables. In the [map comparison](bench/results/LDV-map-study.md)
it used more peak memory than `neon256` on the two public inputs.
For long streams with a limited set of keys, `compact256-flat` reduced
peak memory in the [matched comparison](bench/results/LDV-matched-study.md).
It can delay individual results while rebuilding. Use `neon256-flat` to
avoid repacking. Both can pause for allocation and growth. See the
[aligned scan results](bench/results/LDV-aligned-study.md), the
[earlier hybrid comparison](bench/results/LDV-investigation.md) and
[baseline study](bench/results/LDV-optimizations.md).

### Capacity and memory

Stdin, text files and pipes work in one pass without a pre-scan. A named
regular binary file supplies its length as a hint. The default streaming
capacity is 4,096 references. The capacity rounds up to a power of two
and normally doubles as needed. Underestimates are safe. Minimum capacity
is four positions in the ordinary layout, 256 in the original packed LDV
layout including `scan`, twice the leaf width for the parent-index modes,
512 for the new packed Bennett–Kruskal and online Fenwick modes,
and 4,096 for the earlier fused and Fenwick-based implementations.

At capacity, all five modes with `compact` in their name check whether
the fraction of active timestamps is at or below the chosen limit.
The default is 25%. If eligible, they renumber the last occurrences
in their existing order and reuse the remaining space. Otherwise they
double the capacity. Use `--stream` on a named binary file to benefit from
this policy. A full-length hint can preallocate space for the entire input.

For N references and U distinct keys, ordinary LDV uses O(N + U) space
and O(N log N) time under average hash table behavior. With the default
streaming hint, all compacting modes use O(U + 1) space. Every rebuild takes
linear time in capacity and frees at least 75% of slots at the default
threshold, or at least 25% at the highest supported threshold.
It preserves exact distances and emits results before EOF.

At 100 million references with no compaction, the unpacked counters use
1 GiB. The packed LDV and fused arrays use 32 MiB at 128 positions per
leaf. The 64- and 256-position parent-index layouts use 48 and 24 MiB.
The suffix, deferred, adjacent and flat trees use 24 MiB. Add the map and
allow room for old and new arrays during growth. The CLI has
no automatic memory limit. The optional benchmark guard applies only
to the benchmark processes.

For a memory-conscious run with fewer rebuilds on the measured hot set,
try the following command.

```sh
./ldv --stream -f binary --algorithm compact256-flat --compact-at 12.5 trace.bin
```

The threshold controls when a full timeline gets repacked. It does
not impose a distance limit. Each key keeps its most recent position.
A smaller percentage allows a larger timeline before reclaiming space.

## Tests and benchmarks

```sh
make unit-test   # C++ only, all 25 implementations
make test        # Also run exhaustive, randomized and CLI tests. Requires Python 3.
make bench       # Build the local comparison driver and trace generator
make clean       # Remove generated executables and object files
```

The unit tests exercise the original example, short gaps, full-width
keys, histogram boundaries, growth, compaction and reset. The extended tests compare
every distance with a simple LRU stack and check live pipe output before
EOF. See the [benchmark guide](bench/README.md) for the two optional
upstream comparisons, public trace sources and serial reproduction commands.

## C++ API

Compile the caller together with `ldv_realoc.cpp`. Include
`ldv_analysis.h` for the baseline, `ldv_variants.h` for the original variants
and `LDVScan`, or `ldv_stream.h` for `LDVFused`, `LDVSuffix`, `LDVDeferred`,
`LDVAdjacent` and `LDVFlat`. The header `ldv_aligned.h` exposes
`LDVParent`, `LDVNarrow`, `LDVWide`, `LDVNeon`, `LDVNeonWide`,
`LDVNeonWideFlat`, `LDVCompact`, `LDVCompactWide` and `LDVCompactWideFlat`.
Include `ldv_packed.h` for `BKStreamFlat`, `BKCompactFlat`,
`FenwickStreamFlat` and `FenwickCompactFlat`.

```cpp
#include "ldv_variants.h"

int main() {
    LDVAnalysis ldv;  // Or LDVPackedPruned ldv(expectedReferences);
    uint64_t trace[] = {1, 2, 1};
    for (auto key : trace) {
        auto position = ldv.do_transaction(key);
        if (position != UNSIGNED_INFINITY)
            std::cout << position - 1 << '\n';
    }
    auto histogram = ldv.getDistanceVector();
    return histogram[1] == 1 ? 0 : 1;
}
```

Compacting classes accept an optional second constructor argument,
e.g. `LDVCompactWideFlat a(4096, ldv_stream::CompactionLimit("12.5"));`.
Resetting preserves this choice.

Each class also exposes `getProcessedRefs()`, `getCurrentInternalSize()`
and `reset()`. Rebuild callers using the old API. The transaction now
returns the one-based position or `UINT64_MAX` on a first touch. Existing
callers may ignore the return value. The original stats helpers remain
available on `LDVAnalysis`.
