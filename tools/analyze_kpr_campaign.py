#!/usr/bin/env python3
"""Summarize the paired KPR campaign (tools/run_kpr_campaigns.sh).

Usage: python3 tools/analyze_kpr_campaign.py results/raw_kpr > results/raw_kpr/summary.txt
Per campaign and size: geometric mean over instances of the median time per
instance, geometric mean of the ratio alg/KPR, and how often KPR is fastest.
Also checks that all algorithms returned the same sequence (sequence_hash).
"""
import csv, glob, os, re, statistics, collections, sys
RAW = sys.argv[1]
rows = []
for f in sorted(glob.glob(os.path.join(RAW, '*.csv'))):
    if f.endswith('.failures.csv'): continue
    camp = re.sub(r'_(low|high|small|large)$', '', os.path.basename(f).split('_hpac')[0].split('_rac')[0])
    for r in csv.DictReader(open(f)):
        r['camp'] = camp; rows.append(r)
# per (instance, algorithm): median time, hash set, max rss
t = collections.defaultdict(list); hsh = collections.defaultdict(set); rss = collections.defaultdict(int); meta = {}
for r in rows:
    k = (r['camp'], r['instance'], r['algorithm'])
    t[k].append(int(r['elapsed_ns']) / 1e6); hsh[(r['camp'], r['instance'])].add(r['sequence_hash'])
    rss[k] = max(rss[k], int(r['peak_rss_kib']))
    meta[(r['camp'], r['instance'])] = int(r['n_nodes'])
inst = sorted(meta)
mism = [i for i in inst if len(hsh[i]) != 1]
print(f"rows={len(rows)} instances={len(inst)} hash-mismatches={len(mism)}")
algs_by_camp = collections.defaultdict(set)
for (c, i, a) in t: algs_by_camp[c].add(a)
def gm(xs): return statistics.geometric_mean(xs) if xs else float('nan')
for c in sorted(algs_by_camp):
    algs = sorted(algs_by_camp[c] - {'kpr'})
    print(f"\n== {c} ==  (median ms per instance; geometric mean over instances of size n; ratio = alg/KPR, geo-mean; wins = instances where KPR is fastest)")
    sizes = sorted({meta[i] for i in inst if i[0] == c})
    hdr = f"{'n':>7} {'#':>4} {'KPR':>9} " + ' '.join(f"{a.upper():>9} {a.upper()+'/KPR':>9}" for a in algs) + "  KPR fastest"
    print(hdr)
    for n in sizes:
        ii = [i for i in inst if i[0] == c and meta[i] == n]
        kt = {i: statistics.median(t[(c, i[1], 'kpr')]) for i in ii if (c, i[1], 'kpr') in t}
        line = f"{n:>7} {len(ii):>4} {gm(list(kt.values())):9.3f} "
        wins = 0
        for i in ii:
            others = [statistics.median(t[(c, i[1], a)]) for a in algs if (c, i[1], a) in t]
            if i in kt and all(kt[i] <= o for o in others): wins += 1
        for a in algs:
            at = {i: statistics.median(t[(c, i[1], a)]) for i in ii if (c, i[1], a) in t}
            if at:
                line += f"{gm(list(at.values())):9.3f} {gm([at[i]/kt[i] for i in at]):9.2f} "
            else:
                line += f"{'-':>9} {'-':>9} "
        print(line + f"  {wins}/{len(ii)}")
    # memory at largest size
    n = sizes[-1]; ii = [i for i in inst if i[0] == c and meta[i] == n]
    mem = {a: statistics.median([rss[(c, i[1], a)] / 1024 for i in ii if (c, i[1], a) in rss]) for a in sorted(algs_by_camp[c]) if any((c, i[1], a) in rss for i in ii)}
    print(f"   peak RSS MB at n={n} (median over instances; includes reading the instance): " + ', '.join(f"{a}={v:.0f}" for a, v in mem.items()))
