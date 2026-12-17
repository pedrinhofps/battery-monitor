#!/usr/bin/env python3
"""Summarize per-process series and time-aligned sums. No interpolation."""
from collections import defaultdict
import csv
import json
from pathlib import Path
from statistics import median
import sys

root = Path(sys.argv[1])
writer = csv.writer(sys.stdout, lineterminator="\n")
writer.writerow("run phase role n span_s rss_med_mib pss_med_mib pss_peak_mib private_med_mib delta_pss_kib delta_private_kib cpu_s cpu_pct threads_min threads_max fds_min fds_max".split())
for filename in sorted(root.glob("*.csv")):
    if not filename.with_suffix(".json").exists():
        continue
    meta = json.loads(filename.with_suffix(".json").read_text())
    hz = meta[0]["hz"]
    groups = defaultdict(lambda: defaultdict(list))
    with filename.open() as raw:
        for phase, role, t, *values in list(csv.reader(raw))[1:]:
            groups[phase][role].append([float(t), *map(int, values)])
    for phase, roles in groups.items():
        if len(roles) > 1:
            combined = []
            for pair in zip(*roles.values(), strict=True):
                columns = list(zip(*pair))
                assert max(columns[0])-min(columns[0]) < .5
                combined.append([min(columns[0]), *map(sum, columns[1:])])
            roles["total"] = combined
        for role, rows in roles.items():
            t, rss, pss, private, ticks, threads, fds = zip(*rows)
            span = t[-1]-t[0]
            cpu = (ticks[-1]-ticks[0])/hz
            writer.writerow([filename.stem, phase, role, len(rows), round(span, 3),
                             *(round(x/1024, 3) for x in (median(rss),median(pss),max(pss),median(private))),
                             pss[-1]-pss[0], private[-1]-private[0], round(cpu, 3),
                             round(cpu*100/span, 4), min(threads), max(threads), min(fds), max(fds)])
