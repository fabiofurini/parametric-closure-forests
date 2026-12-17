#!/usr/bin/env python3
"""Summary of the December 2026 HIPaC/HOPaC/HPaC campaign.

Reads results/raw_specialized/specialized_campaign_<set>_{new,old_v040}_*.csv
(written by tools/run_specialized_campaign.sh). For every instance set and
size n it prints the geometric mean over instances of the median time (ms) of
KPR, of every new algorithm and of the v0.4.0 algorithm; the geometric mean
of the per-instance ratios algorithm/KPR (paired: same process, same
repetitions); the ratio v0.4.0/new; and the number of instances on which each
new algorithm is faster than KPR.

It checks that every algorithm returns the same layer sequence
(sequence_hash) as KPR on every instance, and that no run failed. Missing
runs are reported, except the ones the protocol skips (HPaC and v0.4.0 HPaC
on stars with n > 20,000).

Usage: tools/analyze_specialized_campaign.py [--markdown]
Exit status 1 if any mismatch, failure or unexpected missing run is found.
"""
import collections
import csv
import glob
import math
import statistics
import sys

RAW = "results/raw_specialized"

SETS = [
    # set, new algorithms (besides KPR), old algorithm, label
    ("e_in", ["hipac", "hipac_local"], "hipac", "Campaign E, in-forests"),
    ("e_out", ["hopac", "hopac_local"], "hopac", "Campaign E, out-forests"),
    ("b", ["hpac", "hpac_pd"], "hpac", "Campaign B (mixed forests)"),
    ("c", ["hpac", "hpac_pd"], "hpac", "Campaign C (mixed forests)"),
    ("d_path", ["hpac", "hpac_pd"], "hpac", "Campaign D, paths"),
    ("d_binary", ["hpac", "hpac_pd"], "hpac", "Campaign D, binary trees"),
    ("d_star", ["hpac", "hpac_pd"], "hpac", "Campaign D, stars"),
]
NAMES = {"hipac": "HIPaC", "hipac_local": "HIPaC-local", "hopac": "HOPaC",
         "hopac_local": "HOPaC-local", "hpac": "HPaC", "hpac_pd": "HPaC-PD", "kpr": "KPR"}


def load(pattern):
    times = collections.defaultdict(list)
    hashes = {}
    for path in glob.glob(f"{RAW}/{pattern}"):
        if path.endswith(".failures.csv"):
            continue
        for row in csv.DictReader(open(path)):
            key = (row["instance"].split("/")[-1], row["algorithm"])
            times[key].append(int(row["elapsed_ns"]))
            hashes[key] = row["sequence_hash"]
    return {k: statistics.median(v) / 1e6 for k, v in times.items()}, hashes


def gmean(values):
    values = list(values)
    return math.exp(sum(math.log(v) for v in values) / len(values)) if values else float("nan")


def size_of(name):
    return int(name.split("_n")[1].split("_")[0])


def skipped(set_name, alg, name):
    return set_name == "d_star" and alg == "hpac" and size_of(name) > 20000


def fmt_ms(v):
    if v != v:
        return "–"
    return f"{v:.3f}" if v < 1 else (f"{v:.2f}" if v < 100 else f"{v:.0f}")


def fmt_ratio(v):
    return "–" if v != v else f"{v:.2f}"


def main():
    markdown = "--markdown" in sys.argv[1:]
    bad = 0
    for path in glob.glob(f"{RAW}/specialized_campaign_*.failures.csv"):
        rows = list(csv.reader(open(path)))
        if len(rows) > 1:
            print(f"FAILURES in {path}: {len(rows) - 1}")
            bad += len(rows) - 1
    for set_name, algs, old_alg, label in SETS:
        new_t, new_h = load(f"specialized_campaign_{set_name}_new_*.csv")
        old_t, old_h = load(f"specialized_campaign_{set_name}_old_v040_*.csv")
        names = sorted({k[0] for k in new_t}, key=lambda x: (size_of(x), x))
        if not names:
            print(f"\n== {label}: no data ==")
            continue
        mismatch, missing = 0, 0
        for x in names:
            ref = new_h.get((x, "kpr"))
            if ref is None:
                missing += 1
                continue
            for a in algs:
                if (x, a) not in new_h:
                    missing += 0 if skipped(set_name, a, x) else 1
                elif new_h[(x, a)] != ref:
                    mismatch += 1
            if (x, old_alg) not in old_h:
                missing += 0 if skipped(set_name, old_alg, x) else 1
            elif old_h[(x, old_alg)] != ref:
                mismatch += 1
        bad += mismatch + missing
        by_n = collections.defaultdict(list)
        for x in names:
            by_n[size_of(x)].append(x)
        old_name = f"{NAMES[old_alg]} v0.4.0"
        cols = ["n", "inst", "KPR"] + [NAMES[a] for a in algs] + [old_name] \
            + [f"{NAMES[a]}/KPR" for a in algs] + [f"v0.4.0/{NAMES[algs[0]]}"] \
            + [f"{NAMES[a]} < KPR" for a in algs]
        print(f"\n== {label}: {len(names)} instances, {mismatch} sequence mismatches "
              f"(every algorithm against KPR), {missing} unexpected missing runs ==")
        if markdown:
            print("| " + " | ".join(cols) + " |")
            print("|" + "|".join("---:" for _ in cols) + "|")
        else:
            print(" ".join(f"{c:>12}" for c in cols))

        def row_for(label_n, xs):
            k = [new_t[(x, "kpr")] for x in xs]
            cells = [label_n, str(len(xs)), fmt_ms(gmean(k))]
            per_alg = {}
            for a in algs:
                ys = [x for x in xs if (x, a) in new_t]
                per_alg[a] = ys
                cells.append(fmt_ms(gmean(new_t[(x, a)] for x in ys)))
            yo = [x for x in xs if (x, old_alg) in old_t and (x, algs[0]) in new_t]
            cells.append(fmt_ms(gmean(old_t[(x, old_alg)] for x in yo)))
            for a in algs:
                ys = per_alg[a]
                cells.append(fmt_ratio(gmean(new_t[(x, a)] / new_t[(x, "kpr")] for x in ys)))
            cells.append(fmt_ratio(gmean(old_t[(x, old_alg)] / new_t[(x, algs[0])] for x in yo)))
            for a in algs:
                ys = per_alg[a]
                wins = sum(1 for x in ys if new_t[(x, a)] < new_t[(x, "kpr")])
                cells.append(f"{wins}/{len(ys)}" if ys else "–")
            return cells

        all_rows = []
        for n in sorted(by_n):
            cells = row_for(f"{n:,}", by_n[n])
            all_rows.append(cells)
        all_rows.append(row_for("all", names))
        for cells in all_rows:
            if markdown:
                print("| " + " | ".join(cells) + " |")
            else:
                print(" ".join(f"{c:>12}" for c in cells))
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
