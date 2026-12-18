#!/usr/bin/env python3
"""Summarize the paired static-PaC vs KPR campaign (results/raw_static_pac).

For every instance it takes the median wall-clock time over the repetitions
of each algorithm, checks that the two sequence hashes coincide, and reports,
per test bed and size, the number of instances, the median times, the
geometric mean of the per-instance ratio static PaC / KPR, its range, and the
number of instances on which static PaC is faster. Writes
results/processed/static_pac_vs_kpr.csv and prints Markdown tables.
"""
import csv
import glob
import math
import pathlib
import re
import statistics
import sys
from collections import defaultdict

ROOT = pathlib.Path(__file__).resolve().parent.parent
RAW = ROOT / "results" / "raw_static_pac"
OUT = ROOT / "results" / "processed" / "static_pac_vs_kpr.csv"

BEDS = [("B mixed forests", "static_pac_campaign_b", "gen"),
        ("C mixed forests", "static_pac_campaign_c", "gen"),
        ("D paths", "static_pac_campaign_d_path", "path"),
        ("D binary trees", "static_pac_campaign_d_binary", "binary"),
        ("D stars", "static_pac_campaign_d_star", "star"),
        ("E in-forests", "static_pac_campaign_e_in", "in"),
        ("E out-forests", "static_pac_campaign_e_out", "out")]


def main() -> int:
    times = defaultdict(list)
    hashes = defaultdict(set)
    failures = 0
    for path in sorted(glob.glob(str(RAW / "*.csv"))):
        if path.endswith(".failures.csv"):
            with open(path) as handle:
                failures += sum(1 for _ in csv.DictReader(handle))
            continue
        with open(path) as handle:
            for row in csv.DictReader(handle):
                key = (row["campaign_id"], row["instance"])
                times[key + (row["algorithm"],)].append(int(row["elapsed_ns"]) / 1e6)
                hashes[key].add(row["sequence_hash"])
    mismatched = [k for k, h in hashes.items() if len(h) != 1]
    groups = defaultdict(list)
    for (cid, inst) in hashes:
        s, k = times.get((cid, inst, "static_pac")), times.get((cid, inst, "kpr"))
        if not s or not k:
            continue
        n = int(re.search(r"_n(\d+)_", inst).group(1))
        groups[(cid, n)].append((statistics.median(s), statistics.median(k)))
    rows = []
    for label, cid, _ in BEDS:
        for (c, n) in sorted(k for k in groups if k[0] == cid):
            pairs = groups[(c, n)]
            ratios = [a / b for a, b in pairs]
            rows.append({
                "test_bed": label, "n": n, "instances": len(pairs),
                "static_pac_median_ms": round(statistics.median(a for a, _ in pairs), 3),
                "kpr_median_ms": round(statistics.median(b for _, b in pairs), 3),
                "ratio_geomean": round(math.exp(statistics.fmean(math.log(r) for r in ratios)), 2),
                "ratio_min": round(min(ratios), 2), "ratio_max": round(max(ratios), 2),
                "static_pac_faster": sum(r < 1 for r in ratios)})
    OUT.parent.mkdir(parents=True, exist_ok=True)
    with open(OUT, "w", newline="") as handle:
        writer = csv.DictWriter(handle, fieldnames=list(rows[0]))
        writer.writeheader()
        writer.writerows(rows)
    total = sum(r["instances"] for r in rows)
    faster = sum(r["static_pac_faster"] for r in rows)
    print(f"instances: {total}; timed runs: {sum(len(v) for v in times.values())}; "
          f"failure rows: {failures}; hash mismatches: {len(mismatched)}; static PaC faster on {faster}")
    print()
    print("| test bed | $n$ | inst. | static PaC (ms) | KPR (ms) | ratio (geo. mean) | range | static PaC faster |")
    print("|---|---:|---:|---:|---:|---:|---:|---:|")
    for r in rows:
        print(f"| {r['test_bed']} | {r['n']:,} | {r['instances']} | {r['static_pac_median_ms']:.2f} | "
              f"{r['kpr_median_ms']:.2f} | {r['ratio_geomean']:.2f} | {r['ratio_min']:.2f}–{r['ratio_max']:.2f} | "
              f"{r['static_pac_faster']} |")
    return 1 if mismatched else 0


if __name__ == "__main__":
    sys.exit(main())
