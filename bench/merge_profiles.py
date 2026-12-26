"""Collect one diagnostic row per input and verify the logical read counts."""
import csv
from pathlib import Path
import sys

root = Path(sys.argv[1])
for tag, label in [('profile', 'profiles'), ('work', 'work')]:
    rows = []
    for name in sorted(root.glob('*.bin.' + tag)):
        with name.open() as f:
            item, = csv.DictReader(f)
        if tag == 'work':
            assert item['ldv_reads'] == item['bk256_reads']
        rows.append(dict(trace=name.stem, **item))
    with (root / (label + '.csv')).open('w') as f:
        writer = csv.DictWriter(f, fieldnames=rows[0].keys(), lineterminator='\n')
        writer.writeheader()
        writer.writerows(rows)
