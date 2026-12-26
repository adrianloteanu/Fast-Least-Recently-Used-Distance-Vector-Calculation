"""Tabulate --maps trials as Markdown. Usage: python3 bench/map_report.py maps.csv"""
import csv
import statistics
import sys
from collections import defaultdict

names = {
    "neon256-flat": "LDV NEON 256 · flat",
    "neon256": "LDV NEON 256 · standard",
    "compact256": "LDV compact 256 · standard",
    "flat": "Adjacent hybrid · flat",
    "adjacent": "Adjacent hybrid · standard",
    "bk-flat": "Bennett–Kruskal · flat",
    "bk": "Bennett–Kruskal · standard",
    "online-flat": "Packed online Fenwick · flat",
    "online": "Packed online Fenwick · standard",
    "fenwick": "Pre-sized Fenwick · standard",
    "splay": "libCacheSim splay adapter",
    "iaf": "Serial Increment-and-Freeze",
}
titles = {"local.bin": "Hot set", "uniform.bin": "Uniform", "twitter.bin": "Twitter",
          "bert.bin": "BERT"}
pairs = [("neon256-flat", "neon256"), ("flat", "adjacent"),
         ("bk-flat", "bk"), ("online-flat", "online")]


def load(path):
    samples = defaultdict(dict)
    traces = {}
    methods = set()
    digests = {}
    with open(path, newline="") as f:
        for row in csv.DictReader(f):
            t, m, n = row["trace"], row["method"], int(row["run"])
            bins = tuple(int(row[f"bin{i}"]) for i in range(32))
            signature = (int(row["refs"]), int(row["distinct"]), bins)
            if sum(bins) != signature[0] or traces.setdefault(t, signature) != signature:
                raise ValueError(f"mismatched counts for {m} on {t}")
            if m != "iaf":
                digest = row["digest"]
                if not digest or digests.setdefault(t, digest) != digest:
                    raise ValueError(f"mismatched digest for {m} on {t}")
            if m not in names or n in samples[t, m]:
                raise ValueError(f"unknown or duplicate method {m} on {t}, run {n}")
            samples[t, m][n] = (float(row["seconds"]), float(row["peak_mib"]))
            methods.add(m)
    if not set(names).difference({"splay", "iaf"}).issubset(methods):
        raise ValueError("expected a --maps CSV")
    runs = set(next(iter(samples.values())))
    if runs != set(range(1, len(runs) + 1)) or any(
            set(samples[t, m]) != runs for t in traces for m in methods):
        raise ValueError("incomplete runs")
    return samples, list(traces), [m for m in names if m in methods], len(runs)


def stats(samples, trace, method):
    times, peaks = zip(*samples[trace, method].values())
    return statistics.median(times), max(peaks), min(times), max(times)


def table(label, traces, rows):
    print("| " + " | ".join([label] + [titles.get(t, t) for t in traces]) + " |")
    print("|:--|" + "--:|" * len(traces))
    for name, cells in rows:
        print("| " + " | ".join([name] + cells) + " |")
    print()


def report(path):
    samples, traces, methods, runs = load(path)
    values = {(t, m): stats(samples, t, m) for t in traces for m in methods}
    print(f"Median elapsed seconds / maximum peak RSS in MiB across {runs} runs. "
          "Lower is better for both. Bold marks the lowest median time per trace.\n")

    def cell(t, m):
        time, peak = values[t, m][:2]
        mark = "**" if time == min(values[t, a][0] for a in methods) else ""
        return f"{mark}{time:.4f}{mark} / {peak:.1f}"

    table("Method", traces, [(names[m], [cell(t, m) for t in traces]) for m in methods])
    print("### Effect of replacing the standard map with the flat map\n")
    print("Change in median time (%) / change in maximum peak RSS (MiB). "
          "Negative values indicate reductions.\n")

    def change(t, flat, standard):
        a, b = values[t, flat], values[t, standard]
        delta = round(a[1] - b[1], 1)
        memory = f"{delta:+.1f}" if delta else "0.0"
        return f"{100 * (a[0] / b[0] - 1):+.1f}% / {memory}"

    table("Kernel", traces, [(names[a].split(" ·")[0], [change(t, a, b) for t in traces])
                             for a, b in pairs])
    print("### Observed elapsed time ranges in seconds\n")
    table("Method", traces, [(names[m], [f"{values[t, m][2]:.4f}–{values[t, m][3]:.4f}"
                                         for t in traces]) for m in methods])


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit(__doc__)
    report(sys.argv[1])
