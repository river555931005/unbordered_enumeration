"""Summaries, paired ratios, robustness and figures for run_circular_runs.py.

Rules (fixed before the formal data exist, same as analyze_crossing_batch.py):
  * a re-measured group is summarised from its latest round; every round is
    kept in raw.jsonl / rounds.csv, and ratios are also reported for round 0
    and for the mean over rounds (robustness.csv).
  * per seed: total = median uninstrumented repeat; phases = mean of the 3
    timer rounds.  Ratios are paired per seed on log time, then averaged.
  * per output: total_ns / actual K summed over samples; never n.
  python benchmarks/analyze_circular_runs.py UNIFORM_DIR STRESS_DIR OUT_DIR
"""
import csv, json, math, sys
from collections import defaultdict
from pathlib import Path

import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt

LZ_PHASES = ['reset', 'doubled', 'init', 'sa', 'post_sa', 'buckets_init', 'crossing', 'paint',
             'propagation', 'finish', 'release']
CR_PHASES = ['init', 'rotation', 'order0', 'order1', 'finish']
METHODS = ['shared', 'demand', 'sieve4', 'c100', 'c111', 'ef', 'cr']
BASES = ['sieve4', 'c100', 'c111', 'ef']
SIGMAS = [2, 3, 4, 8, 16, 26, 52]
STYLE = {'shared': ('#999999', ':'), 'demand': ('#6b8e23', '--'), 'sieve4': ('#1f4e9e', '-'),
         'c100': ('#d98c00', '-'), 'c111': ('#c0392b', '-'), 'ef': ('#555555', '-.'), 'cr': ('#7b2cbf', '-')}


def load(d):
    rows = [json.loads(l) for l in (Path(d) / 'raw.jsonl').read_text(encoding='utf-8').splitlines()]
    return rows


def gkey(r):
    return (r['family'], r['sigma'], r['n'], r['seed'])


def per_seed(r):
    s, tr = r['samples'], r['timer_rounds']
    avg = lambda k: sum(x[k] for x in tr) / len(tr) / 1e6 / s
    out = dict(family=r['family'], sigma=r['sigma'], n=r['n'], seed=r['seed'], method=r['method'], round=r['round'],
               K=r['outputs'] / s, total_ms=r['total_ns'] / 1e6 / s,
               us_per_output=r['total_ns'] / 1e3 / max(1, r['outputs']), total_spread=r['total_spread'],
               busy=r['system_cpu_busy_pct'], peak_ws_mib=r['peak_working_set_bytes'] / 2 ** 20)
    for k in ['generation', 'backend', 'scan', 'ef_runs', 'ef_coverage', 'backend_residual'] + LZ_PHASES:
        out[k + '_ms'] = avg(k + '_ns')
    for k in CR_PHASES:
        out['cr_' + k + '_ms'] = avg('cr_' + k + '_ns')
    for k in ['cr_runs', 'cr_wraps', 'cr_wrap_chars', 'cr_z_tables']:
        out[k] = tr[0][k] / s
    return out


def mean(v):
    return sum(v) / len(v)


def write_csv(path, rows):
    if not rows:
        return
    keys = []
    for r in rows:
        for k in r:
            if k not in keys:
                keys.append(k)
    with open(path, 'w', newline='', encoding='utf-8-sig') as f:
        w = csv.DictWriter(f, fieldnames=keys); w.writeheader(); w.writerows(rows)


def select(rows, rule):
    by = defaultdict(lambda: defaultdict(list))
    for r in rows:
        by[gkey(r)][r['method']].append(r)
    out = []
    for k, ms in by.items():
        last = max(r['round'] for rs in ms.values() for r in rs)
        for m, rs in ms.items():
            if rule == 'round0':
                pick = [r for r in rs if r['round'] == 0]
            elif rule == 'latest':
                pick = [r for r in rs if r['round'] == last]
            else:
                pick = rs
            out.append((k, m, [per_seed(r) for r in pick]))
    return out


def summarize(seeds):
    by = defaultdict(list)
    for x in seeds:
        by[(x['family'], x['sigma'], x['n'], x['method'])].append(x)
    out = []
    for (f, s, n, m), xs in sorted(by.items()):
        row = dict(family=f, sigma=s, n=n, method=m, seeds=len(xs))
        for k in xs[0]:
            if k not in ('family', 'sigma', 'n', 'seed', 'method', 'round'):
                row[k] = mean([x[k] for x in xs])
        row['max_total_spread'] = max(x['total_spread'] for x in xs)
        out.append(row)
    return out


def ratios(rows):
    """Paired log ratio cr / base per (family, sigma, n), three round rules."""
    out = []
    for rule in ['round0', 'latest', 'mean_rounds']:
        sel = select(rows, rule)
        per = defaultdict(dict)
        for k, m, xs in sel:
            per[k][m] = mean([math.log(x['total_ms']) for x in xs])
        acc = defaultdict(list)
        for (f, s, n, seed), ms in per.items():
            for b in BASES:
                if 'cr' in ms and b in ms:
                    acc[(f, s, n, b)].append(ms['cr'] - ms[b])
        for (f, s, n, b), v in sorted(acc.items()):
            out.append(dict(rule=rule, family=f, sigma=s, n=n, base=b, seeds=len(v),
                            ratio=round(math.exp(mean(v)), 4), seeds_faster=sum(x < 0 for x in v)))
    return out


def fig_uniform(S, out):
    fig, axes = plt.subplots(2, 4, figsize=(16, 7.5), sharex=True)
    ns = sorted({k[2] for k in S if k[0] == 'uniform'})
    lg = lambda n: int(round(math.log2(n)))
    for ax, s in zip(axes.flat, SIGMAS):
        for m in METHODS:
            if ('uniform', s, ns[0], m) not in S:
                continue
            c, ls = STYLE[m]
            ax.plot([lg(n) for n in ns], [S[('uniform', s, n, m)]['us_per_output'] for n in ns], ls, color=c,
                    marker='o', ms=3, label=m, lw=2.2 if m == 'cr' else 1.2)
        ax.set_title(f'uniform σ={s}'); ax.set_xlabel('log2 n'); ax.set_ylabel('µs / implicit output'); ax.grid(alpha=.3)
    axes.flat[-1].axis('off'); axes.flat[-1].legend(*axes.flat[0].get_legend_handles_labels(), loc='center')
    fig.suptitle('Uniform random: total time per actual implicit output (incl. Lyndon parent generation); mean of 3 seeds')
    fig.tight_layout(); fig.savefig(out / 'us_per_output_uniform.png', dpi=130); plt.close(fig)


def fig_stress(T, out):
    cells = sorted({(k[0], k[1], k[2]) for k in T})
    fig, ax = plt.subplots(figsize=(16, 5)); w = .12
    for j, m in enumerate(METHODS):
        y = [T[c + (m,)]['total_ms'] / T[c + ('c100',)]['total_ms'] for c in cells]
        ax.bar([i + (j - 3) * w for i in range(len(cells))], y, w, color=STYLE[m][0], label=m)
    ax.axhline(1, color='k', lw=.6)
    ax.set_xticks(range(len(cells)))
    ax.set_xticklabels([f'{f[:9]}\nσ={s} 2^{int(math.log2(n))}' for f, s, n in cells], fontsize=7)
    ax.set_ylabel('total / c100 total'); ax.legend(ncol=7)
    ax.set_title('Structured inputs (seed 191200, 1 seed): end-to-end time relative to c100')
    fig.tight_layout(); fig.savefig(out / 'stress_relative.png', dpi=130); plt.close(fig)


def fig_phases(S, T, out):
    cells = [('uniform', s) for s in SIGMAS] + [('almost_unary', 2), ('fibonacci', 2), ('thue_morse', 2),
                                               ('near_periodic', 2), ('near_periodic', 8), ('near_periodic', 52)]
    parts = [('generation', '#bbbbbb'), ('SA', '#4c72b0'), ('post-SA/LZ', '#8172b2'), ('crossing+paint+prop', '#dd8452'),
             ('EF runs+coverage', '#555555'), ('cr rotation', '#e377c2'), ('cr order0', '#7b2cbf'),
             ('cr order1', '#b07cd8'), ('other', '#55a868')]
    fig, ax = plt.subplots(figsize=(18, 6)); x = 0; ticks, labels, first = [], [], True
    for f, s in cells:
        src = S if f == 'uniform' else T
        for m in ['c100', 'ef', 'cr']:
            r = src[(f, s, 1 << 24, m)]
            v = {'generation': r['generation_ms'], 'SA': r['sa_ms'], 'post-SA/LZ': r['post_sa_ms'],
                 'crossing+paint+prop': r['crossing_ms'] + r['paint_ms'] + r['propagation_ms'],
                 'EF runs+coverage': r['ef_runs_ms'] + r['ef_coverage_ms'], 'cr rotation': r['cr_rotation_ms'],
                 'cr order0': r['cr_order0_ms'], 'cr order1': r['cr_order1_ms']}
            v['other'] = r['generation_ms'] + r['backend_ms'] - sum(v.values())
            bottom = 0
            for p, c in parts:
                ax.bar(x, v[p] / 1000, bottom=bottom, color=c, width=.8, label=p if first else None)
                bottom += v[p] / 1000
            first = False; ticks.append(x); labels.append(m); x += 1
        x += 1
    ax.set_xticks(ticks); ax.set_xticklabels(labels, rotation=90, fontsize=7)
    ymax = ax.get_ylim()[1]
    for i, (f, s) in enumerate(cells):
        ax.text(ticks[3 * i + 1], ymax * .97, f'{f[:8]}\nσ={s}', ha='center', va='top', fontsize=7)
    ax.set_ylabel('seconds per parent (timer rounds)'); ax.legend(ncol=9, loc='upper center', bbox_to_anchor=(.5, -.18))
    ax.set_title('Phase breakdown at n=2^24 (timer-only rounds)')
    fig.tight_layout(); fig.savefig(out / 'phases_2p24.png', dpi=130); plt.close(fig)


def tables(S, T, R):
    lg = lambda n: int(round(math.log2(n)))
    lines = ['## µs per implicit output, uniform (mean of 3 seeds)\n',
             '| n | σ | K/parent | ' + ' | '.join(METHODS) + ' | cr/c100 | cr/ef |', '|---|---|---:|' + '---:|' * (len(METHODS) + 2)]
    rat = {(r['family'], r['sigma'], r['n'], r['base']): r for r in R if r['rule'] == 'latest'}
    for n in sorted({k[2] for k in S}):
        for s in SIGMAS:
            u = {m: S[('uniform', s, n, m)]['us_per_output'] for m in METHODS}
            lines.append(f"| 2^{lg(n)} | {s} | {S[('uniform', s, n, 'cr')]['K']:.0f} | " + ' | '.join(f'{u[m]:.4f}' for m in METHODS)
                         + f" | {rat[('uniform', s, n, 'c100')]['ratio']:.3f} ({rat[('uniform', s, n, 'c100')]['seeds_faster']}/3)"
                         + f" | {rat[('uniform', s, n, 'ef')]['ratio']:.3f} |")
    lines += ['\n## µs per implicit output, structured (seed 191200)\n',
              '| family | σ | n | K | ' + ' | '.join(METHODS) + ' | cr/c100 | cr/c111 | cr/ef |', '|---|---|---|---:|' + '---:|' * (len(METHODS) + 3)]
    for f, s, n in sorted({(k[0], k[1], k[2]) for k in T}):
        u = {m: T[(f, s, n, m)]['us_per_output'] for m in METHODS}
        K = T[(f, s, n, 'cr')]['K']
        fmt = (lambda v: f'{v:.4f}') if K > 1000 else (lambda v: f'{v:.4g}')
        lines.append(f'| {f} | {s} | 2^{lg(n)} | {K:.0f} | ' + ' | '.join(fmt(u[m]) for m in METHODS)
                     + ''.join(f" | {rat[(f, s, n, b)]['ratio']:.3f}" for b in ['c100', 'c111', 'ef']) + ' |')
    lines += ['\n## Phases at n=2^24 (ms per parent, timer rounds)\n',
              '| input | method | gen | SA | post-SA | crossing | paint | prop | EF runs | EF cov | cr rot | cr order0 | cr order1 | cr finish | backend | peak MiB |',
              '|---|---|' + '---:|' * 14]
    for f, s in [('uniform', s) for s in SIGMAS] + [('almost_unary', 2), ('fibonacci', 2), ('thue_morse', 2),
                                                   ('near_periodic', 2), ('near_periodic', 8), ('near_periodic', 52)]:
        src = S if f == 'uniform' else T
        for m in ['sieve4', 'c100', 'c111', 'ef', 'cr']:
            r = src[(f, s, 1 << 24, m)]
            keys = ['generation_ms', 'sa_ms', 'post_sa_ms', 'crossing_ms', 'paint_ms', 'propagation_ms', 'ef_runs_ms',
                    'ef_coverage_ms', 'cr_rotation_ms', 'cr_order0_ms', 'cr_order1_ms', 'cr_finish_ms', 'backend_ms']
            lines.append(f'| {f} σ={s} | {m} | ' + ' | '.join(f'{r[k]:.0f}' for k in keys) + f" | {r['peak_ws_mib']:.0f} |")
    lines += ['\n## Robustness: cr/base geometric-mean ratio by round rule (round0 / latest / mean of rounds)\n',
              '| input | n | ' + ' | '.join(BASES) + ' |', '|---|---|' + '---:|' * len(BASES)]
    rr = {(r['rule'], r['family'], r['sigma'], r['n'], r['base']): r['ratio'] for r in R}
    for f, s, n in sorted({(r['family'], r['sigma'], r['n']) for r in R}, key=lambda k: (k[0] != 'uniform', k[0], k[2], k[1])):
        lines.append(f'| {f} σ={s} | 2^{lg(n)} | ' + ' | '.join(
            ' / '.join(f"{rr[(rule, f, s, n, b)]:.3f}" for rule in ['round0', 'latest', 'mean_rounds']) for b in BASES) + ' |')
    return '\n'.join(lines) + '\n'


def main():
    ud, sd, out = map(Path, sys.argv[1:4]); out.mkdir(parents=True, exist_ok=True)
    allR, idx = [], {}
    for d, name in [(ud, 'uniform'), (sd, 'stress')]:
        rows = load(d)
        sel = select(rows, 'latest')
        seeds = [x for _, _, xs in sel for x in xs]
        write_csv(d / 'per_seed.csv', seeds)
        write_csv(d / 'rounds.csv', [per_seed(r) for r in rows])
        summ = summarize(seeds)
        write_csv(d / 'summary.csv', summ)
        R = ratios(rows); allR += R
        write_csv(d / 'ratios.csv', R)
        write_csv(d / 'variability_flags.csv', [dict(family=r['family'], sigma=r['sigma'], n=r['n'], seed=r['seed'],
                                                     method=r['method'], round=r['round'], total_spread=r['total_spread'],
                                                     busy=r['system_cpu_busy_pct']) for r in rows if r['total_spread'] > 1.25])
        idx[name] = {(r['family'], r['sigma'], r['n'], r['method']): r for r in summ}
        print(d, 'rows', len(rows), 'summary', len(summ))
    fig_uniform(idx['uniform'], out); fig_stress(idx['stress'], out); fig_phases(idx['uniform'], idx['stress'], out)
    (out / 'tables.md').write_text(tables(idx['uniform'], idx['stress'], allR), encoding='utf-8')


if __name__ == '__main__':
    main()
