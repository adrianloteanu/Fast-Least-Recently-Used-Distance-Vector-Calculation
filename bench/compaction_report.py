"""Summarize the matched throughput and separate maintenance replays."""
from collections import defaultdict
import csv
import math
import statistics
import sys

pairs = [
    ("LDV NEON 256", "neon256-flat", "compact256-flat"),
    ("Bennett–Kruskal", "bk-stream-flat", "bk-compact-flat"),
    ("Packed Fenwick", "fenwick-stream-flat", "fenwick-compact-flat"),
]
methods = {m: name + (" · on" if flag else " · off")
           for name, a, b in pairs for flag, m in enumerate((a, b))}
labels = {"local.bin": "Hot set", "uniform.bin": "Uniform",
          "twitter.bin": "Twitter", "bert.bin": "BERT"}


def rows(path):
    with open(path, newline="") as f:
        yield from csv.DictReader(f)


def check(condition, msg):
    if not condition:
        raise ValueError(msg)


def load(trials, events):
    sig, times, peak, schedule = {}, defaultdict(dict), defaultdict(list), {}
    by_event = defaultdict(list)
    for r in rows(trials):
        t, m, n = r["trace"], r["method"], int(r["run"])
        s = (int(r["refs"]), int(r["distinct"]), r["digest"],
             tuple(int(r[f"bin{i}"]) for i in range(32)))
        check(s[2] and sum(s[3]) == s[0] and sig.setdefault(t, s) == s,
              f"invalid or inconsistent signature on {t}")
        check(m in methods and n not in times[t, m], f"unexpected method or duplicate on {t}")
        times[t, m][n] = float(r["seconds"])
        peak[t, m].append(float(r["peak_mib"]))
    check(times, "empty trials")
    n = len(next(iter(times.values())))
    for t in sig:
        for m in methods:
            check(set(times[t, m]) == set(range(1, n + 1)), f"missing run for {m} on {t}")
    for r in rows(events):
        t, m, k = r["trace"], r["method"], r["kind"]
        check(m in methods and t in sig and r["run"] == "1" and r["digest"] == sig[t][2],
              f"unexpected event or digest on {t} for {m}")
        check(k in ("grow", "compact"), "invalid event")
        schedule.setdefault((t, m), []).append((int(r["ref"]), k, int(r["capacity"])))
        by_event[t, m, k].append(float(r["us"]))
    for t in sig:
        for flag in (0, 1):
            common = None
            for pair in pairs:
                m = pair[1 + flag]
                seq = schedule.get((t, m), [])
                check(common is None or seq == common, f"boundary mismatch on {t} for {m}")
                common = seq
                capacity, last = 4096, 0
                check(bool(seq) == (sig[t][0] > capacity), f"incomplete events on {t}")
                for ref, kind, size in seq:
                    check(last < ref <= sig[t][0], "event order")
                    check(flag or kind == "grow", "unexpected compaction")
                    if kind == "grow":
                        capacity *= 2
                    check(size == capacity, "capacity mismatch")
                    last = ref
    return sig, times, peak, by_event, schedule


def table(head, body):
    print("| " + " | ".join(head) + " |")
    print("|:--|" + "--:|" * (len(head) - 1))
    for r in body:
        print("| " + " | ".join(r) + " |")
    print()


def report(trials, events):
    sig, times, peak, by_event, schedule = load(trials, events)
    names = [labels.get(t, t) for t in sig]
    med = {k: statistics.median(x.values()) for k, x in times.items()}
    mem = {k: max(x) for k, x in peak.items()}
    print("## Median time in seconds / maximum peak RSS in MiB\n")
    table(["Algorithm · compaction"] + names,
          [[label] + [f"{med[t,m]:.4f} / {mem[t,m]:.1f}" for t in sig]
           for m, label in methods.items()])
    print("## Change with compaction in elapsed time / peak RSS\n")
    print("Negative values indicate reductions relative to the same algorithm with compaction off.\n")
    def delta(t, a, b):
        changes = [round((v[t,b] / v[t,a] - 1) * 100, 1) for v in (med, mem)]
        return " / ".join(f"{x:+.1f}%" if x else "0.0%" for x in changes)
    table(["Algorithm"] + names, [[label] + [delta(t, a, b) for t in sig] for label, a, b in pairs])
    print("## Observed time ranges in seconds\n")
    table(["Algorithm · compaction"] + names,
          [[label] + [f"{min(times[t,m].values()):.4f}–{max(times[t,m].values()):.4f}" for t in sig]
           for m, label in methods.items()])
    print("## Maintenance transactions in one separate replay\n")
    body = []
    for t in sig:
        for m, label in methods.items():
            for k in ["grow", "compact"]:
                v = sorted(by_event[t, m, k])
                if not v:
                    continue
                body.append([labels.get(t,t), label, k, str(len(v)), f"{schedule[t,m][-1][2]:,}",
                             f"{statistics.median(v):,.1f}", f"{v[math.ceil(len(v)*.95)-1]:,.1f}",
                             f"{max(v):,.1f}", f"{sum(v)/1000:,.2f}"])
    table(["Trace","Method","Event","Count","Final slots","Median µs","P95 µs","Max µs","Sum ms"],body)


if __name__ == "__main__":
    if len(sys.argv) != 3:
        raise SystemExit("usage: python3 bench/compaction_report.py trials.csv events.csv")
    report(*sys.argv[1:])
