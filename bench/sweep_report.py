"""Validate sweep replays and write one summary row per trace, index and threshold."""
import csv
import math
import statistics
import sys
from collections import defaultdict

PAIRS = [
    ("LDV", "neon256-flat", "compact256-flat"),
    ("BK", "bk-stream-flat", "bk-compact-flat"),
    ("Fenwick", "fenwick-stream-flat", "fenwick-compact-flat"),
]
LIMITS = ["off", "12.5", "25", "50", "75"]
METHODS = {}
for label, base, compact in PAIRS:
    METHODS[base] = label, "off"
    for pct in LIMITS[1:]:
        METHODS[f"{compact}@{pct}"] = label, pct


def rows(path):
    with open(path, newline="") as f:
        yield from csv.DictReader(f)


def check(ok, msg):
    if not ok:
        raise ValueError(msg)


def summarize(trials, events, locality):
    profiles = {}
    for r in rows(locality):
        check(r["trace"] not in profiles, "duplicate profile")
        profiles[r["trace"]] = r
    samples = defaultdict(dict)
    hist = {}
    for r in rows(trials):
        t, m, run = r["trace"], r["method"], int(r["run"])
        check(m in METHODS and t in profiles and r["digest"], "invalid timing")
        profile = profiles[t]
        for k in ["refs", "distinct", "digest"]:
            check(r[k] == profile[k], f"mismatch for {m} on {t}, field {k}")
        bins = tuple(int(r[f"bin{i}"]) for i in range(32))
        check(sum(bins) == int(r["refs"]) and hist.setdefault(t, bins) == bins,
              f"bin mismatch on {t} for {m}")
        # The bins use one-based stack position and the profile is zero-based.
        for b in [6, 8, 12, 16]:
            low = sum(bins[:b])
            count = int(profile[f"lt{1 << b}"])
            check(low <= count <= low + bins[b], f"profile mismatch on {t}")
        check(run not in samples[t, m], f"duplicate trial for {m} on {t}")
        samples[t, m][run] = float(r["seconds"]), float(r["peak_mib"])
    check(samples and set(profiles) == set(hist), "missing input or empty suite")
    repeats = len(next(iter(samples.values())))
    order = defaultdict(list)
    durations = defaultdict(list)
    for r in rows(events):
        t, m, k = r["trace"], r["method"], r["kind"]
        check(t in profiles and m in METHODS and r["run"] == "1", "unexpected event")
        check(profiles[t]["digest"] == r["digest"], "event digest mismatch")
        check(k in ("compact", "grow"), "invalid maintenance type")
        order[t, m].append((int(r["ref"]), k, int(r["capacity"])))
        durations[t, m, k].append(float(r["us"]))
    common = {}
    for t, p in profiles.items():
        total = int(p["refs"])
        for m, (label, limit) in METHODS.items():
            trials_for_method = samples[t, m]
            check(set(trials_for_method) == set(range(1, repeats + 1)),
                  f"incomplete trials for {m} on {t}")
            times, peaks = zip(*trials_for_method.values())
            median = statistics.median(times)
            seq = order[t, m]
            check(common.setdefault((t, limit), seq) == seq,
                  f"schedule mismatch on {t} for {limit}")
            capacity, previous, kind = 4096, 0, "start"
            for ref, event, size in seq:
                check(previous < ref <= total, "event order")
                if kind == "start":
                    check(ref == capacity + 1, "unexpected first boundary")
                elif kind == "grow":
                    check(ref == previous + capacity // 2, "unexpected reference after growth")
                else:
                    live = capacity - (ref - previous)
                    check(0 < live <= int(p["distinct"]) and live <= capacity * float(limit) / 100,
                          "inconsistent compacted population")
                check(event != "compact" or limit != "off", "unexpected repack")
                if event == "grow":
                    capacity *= 2
                check(size == capacity, "invalid growth")
                previous, kind = ref, event
            if kind == "start":
                check(total <= capacity, "missing events")
            elif kind == "grow":
                check(total < previous + capacity // 2, "missing growth boundary")
            else:
                check(total < previous + capacity, "missing compaction boundary")
            base = next(b for name, b, _ in PAIRS if name == label)
            control = samples[t, base]
            baseline = statistics.median(a for a, b in control.values())
            v = sorted(durations[t, m, "compact"])
            g = durations[t, m, "grow"]
            yield dict(trace=t, algorithm=label, threshold_pct=limit, method=m, runs=repeats,
                       refs=total, distinct=p["distinct"], median_s=median,
                       min_s=min(times), max_s=max(times), max_peak_mib=max(peaks),
                       median_peak_mib=statistics.median(peaks),
                       elapsed_change_pct=round(100 * (median / baseline - 1), 3),
                       paired_median_change_pct=round(statistics.median(
                           (trials_for_method[i][0] / control[i][0] - 1) * 100 for i in control), 3),
                       faster_rounds=sum(trials_for_method[i][0] < control[i][0] for i in control),
                       final_slots=capacity, growths=len(g), repacks=len(v),
                       total_repack_ms=round(sum(v) / 1000, 3),
                       median_repack_us=statistics.median(v) if v else "",
                       p95_repack_us=v[math.ceil(.95 * len(v)) - 1] if v else "",
                       max_repack_us=max(v, default=""), max_grow_us=max(g, default=""))


if __name__ == "__main__":
    if len(sys.argv) != 4:
        raise SystemExit("usage: python3 bench/sweep_report.py trials.csv events.csv locality.csv")
    table = list(summarize(*sys.argv[1:]))
    out = csv.DictWriter(sys.stdout, fieldnames=list(table[0]), lineterminator="\n")
    out.writeheader()
    out.writerows(table)
