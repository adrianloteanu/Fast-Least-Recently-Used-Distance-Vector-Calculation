# Exact LRU distance vectors

Adrian Loteanu wrote the original LDV algorithm in 2013. It maintains a map
of the most recent occurrence of each key and a hierarchy of counts over
reference positions. A key can be an address, cache-line number, page or
object ID. Each input value represents one access to one key. The tool
does no alignment, filtering or address translation.

## Build and run

Use a C++14 compiler and Make on macOS or Linux. Tests also use Python 3.

```sh
make
make test
./ldv --help
printf '1 2 3 1 1 4 5 2 1\n' | ./ldv
./ldv trace.txt -o vector.txt --distances distances.txt
./ldv -f binary trace.bin
cat trace.bin | ./ldv --stream -f binary -o vector.txt
```

Omit the input path or use `-` for stdin. Text is the default. Separate
unsigned decimal or `0x` hexadecimal keys with whitespace. Leading zeros
are decimal. Binary files are packed little-endian uint64 values without
a header. For example, Python's `struct.pack("<Q", key)` produces one record.
Invalid keys, read failures and partial binary records produce a nonzero exit.

The output is one row of 32 space-separated decimal counts in ascending
bin order. The original histogram uses **one-based stack positions**.
A repeated key has position 1 plus the number of distinct other keys
since its last occurrence. Bins 0 through 30 cover positions 1, 2–3, 4–7,
8–15, and so on. Bin 31 includes first touches and finite positions of
at least 2^31. Counts sum to the number of references. For the example
above, bins 0, 1, 2 and 31 are 1, 1, 2 and 5 respectively.

`--distances FILE` writes one **zero-based reuse distance** per line in
input order. An immediate repeat is 0. Use `--one-based` for the stack
positions used by the histogram. First touches are always `inf`. To
watch results before EOF, redirect the histogram and flush each distance.

```sh
printf '1 2 3 1 1 4 5 2 1\n' | ./ldv --distances - --flush -o vector.txt
# Lines read in order: inf inf inf 2 0 inf inf 4 3
```

Use separate destinations for the trace and both outputs. Named outputs
are overwritten. A failed stream may leave a partial distance log.
Per-record flushing is slower. The histogram is emitted at EOF.

## Unknown length and memory

Stdin, pipes and text files work in one pass with no pre-scan. A named
regular binary file supplies a capacity hint from its byte length.
`--stream` skips that hint. `--reserve N` sets an initial reference
capacity for any format. Underestimates grow automatically.

The default stream starts at 4,096 positions. At capacity, the tree doubles
and copies each old level to the left half of its new level. The map stores
one position per distinct key. Given N references and U unique keys, total
time is O(N log N) under average hash table behavior and space is O(N + U).
Unknown-length input still needs growing memory. At 100 million references
the array alone occupies 1 GiB. Growth temporarily holds both arrays
(1.5 GiB at the final doubling), plus the hash table.

## Library

```cpp
#include "ldv_analysis.h"

LDVAnalysis ldv;  // or LDVAnalysis ldv(expectedReferences);
for (uint64_t key : trace) {
    uint64_t position = ldv.do_transaction(key);
    // UNSIGNED_INFINITY marks a first touch. Otherwise reuse = position - 1.
}
auto histogram = ldv.getDistanceVector();
```

Rebuild callers against this version. The transaction now returns the
stack position and the cold sentinel is UINT64_MAX. Existing callers may
ignore the return value. The original stats helpers are still available.
See [the benchmark guide](bench/README.md) for exact comparators, trace
sources and reproduction commands.

## Experimental LDV variants

The published [baseline](https://github.com/adrianloteanu/Fast-Least-Recently-Used-Distance-Vector-Calculation/commit/41b9397a78cf99b74ea0bd4d207d29dce5c01fa0)
remains the default. Choose a variant with `--algorithm NAME` before
reading a trace. All variants support `--stream`, `--reserve`, and exact
per-key output, including flushed responses before EOF.

| Name | Change from baseline |
| --- | --- |
| `baseline` | Original counter hierarchy and two full updates |
| `packed` | Store 64 active timestamps per word, count set bits at the edge |
| `pruned` | Skip the shared part of both update paths |
| `unrolled` | Issue four levels of each counter update per loop iteration |
| `packed-pruned` | Pack the leaves and skip shared counters |
| `combined` | Pack, prune and unroll |

```sh
./ldv --algorithm packed-pruned --stream -f binary trace.bin
printf '7 8 7 7\n' | ./ldv --algorithm packed --distances - -o bins.txt
```

The variants are defined in `ldv_variants.h` and implemented alongside
the original code for equivalent compiler visibility. In packed mode
the minimum capacity is 256 positions. At 100 million references the
two arrays together use 32 MiB at final capacity, excluding the map.
All methods still use space proportional to the number of references
plus the number of distinct keys. See [benchmark instructions](bench/README.md).
