# Exact LRU distance vectors

`ldv` reads a sequence of unsigned 64-bit keys and prints a 32-bin LRU
stack-distance histogram. It can also report the exact reuse distance of
each access as it arrives. Input can be a file or an open-ended stream,
including a pipe from an emulator.

Adrian Loteanu wrote the original algorithm in 2013. The
[baseline implementation](https://github.com/adrianloteanu/Fast-Least-Recently-Used-Distance-Vector-Calculation/commit/41b9397a78cf99b74ea0bd4d207d29dce5c01fa0)
remains the default. Five optional variants explore packing, pruning
and loop unrolling.

## Quick start

Build on macOS or Linux with Make and a C++14 compiler such as Clang or
GCC. The CLI has no third-party dependencies.

```sh
git clone https://github.com/adrianloteanu/Fast-Least-Recently-Used-Distance-Vector-Calculation.git
cd Fast-Least-Recently-Used-Distance-Vector-Calculation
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
| `--algorithm NAME` | Choose one of the six algorithms below. |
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

All six modes support streaming, capacity hints and live distance output.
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

For long streams, try `--algorithm combined` first. On an 8 GiB Apple M3
it had the lowest median time of the six LDV modes on all four tested
workloads. On two 100-million-reference synthetic traces it was 3.58×
faster than streaming baseline on a hot set and 1.55× faster on uniform
input. Its largest measured peak RSS was 51.2 MiB on those two traces.
A larger distinct-key count can substantially increase memory use.

[Full results and limitations](bench/results/LDV-optimizations.md)
include comparisons with other exact methods, several of which were
faster. The [benchmark guide](bench/README.md) covers reproduction.

### Capacity and memory

Stdin, text files and pipes work in one pass without a pre-scan. A named
regular binary file supplies its length as a hint. The default streaming
capacity is 4,096 references. The capacity rounds up to a power of two
and doubles as needed. Underestimates are safe. Minimum capacity is four
positions in the ordinary layout and 256 in the packed layout.

For N references and U distinct keys, total time is O(N log N) under
average hash table behavior, and space is O(N + U). Streaming avoids
storing the input trace, but the analysis state grows. At 100 million
references the unpacked counter array occupies 1 GiB. The packed word
and counter arrays together occupy 32 MiB. Add the last-occurrence map
and allow room for both old and new storage during growth. The CLI has
no automatic memory limit. The optional benchmark guard applies only
to the benchmark processes.

## Tests and benchmarks

```sh
make unit-test   # C++ only, all six implementations
make test        # Also run exhaustive, randomized and CLI tests. Requires Python 3.
make bench       # Build the local comparison driver and trace generator
make clean       # Remove generated executables and object files
```

The unit tests exercise the original example, short gaps, full-width
keys, histogram boundaries, growth and reset. The extended tests compare
every distance with a simple LRU stack and check live pipe output before
EOF. See the [benchmark guide](bench/README.md) for the two optional
upstream comparisons, public trace sources and serial reproduction commands.

## C++ API

Compile the caller together with `ldv_realoc.cpp`. Include
`ldv_analysis.h` for the baseline or `ldv_variants.h` for the variants.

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

Each class also exposes `getProcessedRefs()`, `getCurrentInternalSize()`
and `reset()`. Rebuild callers using the old API. The transaction now
returns the one-based position or `UINT64_MAX` on a first touch. Existing
callers may ignore the return value. The original stats helpers remain
available on `LDVAnalysis`.
