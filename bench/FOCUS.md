# Investigating the streaming performance gap

The `--focus` suite compares the published `combined` implementation from
[5898c52](https://github.com/adrianloteanu/Fast-Least-Recently-Used-Distance-Vector-Calculation/commit/5898c52dbc9021eb86dd774e3a4191cf201989de)
with six opt-in experiments, packed Bennett–Kruskal and packed online
Fenwick. Every new mode accepts `--stream`, capacity hints and per-access
distance output. In the benchmark, all six start at 4,096 positions
without inspecting the input length. The CLI default stays `baseline`.

## Reproduce the comparison

Prepare the four inputs as described in [the benchmark guide](README.md).
Use the same `DATA` directory. Build and test before starting any timed work.

```sh
make test bench ldv-work
python3 bench/run.py --focus --guard --runs 5 \
  "$DATA/local.bin" "$DATA/uniform.bin" "$DATA/twitter.bin" "$DATA/bert.bin" \
  > "$DATA/focus.csv"
```

Leave the machine idle while the runner executes. Each child handles one
method on one input and exits before the next launches. A seeded shuffle
varies the order. The runner compares the record count, first touches,
32 bins and an order-sensitive digest. The optional guard checks process
memory, the Mac's memory pressure and user-initiated QoS as detailed in
the guide. The guard does not impose a hard allocation limit.

## What changes

* `combined-sized` is the published combined LDV with a capacity hint.
  Compare against `combined` to estimate growth overhead.
* `scan` is a single change to the general query in `LDVCombined`.
  The old partial pair has already been counted. At even word index
  `first > 0`, the largest aligned span has size `s = first & -first`.
  Add the counter at `(N + first) / s - 2` using a shift, then advance by
  `s`. The disjoint spans cover the remaining suffix. Any overhang
  contains only zeros because the current reference is inserted after
  the query. This property applies to the current end of the stream.
  The scan is unsuitable for arbitrary historical subranges.
* `fused` uses a Bennett–Kruskal-style leaf-to-ancestor walk with
  128-position blocks and a growing tree. Each step reads a newer sibling
  when appropriate before changing the two path counts. At growth the old
  root total is reconstructed from its two child counts.
* `suffix` stores just right-child counts in a mirrored binary indexed
  tree. The right child starting at block j covers lowbit(j) blocks.
  This layout needs no level relocation on growth. A repeat modifies
  only right ancestors below the common ancestor.
* `deferred` is a hybrid with a Fenwick tree over finished 128-position
  blocks. It closes the last block before the next begins. The active
  block needs no aggregate writes on insertion. For an old block,
  subtract all older live positions from the total number of distinct
  keys to obtain the old key's one-based rank. Repeats in the active
  block need only a bitmap suffix.
* `adjacent` adds a shortcut when the old reference falls in the preceding
  block. Count its suffix and the live bits in the current block. The
  deletion still updates the closed-block tree.
* `flat` uses the same kernel as `adjacent` with a linear-probing map of
  key and last position. The empty marker is a position, so the full
  uint64 key range is usable. Capacity doubles before load exceeds two
  thirds. The benchmark applies the identical table to `online-flat` and
  `bk-flat` for comparison. Address distribution affects probing and
  high-cardinality inputs can require more memory during rehashing.

`scan` keeps the original update and histogram routines. Other experimental
kernels share a header-defined driver and use a leading-zero count to
select the bucket. Differences between those kernels and `combined` can
include inlining and bucket calculation effects. The benchmark-only
methods `bk` and `bk-flat` use the known file length. The two online
Fenwick methods grow without a hint.

## Work accounting

Run the separate index replay outside of the timed suite.

```sh
for t in local uniform twitter bert; do
    printf '%s,' "$t"
    MallocLargeCache=0 LDV_BENCH_GUARD=1 ./ldv-work < "$DATA/$t.bin"
done
```

The output columns, including the printed name, are

```text
trace,refs,cold,same128,next128,interval,ldv_writes,bk_writes,fenwick_prefix_reads,fenwick_writes,deferred_prefix_reads,deferred_writes,adjacent_prefix_reads,suffix_writes,suffix_reads
```

These are **logical operation counts** computed by replaying the index
paths. They exclude map operations, bitmap edits, copies on growth,
and reads used to build completed blocks. Writes include appending
new counters. For example, on a repeat the combined LDV writes twice
the bit length of the XOR of the old and current 128-position block
indices. Bennett–Kruskal uses 64-position blocks. A packed Fenwick
prefix walk performs one read per set bit of the old block index.
The replay counts no hardware cache misses, branch misses or cycles.

To inspect compiler output with the benchmark optimization level, run

```sh
c++ -std=c++14 -O3 -S ldv_realoc.cpp -o "$DATA/ldv.s"
c++ -std=c++14 -O3 -S bench/bench.cpp -o "$DATA/bench.s"
```

Compare `calculateIntervalDistance`, the `combined` and `scan` transaction
loops, and the Fenwick/Bennett–Kruskal loops. Instruction selection
depends on the CPU, compiler version and flags.
