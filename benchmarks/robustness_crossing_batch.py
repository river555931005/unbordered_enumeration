"""Robustness of the 2^3 effects to the round choice: round 0 only, latest round
(the pre-registered rule) and the mean of all rounds per (group, method).
  python benchmarks/robustness_crossing_batch.py DIR
"""
import csv, math, sys
from collections import defaultdict
from pathlib import Path

COMBOS = ['c000', 'c001', 'c010', 'c011', 'c100', 'c101', 'c110', 'c111']
POS = {'P': 1, 'T': 2, 'B': 3}
RS = ['crossing', 'paint', 'propagation', 'buckets_init', 'init', 'finish', 'release']


def effect(logs, f):
    return sum((1 if m[POS[f]] == '1' else -1) * logs[m] for m in COMBOS) / 4


d = Path(sys.argv[1])
rows = list(csv.DictReader(open(d / 'rounds.csv', encoding='utf-8-sig')))
by = defaultdict(lambda: defaultdict(dict))
for r in rows:
    if r['method'] in COMBOS:
        by[(r['family'], int(r['sigma']), int(r['n']), r['seed'])][r['method']][int(r['round'])] = r
out = []
for rule in ['round0', 'latest', 'mean_rounds']:
    acc = defaultdict(list)
    for (f, s, n, seed), ms in by.items():
        for metric in ['total', 'run_structure']:
            logs = {}
            for m in COMBOS:
                rr = ms[m]
                pick = [rr[0]] if rule == 'round0' else [rr[max(rr)]] if rule == 'latest' else list(rr.values())
                val = [float(x['total_ms']) if metric == 'total' else sum(float(x[k + '_ms']) for k in RS) for x in pick]
                logs[m] = sum(math.log(v) for v in val) / len(val)
            for fac in 'PTB':
                acc[(f, n, metric, fac)].append(effect(logs, fac))
    for (f, n, metric, fac), v in sorted(acc.items()):
        out.append(dict(rule=rule, family=f, n=n, metric=metric, factor=fac, cells=len(v),
                        geomean_ratio=round(math.exp(sum(v) / len(v)), 4),
                        cells_faster=sum(x < 0 for x in v)))
with open(d / 'robustness.csv', 'w', newline='', encoding='utf-8-sig') as fh:
    w = csv.DictWriter(fh, fieldnames=list(out[0])); w.writeheader(); w.writerows(out)
for metric in ['total', 'run_structure']:
    print(metric)
    for f in sorted({o['family'] for o in out}):
        for n in sorted({o['n'] for o in out if o['family'] == f}):
            line = []
            for fac in 'PTB':
                line.append(fac + ' ' + ' / '.join(f"{o['geomean_ratio']:.3f}" for o in out
                            if o['family'] == f and o['n'] == n and o['metric'] == metric and o['factor'] == fac))
            print(f'  {f[:8]} 2^{int(math.log2(n))}:', ' | '.join(line))
