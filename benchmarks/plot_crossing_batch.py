"""Figures and markdown tables for the crossing_batch sweep (reads analyze_crossing_batch.py CSVs).

  python benchmarks/plot_crossing_batch.py UNIFORM_DIR STRESS_DIR OUT_DIR
"""
import csv, math, sys
from collections import defaultdict
from pathlib import Path

import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt

SIGMAS = [2, 3, 4, 8, 16, 26, 52]
LINES = ['shared', 'demand', 'sieve4', 'c100', 'c111', 'ef']
STYLE = {'shared': ('#999999', ':'), 'demand': ('#6b8e23', '--'), 'sieve4': ('#1f4e9e', '-'),
         'c100': ('#d98c00', '-'), 'c111': ('#c0392b', '-'), 'ef': ('#555555', '-.')}
PHASES = [('generation', '#bbbbbb'), ('sa', '#4c72b0'), ('post_sa', '#8172b2'), ('crossing', '#dd8452'),
          ('paint', '#f1c40f'), ('propagation', '#c44e52'), ('other', '#55a868')]
OTHER = ['reset', 'doubled', 'init', 'buckets_init', 'finish', 'release', 'backend_residual']
EFFECTS = ['P', 'T', 'B', 'PT', 'PB', 'TB', 'PTB']


def read(p):
    return list(csv.DictReader(open(p, encoding='utf-8-sig')))


def idx(rows):
    return {(r['family'], int(r['sigma']), int(r['n']), r['method']): r for r in rows}


def lg(n):
    return int(round(math.log2(n)))


def fig_us_per_output(S, out):
    fig, axes = plt.subplots(2, 4, figsize=(16, 7.5), sharex=True)
    ns = sorted({k[2] for k in S if k[0] == 'uniform'})
    for ax, s in zip(axes.flat, SIGMAS):
        for m in LINES:
            y = [float(S[('uniform', s, n, m)]['us_per_output']) for n in ns]
            c, ls = STYLE[m]
            ax.plot([lg(n) for n in ns], y, ls, color=c, marker='o', ms=3, label=m)
        ax.set_title(f'uniform σ={s}'); ax.set_xlabel('log2 n'); ax.set_ylabel('µs / implicit output')
        ax.grid(alpha=.3)
    ax = axes.flat[-1]; ax.axis('off')
    ax.legend(*axes.flat[0].get_legend_handles_labels(), loc='center')
    fig.suptitle('Uniform random: total time per actual implicit output (incl. Lyndon parent generation); mean of 3 seeds')
    fig.tight_layout(); fig.savefig(out / 'us_per_output_uniform.png', dpi=130); plt.close(fig)


def phase_values(r):
    v = {p: float(r[p + '_ms']) for p, _ in PHASES if p != 'other'}
    v['other'] = sum(float(r[k + '_ms']) for k in OTHER)
    return v


def fig_phases(S, T, out):
    cells = [('uniform', s, 1 << 24) for s in SIGMAS] + \
            [(f, s, 1 << 24) for f, s in [('almost_unary', 2), ('fibonacci', 2), ('thue_morse', 2),
                                          ('near_periodic', 2), ('near_periodic', 8), ('near_periodic', 52)]]
    methods = ['sieve4', 'c100', 'c111']
    fig, ax = plt.subplots(figsize=(18, 6))
    x, labels, ticks = 0, [], []
    for f, s, n in cells:
        src = S if f == 'uniform' else T
        for m in methods:
            r = src[(f, s, n, m)]
            v = phase_values(r); bottom = 0
            for p, c in PHASES:
                ax.bar(x, v[p] / 1000, bottom=bottom, color=c, width=.8,
                       label=p if (f, s, m) == cells[0][:2] + (methods[0],) else None)
                bottom += v[p] / 1000
            ticks.append(x); labels.append(m); x += 1
        ax.text(x - 2, ax.get_ylim()[1] if False else 0, '', ha='center')
        x += 1
    ax.set_xticks(ticks); ax.set_xticklabels(labels, rotation=90, fontsize=7)
    ymax = ax.get_ylim()[1]
    for i, (f, s, n) in enumerate(cells):
        ax.text(ticks[3 * i + 1], ymax * 0.97, f'{f[:8]}\nσ={s}', ha='center', va='top', fontsize=7)
    ax.set_ylabel('seconds per parent (timer rounds)')
    ax.set_title('Phase breakdown at n=2^24 (timer-only rounds; uniform = mean of 3 seeds, stress = 1 seed)')
    ax.legend(ncol=7, loc='upper center', bbox_to_anchor=(.5, -.18))
    fig.tight_layout(); fig.savefig(out / 'phases_2p24.png', dpi=130); plt.close(fig)


def fig_effects(E, out, metric, name):
    rows = [r for r in E if r['metric'] == metric]
    cells = sorted({(r['family'], int(r['sigma']), int(r['n'])) for r in rows}, key=lambda k: (k[0] != 'uniform', k[0], k[2], k[1]))
    val = {(r['family'], int(r['sigma']), int(r['n']), r['effect']): float(r['ratio']) for r in rows}
    data = [[math.log2(val[c + (e,)]) for e in EFFECTS] for c in cells]
    fig, ax = plt.subplots(figsize=(7, max(6, .22 * len(cells))))
    im = ax.imshow(data, cmap='RdBu_r', vmin=-1, vmax=1, aspect='auto')
    ax.set_xticks(range(len(EFFECTS))); ax.set_xticklabels(EFFECTS)
    ax.set_yticks(range(len(cells))); ax.set_yticklabels([f'{f[:10]} σ={s} 2^{lg(n)}' for f, s, n in cells], fontsize=6)
    for i, row in enumerate(data):
        for j, v in enumerate(row):
            ax.text(j, i, f'{2 ** v:.2f}', ha='center', va='center', fontsize=5)
    fig.colorbar(im, label='log2 ratio (high level / low level)')
    ax.set_title(f'2^3 factorial effects on {metric} time\n(<1 = factor faster; paired per seed)', fontsize=9)
    fig.tight_layout(); fig.savefig(out / name, dpi=130); plt.close(fig)


def fig_stress(T, out):
    cells = sorted({(k[0], k[1], k[2]) for k in T}, key=lambda k: (k[0], k[1], k[2]))
    methods = ['shared', 'demand', 'sieve4', 'c100', 'c111', 'ef']
    fig, ax = plt.subplots(figsize=(16, 5))
    w = .13
    for j, m in enumerate(methods):
        y = [float(T[c + (m,)]['total_ms']) / float(T[c + ('sieve4',)]['total_ms']) for c in cells]
        ax.bar([i + (j - 2.5) * w for i in range(len(cells))], y, w, color=STYLE[m][0], label=m)
    ax.axhline(1, color='k', lw=.6)
    ax.set_xticks(range(len(cells))); ax.set_xticklabels([f'{f[:9]}\nσ={s} 2^{lg(n)}' for f, s, n in cells], fontsize=7)
    ax.set_ylabel('total time / sieve4 total'); ax.legend(ncol=6)
    ax.set_title('Structured inputs (seed 191200, 1 seed): end-to-end time relative to sieve4')
    fig.tight_layout(); fig.savefig(out / 'stress_relative.png', dpi=130); plt.close(fig)


def table_uniform(S):
    ns = sorted({k[2] for k in S if k[0] == 'uniform'})
    lines = ['| n | σ | K/parent | shared | demand | sieve4 | c100 | c111 | ef | c111/sieve4 |',
             '|---|---|---:|---:|---:|---:|---:|---:|---:|---:|']
    for n in ns:
        for s in SIGMAS:
            u = {m: float(S[('uniform', s, n, m)]['us_per_output']) for m in LINES}
            K = float(S[('uniform', s, n, 'sieve4')]['K'])
            lines.append(f'| 2^{lg(n)} | {s} | {K:.0f} | ' + ' | '.join(f'{u[m]:.4f}' for m in LINES)
                         + f' | {u["c111"] / u["sieve4"]:.3f} |')
    return '\n'.join(lines)


def table_stress(T):
    cells = sorted({(k[0], k[1], k[2]) for k in T}, key=lambda k: (k[0], k[1], k[2]))
    lines = ['| family | σ | n | K | shared | demand | sieve4 | c100 | c111 | ef | c111/sieve4 |',
             '|---|---|---|---:|---:|---:|---:|---:|---:|---:|---:|']
    for f, s, n in cells:
        u = {m: float(T[(f, s, n, m)]['us_per_output']) for m in LINES}
        K = float(T[(f, s, n, 'sieve4')]['K'])
        fmt = (lambda v: f'{v:.4f}') if K > 1000 else (lambda v: f'{v:.4g}')
        lines.append(f'| {f} | {s} | 2^{lg(n)} | {K:.0f} | ' + ' | '.join(fmt(u[m]) for m in LINES)
                     + f' | {u["c111"] / u["sieve4"]:.3f} |')
    return '\n'.join(lines)


def table_phases(S, T):
    lines = ['| input | method | gen | SA | post-SA | crossing | core | reporter | paint | propagation | other | total(timers) | peak MiB |',
             '|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|']
    cells = [('uniform', s) for s in SIGMAS] + [('almost_unary', 2), ('fibonacci', 2), ('thue_morse', 2),
                                               ('near_periodic', 2), ('near_periodic', 8), ('near_periodic', 52)]
    for f, s in cells:
        src = S if f == 'uniform' else T
        for m in ['sieve4', 'c011', 'c100', 'c111', 'ef']:
            r = src[(f, s, 1 << 24, m)]
            g = lambda k: float(r[k + '_ms'])
            other = sum(g(k) for k in OTHER)
            if m == 'ef':
                lines.append(f'| {f} σ={s} | ef | {g("generation"):.0f} | runs {g("ef_runs"):.0f} | coverage {g("ef_coverage"):.0f} '
                             f'| – | – | – | – | – | {other:.0f} | {g("generation") + g("backend"):.0f} | {float(r["peak_ws_mib"]):.0f} |')
                continue
            lines.append(f'| {f} σ={s} | {m} | {g("generation"):.0f} | {g("sa"):.0f} | {g("post_sa"):.0f} | {g("crossing"):.0f} '
                         f'| {g("core_crossing"):.0f} | {g("reporter"):.0f} | {g("paint"):.0f} | {g("propagation"):.0f} | {other:.0f} '
                         f'| {g("generation") + g("backend"):.0f} | {float(r["peak_ws_mib"]):.0f} |')
    return '\n'.join(lines)


def table_effects(E, metric, n_min=1 << 14):
    rows = [r for r in E if r['metric'] == metric and int(r['n']) >= n_min]
    cells = sorted({(r['family'], int(r['sigma']), int(r['n'])) for r in rows}, key=lambda k: (k[0] != 'uniform', k[0], k[2], k[1]))
    v = {(r['family'], int(r['sigma']), int(r['n']), r['effect']): r for r in rows}
    lines = ['| input | n | ' + ' | '.join(EFFECTS) + ' |', '|---|---|' + '---:|' * len(EFFECTS)]
    for c in cells:
        cell = [f"{float(v[c + (e,)]['ratio']):.3f} ({v[c + (e,)]['seeds_faster']}/{v[c + (e,)]['seeds']})" for e in EFFECTS]
        lines.append(f'| {c[0]} σ={c[1]} | 2^{lg(c[2])} | ' + ' | '.join(cell) + ' |')
    return '\n'.join(lines)


def main():
    ud, sd, out = map(Path, sys.argv[1:4]); out.mkdir(parents=True, exist_ok=True)
    S, T = idx(read(ud / 'summary.csv')), idx(read(sd / 'summary.csv'))
    E = read(ud / 'effects.csv') + read(sd / 'effects.csv')
    fig_us_per_output(S, out); fig_phases(S, T, out); fig_stress(T, out)
    fig_effects(E, out, 'run_structure', 'effects_run_structure.png')
    fig_effects(E, out, 'total', 'effects_total.png')
    fig_effects(E, out, 'crossing', 'effects_crossing.png')
    (out / 'tables.md').write_text('\n\n'.join([
        '## µs per implicit output, uniform\n\n' + table_uniform(S),
        '## µs per implicit output, structured\n\n' + table_stress(T),
        '## Phases at n=2^24 (ms per parent)\n\n' + table_phases(S, T),
        '## Effects on total\n\n' + table_effects(E, 'total'),
        '## Effects on run structure\n\n' + table_effects(E, 'run_structure'),
        '## Effects on crossing\n\n' + table_effects(E, 'crossing')]) + '\n', encoding='utf-8')
    print('figures and tables in', out)


if __name__ == '__main__':
    main()
