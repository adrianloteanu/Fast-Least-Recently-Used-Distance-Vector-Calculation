"""Run each measurement in a fresh process, saving raw CSV to stdout."""
import argparse
import csv
import os
import re
import time
import pathlib
import random
import subprocess
import sys

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("traces", nargs="+", type=pathlib.Path)
parser.add_argument("--exe", default="./ldv-bench")
parser.add_argument("--variants", action="store_true", help="include five streaming LDV variants")
parser.add_argument("--focus", action="store_true", help="compare streaming LDV kernels with BK and online Fenwick")
parser.add_argument("--aligned", action="store_true", help="test aligned scans and matched controls")
parser.add_argument("--maps", action="store_true", help="compare four kernels with standard and flat maps")
parser.add_argument("--wide-controls", action="store_true", help="add matched 256-position controls to --crossover")
parser.add_argument("--crossover", action="store_true", help="balanced paired blocks at 12.5%")
parser.add_argument("--sweep", action="store_true", help="compare off, 12.5, 25, 50 and 75 percent occupancy")
parser.add_argument("--matched", action="store_true", help="pair streaming LDV, BK and packed Fenwick with compaction off and on")
parser.add_argument("--events", action="store_true", help="measure individual growth and compaction events")
parser.add_argument("--splay", action="store_true")
parser.add_argument("--runs", type=int, default=3)
parser.add_argument("--iaf", action="store_true", help="also run ./ldv-iaf after the other measurements")
parser.add_argument("--guard", action="store_true", help="check memory and request user-initiated QoS on macOS")
args = parser.parse_args()
if sum((args.focus, args.variants, args.aligned, args.maps, args.matched, args.sweep, args.crossover)) > 1:
    parser.error("choose one of --focus, --variants, --aligned, --maps, --matched, --sweep or --crossover")
if args.events and (args.focus or args.variants or args.aligned or args.maps or args.iaf or args.splay):
    parser.error("--events is a separate diagnostic replay")
if args.guard:
    os.environ["LDV_BENCH_GUARD"] = "1"
    if sys.platform == "darwin":
        # Avoid retaining freed large arrays across successive doublings.
        os.environ["MallocLargeCache"] = "0"
if args.runs < 1:
    parser.error("--runs must be positive")
methods = ["ldv", "stream", "bk", "fenwick", "online"]
if args.variants:
    methods.extend(["packed", "pruned", "unrolled", "packed-pruned", "combined"])
if args.focus:
    methods = ["combined", "bk", "online", "scan", "fused", "suffix", "deferred", "adjacent",
               "flat", "bk-flat", "online-flat", "combined-sized"]
if args.aligned:
    methods = ["scan", "parent", "narrow", "wide", "neon", "neon256", "compact", "compact256",
               "bk", "online", "fenwick", "flat", "bk-flat", "online-flat"]
if args.maps:
    methods = ["neon256", "neon256-flat", "adjacent", "flat", "bk", "bk-flat",
               "online", "online-flat", "compact256", "fenwick"]
if args.matched:
    methods = ["neon256-flat", "compact256-flat", "bk-stream-flat", "bk-compact-flat",
               "fenwick-stream-flat", "fenwick-compact-flat"]
if args.sweep:
    methods = ["neon256-flat", "bk-stream-flat", "fenwick-stream-flat"]
    for base in ["compact256-flat", "bk-compact-flat", "fenwick-compact-flat"]:
        methods.extend(f"{base}@{p}" for p in ("12.5", "25", "50", "75"))
if args.wide_controls and not args.crossover:
    parser.error("--wide-controls requires --crossover")
if args.crossover:
    if args.events or args.splay or args.iaf or args.runs % 2:
        parser.error("crossover requires even runs and standalone timing")
    methods = ["compact256-flat@12.5", "bk-compact-flat@12.5", "fenwick-compact-flat@12.5"]
    if args.wide_controls:
        methods.extend(["bk256@12.5", "fenwick256@12.5"])
if args.splay:
    methods.append("splay")
out = csv.writer(sys.stdout, lineterminator="\n")
if args.events:
    if not (args.matched or args.sweep):
        methods = ["parent", "neon256", "compact", "compact256"]
    out.writerow(["trace", "run", "method", "ref", "kind", "capacity", "us", "digest"])
else:
    out.writerow(["trace", "run", "method", "refs", "distinct", "seconds",
                  "peak_mib", "digest"] + [f"bin{i}" for i in range(32)])
reference = {}
rng = random.Random(42)


def measure(path, run, name):
    if args.guard and sys.platform == "darwin":
        for _ in range(30):
            status = subprocess.check_output(["/usr/bin/memory_pressure", "-Q"], text=True)
            free = re.search(r"free percentage: (\d+)%", status)
            if free and int(free[1]) >= 30:
                break
            time.sleep(2)
        else:
            raise SystemExit("insufficient memory headroom")
    command = ["./ldv-iaf"] if name == "iaf" else [args.exe, name]
    if args.events:
        command = ["./ldv-events", name]
    with path.open("rb") as f:
        raw = subprocess.check_output(command, stdin=f, text=True)
    if args.events:
        rows = list(csv.reader(raw.splitlines()))
        count, kind, capacity, checksum = rows.pop()
        if (kind != "end" or int(count) * 8 != path.stat().st_size
                or digest.setdefault(path, checksum) != checksum):
            raise SystemExit(f"event replay mismatch on {path} with {name}")
        for event in rows:
            out.writerow([path.name, run, name] + event + [checksum])
        sys.stdout.flush()
        print(path.name, run, name, len(rows), "events", capacity, "slots", file=sys.stderr)
        return
    row = raw.strip().split(",")
    signature = row[1:3] + row[6:]
    if (len(row) != 38 or row[0] != name or int(row[1]) * 8 != path.stat().st_size
            or sum(map(int, row[6:])) != int(row[1])
            or reference.setdefault(path, signature) != signature
            or (name != "iaf" and digest.setdefault(path, row[5]) != row[5])):
        raise SystemExit(f"result mismatch on {path} with {name}")
    out.writerow([path.name, run] + row)
    sys.stdout.flush()
    print(path.name, run, name, row[3], row[4], file=sys.stderr, flush=True)


digest = {}
orders = {}
paths = list(args.traces)
for run in range(1, args.runs + 1):
    if args.crossover:
        rng.shuffle(paths)
    for path in paths:
        if args.crossover:
            if run % 2:
                orders[path] = rng.sample(methods, len(methods))
            else:
                orders[path].reverse()
            methods = orders[path][:]
        else:
            rng.shuffle(methods)
        for name in methods:
            measure(path, run, name)
if args.iaf:
    for run in range(1, args.runs + 1):
        for path in args.traces:
            measure(path, run, "iaf")
