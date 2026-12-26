"""Validate the raw timing blocks, ordered digests and profiles, then emit per-method summaries."""
import csv
from collections import defaultdict
from pathlib import Path
from statistics import median
import sys


def read(path):
    with path.open(newline='') as f:
        return list(csv.DictReader(f))


def workload(t):
    return t.split('-')[1] if t.startswith('hot-') else t[:-4]


def table(root):
    labels = ['LDV', 'BK64', 'Fenwick64', 'BK256', 'Fenwick256']
    methods = dict(zip([k + '@12.5' for k in ['compact256-flat', 'bk-compact-flat',
                  'fenwick-compact-flat', 'bk256', 'fenwick256']], labels))
    profiles = {r['trace']: r for r in read(root / 'profiles.csv')}
    assert len(profiles) == 27
    work = read(root / 'work.csv')
    assert len(work) == 13
    for r in work:
        assert r['ldv_reads'] == r['bk256_reads']
        assert all(r[k] == profiles[r['trace']][k] for k in ('refs', 'distinct'))
    signatures = {}
    for stage in ['base', 'wide', 'apps', 'apps-lto', 'wide-lto']:
        rounds = 6 if stage.startswith('apps') else 2
        expected = labels[:3] if stage == 'base' else labels
        blocks = defaultdict(dict)
        for r in read(root / (stage + '.csv')):
            t = r['trace']
            p = profiles[t]
            assert all(p[k] == r[k] for k in ('digest', 'refs', 'distinct'))
            signature = tuple(int(r[f'bin{i}']) for i in range(32))
            assert sum(signature) == int(p['refs']) and signatures.setdefault(t, signature) == signature
            m = methods[r['method']]
            run = int(r['run'])
            block = blocks[t, run]
            assert m not in block and 1 <= run <= rounds
            block[m] = (float(r['seconds']), float(r['peak_mib']))
        traces = {t for t in profiles if t.startswith('hot-') != stage.startswith('apps')}
        if stage == 'wide-lto':
            traces = {t for t in traces if workload(t) in ('64', '512', '4096')}
        assert set(blocks) == {(t, r) for t in traces for r in range(1, rounds + 1)}
        by_workload = defaultdict(list)
        for (t, run), block in blocks.items():
            assert set(block) == set(expected)
            if run % 2 == 0:
                assert list(block) == list(reversed(blocks[t, run - 1]))
            by_workload[workload(t)].append((t, block))
        for name, sample in sorted(by_workload.items(), key=lambda it: it[0].zfill(5)):
            assert len(sample) == 6
            if not stage.startswith('apps'):
                assert {int(t.split('-')[2][:-4]) for t, _ in sample} == {42, 123, 987}
                assert all(int(profiles[t]['refs']) == 100000000 for t, _ in sample)
            for m in expected:
                elapsed = [b[m][0] for _, b in sample]
                ratios = [b[m][0] / b['LDV'][0] for _, b in sample]
                yield dict(stage=stage, workload=name, method=m, n=len(sample),
                           refs=profiles[sample[0][0]]['refs'],
                           p50=median(int(profiles[t]['p50']) for t, _ in sample),
                           p95=median(int(profiles[t]['p95']) for t, _ in sample),
                           median_s=round(median(elapsed), 7), min_s=min(elapsed), max_s=max(elapsed),
                           peak_mib=max(b[m][1] for _, b in sample),
                           paired_ldv_throughput_pct=round(100 * (median(ratios) - 1), 3),
                           ldv_wins=sum(x > 1 for x in ratios),
                           min_ratio=round(min(ratios), 5), max_ratio=round(max(ratios), 5))


if __name__ == '__main__':
    rows = list(table(Path(sys.argv[1])))
    out = csv.DictWriter(sys.stdout, fieldnames=rows[0].keys(), lineterminator='\n')
    out.writeheader()
    out.writerows(rows)
