#!/usr/bin/env bash
# Run from the repository root. The data directory must already contain
# twitter.bin and bert.bin from bench/README.md. Store the timing files in
# an empty output directory, separate from any Git checkout.
set -eu
data="${1:?Input directory required}"
out="${2:?New output directory required}"
test -f "$data/twitter.bin" && test -f "$data/bert.bin" || exit 1
mkdir "$out"
export MallocLargeCache=0 LDV_BENCH_GUARD=1
make crossover-test bench ldv-crossover-work
for seed in 42 123 987; do
    for width in 64 128 256 512 1024 2048 4096; do
        ./ldv-generate hot 100000000 "$width" "$seed" > "$data/hot-$width-$seed.bin"
    done
done
python3 bench/champsim.py "$data"
cd "$data"
shasum -a 256 hot-*.bin 6*.bin twitter.bin bert.bin > input-hashes.txt
cd - >/dev/null
python3 - "$data/input-hashes.txt" <<'PY'
from pathlib import Path
import sys
assert sorted(Path(sys.argv[1]).read_text().splitlines()) == sorted(
    Path('bench/results/crossover/inputs.sha256').read_text().splitlines())
PY
apps=("$data"/6*.bin "$data/twitter.bin" "$data/bert.bin")
# The historical base column used the pre-refactor kernel at 547fb06.
# Pass its executable via BASE_EXE to reproduce that layout.
python3 bench/run.py --exe "${BASE_EXE:-./ldv-bench}" --guard --crossover --runs 2 "$data"/hot-*.bin > "$out/base.csv"
for f in "$data"/hot-*.bin "${apps[@]}"; do
    ./ldv-locality < "$f" > "$out/$(basename "$f").profile"
done
for f in "$data"/hot-*-42.bin "${apps[@]}"; do
    ./ldv-crossover-work < "$f" > "$out/$(basename "$f").work"
done
python3 bench/merge_profiles.py "$out"
runner=(python3 bench/run.py --guard --crossover --wide-controls)
"${runner[@]}" --runs 6 "${apps[@]}" > "$out/apps.csv"
"${runner[@]}" --runs 2 "$data"/hot-*.bin > "$out/wide.csv"
"${CXX:-c++}" -std=c++14 -O3 -Wall -Wextra -flto bench/bench.cpp ldv_realoc.cpp -o "$out/bench-lto"
"${runner[@]}" --exe "$out/bench-lto" --runs 6 "${apps[@]}" > "$out/apps-lto.csv"
"${runner[@]}" --exe "$out/bench-lto" --runs 2 "$data"/hot-{64,512,4096}-*.bin > "$out/wide-lto.csv"
python3 bench/crossover_report.py "$out" > "$out/summary.csv"
