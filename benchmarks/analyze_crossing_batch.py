"""Summaries, paired factorial effects and figures for run_crossing_batch.py.

Rules fixed before the formal data exist:
  * a group (family, sigma, n, seed) that was re-measured is summarised from
    its latest round; every round stays in raw.jsonl and in rounds.csv.
  * per seed: total = median uninstrumented repeat; phases = mean of the 3
    timer rounds; core crossing = mean of the 3 core rounds.  Seeds are then
    averaged (arithmetic) for tables; factor effects are paired per seed on
    log time and averaged over seeds.
  * per output: total_ns / actual K summed over the samples; never n.
  python benchmarks/analyze_crossing_batch.py DIR [DIR_STRESS]
"""
import csv, json, math, sys
from collections import defaultdict
from pathlib import Path

PHASES = ['reset', 'doubled', 'init', 'sa', 'post_sa', 'buckets_init', 'crossing', 'paint',
          'propagation', 'finish', 'release']
COMBOS = ['c000', 'c001', 'c010', 'c011', 'c100', 'c101', 'c110', 'c111']
FACTORS = {'P': 1, 'T': 2, 'B': 3}


def load(d):
    rows = [json.loads(l) for l in (Path(d) / 'raw.jsonl').read_text(encoding='utf-8').splitlines()]
    latest = {}
    for r in rows:
        k = (r['family'], r['sigma'], r['n'], r['seed'])
        latest[k] = max(latest.get(k, 0), r['round'])
    return rows, [r for r in rows if r['round'] == latest[(r['family'], r['sigma'], r['n'], r['seed'])]]


def per_seed(r):
    s = r['samples']
    tr = r['timer_rounds']
    out = dict(family=r['family'], sigma=r['sigma'], n=r['n'], seed=r['seed'], method=r['method'],
               round=r['round'], K=r['outputs'] / s, total_ms=r['total_ns'] / 1e6 / s,
               us_per_output=r['total_ns'] / 1e3 / max(1, r['outputs']),
               total_spread=r['total_spread'], crossing_spread=r['crossing_spread'],
               busy=r['system_cpu_busy_pct'], peak_ws_mib=r['peak_working_set_bytes'] / 2 ** 20)
    for k in ['generation', 'backend', 'scan', 'backend_residual', 'ef_runs', 'ef_coverage'] + PHASES:
        out[k + '_ms'] = sum(x[k + '_ns'] for x in tr) / len(tr) / 1e6 / s
    cr = r['core_rounds']
    out['core_crossing_ms'] = sum(x['crossing_ns'] for x in cr) / len(cr) / 1e6 / s if cr else 0.0
    out['reporter_ms'] = out['crossing_ms'] - out['core_crossing_ms'] if cr else 0.0
    for k, v in r.items():
        if k.startswith('count_'):
            out[k] = v / s
    return out


def mean(v):
    return sum(v) / len(v)


def summarize(seeds):
    by = defaultdict(list)
    for x in seeds:
        by[(x['family'], x['sigma'], x['n'], x['method'])].append(x)
    out = []
    for (f, s, n, m), xs in sorted(by.items()):
        row = dict(family=f, sigma=s, n=n, method=m, seeds=len(xs))
        for k in xs[0]:
            if k in ('family', 'sigma', 'n', 'seed', 'method', 'round'):
                continue
            row[k] = mean([x[k] for x in xs])
        row['max_total_spread'] = max(x['total_spread'] for x in xs)
        out.append(row)
    return out


def effects(seeds):
    """Paired 2^3 effects on log(total) and log(crossing+paint+propagation)."""
    by = defaultdict(dict)
    for x in seeds:
        if x['method'] in COMBOS:
            by[(x['family'], x['sigma'], x['n'], x['seed'])][x['method']] = x
    acc = defaultdict(list)
    for (f, s, n, seed), ms in by.items():
        if len(ms) != 8:
            continue
        for metric, get in [('total', lambda x: x['total_ms']),
                            ('crossing', lambda x: x['crossing_ms']),
                            ('run_structure', lambda x: x['crossing_ms'] + x['paint_ms'] + x['propagation_ms']
                             + x['buckets_init_ms'] + x['init_ms'] + x['finish_ms'] + x['release_ms'])]:
            logs = {m: math.log(max(get(ms[m]), 1e-9)) for m in COMBOS}
            for name, terms in [('P', 'P'), ('T', 'T'), ('B', 'B'), ('PT', 'PT'), ('PB', 'PB'),
                                ('TB', 'TB'), ('PTB', 'PTB')]:
                e = 0.0
                for m in COMBOS:
                    sign = 1
                    for t in terms:
                        sign *= 1 if m[FACTORS[t]] == '1' else -1
                    e += sign * logs[m]
                acc[(f, s, n, metric, name)].append(e / 4)  # effect = high minus low mean
    out = []
    for (f, s, n, metric, name), v in sorted(acc.items()):
        out.append(dict(family=f, sigma=s, n=n, metric=metric, effect=name, seeds=len(v),
                        mean_log_effect=mean(v), ratio=math.exp(mean(v)),
                        seeds_faster=sum(1 for x in v if x < 0)))
    return out


def write_csv(path, rows):
    if not rows:
        return
    keys = list(rows[0])
    for r in rows:
        for k in r:
            if k not in keys:
                keys.append(k)
    with open(path, 'w', newline='', encoding='utf-8-sig') as f:
        w = csv.DictWriter(f, fieldnames=keys); w.writeheader(); w.writerows(rows)


def analyze(d):
    d = Path(d)
    rows, latest = load(d)
    seeds = [per_seed(r) for r in latest]
    write_csv(d / 'per_seed.csv', seeds)
    write_csv(d / 'rounds.csv', [per_seed(r) for r in rows])
    summ = summarize(seeds)
    write_csv(d / 'summary.csv', summ)
    eff = effects(seeds)
    write_csv(d / 'effects.csv', eff)
    flags = [dict(family=r['family'], sigma=r['sigma'], n=r['n'], seed=r['seed'], method=r['method'],
                  round=r['round'], total_spread=r['total_spread'], crossing_spread=r['crossing_spread'],
                  busy=r['system_cpu_busy_pct'])
             for r in rows if r['total_spread'] > 1.25 or r['crossing_spread'] > 1.25]
    write_csv(d / 'variability_flags.csv', flags)
    return rows, summ, eff, flags


if __name__ == '__main__':
    for d in sys.argv[1:]:
        rows, summ, eff, flags = analyze(d)
        print(d, 'rows', len(rows), 'summary', len(summ), 'effects', len(eff), 'flags', len(flags))
