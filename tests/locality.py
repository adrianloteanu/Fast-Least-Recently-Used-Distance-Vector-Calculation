"""Cross-check the zero-based profile and nearest-rank quantiles."""
import csv
import random
import struct
import subprocess
import sys


def check(keys):
    stack, distances = [], []
    for key in keys:
        if key in stack:
            distances.append(stack.index(key))
            stack.remove(key)
        stack.insert(0, key)
    distances.sort()
    data = b"".join(struct.pack("<Q", k) for k in keys)
    out = subprocess.check_output([sys.argv[1]], input=data).decode()
    row, = csv.DictReader(out.splitlines())
    assert int(row["refs"]) == len(keys)
    assert int(row["distinct"]) == len(stack)
    for bound in (64, 256, 4096, 65536, 1000000):
        assert int(row[f"lt{bound}"]) == sum(d < bound for d in distances)
    for k, p in zip(["p50", "p90", "p95", "p99", "p999", "max"], [500, 900, 950, 990, 999, 1000]):
        rank = (p * len(distances) + 999) // 1000
        assert row[k] == (str(distances[rank - 1]) if rank else "")


check([])
check([1, 2, 3])
check([1, 1, 1])
check([1, 2, 2, 3, 1])
for size in [64, 65, 256, 257, 4097]:
    check(list(range(size)) + [0])
rng = random.Random(42)
check([rng.randrange(900) for _ in range(16385)])
print("Locality quantiles and strict distance bounds passed")
