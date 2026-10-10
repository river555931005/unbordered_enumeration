#!/usr/bin/env python3
"""Resumable six-way, multi-sigma sweep including random Lyndon generation."""
import argparse
import csv
import ctypes
import json
import random
import statistics
import subprocess
import time
from pathlib import Path

METHODS = ['00', '0B', 'A0-linked', 'AB-linked', 'A0-stack', 'AB-stack']
HEADER = ['n', 'sigma', 'samples', 'repeats', 'seed', 'method', 'profile_repeats',
          'total_ns', 'min_repeat_ns', 'max_repeat_ns', 'outputs', 'checksum',
          'input_hash', 'ns_per_output', 'generation_ns', 'reset_ns', 'doubled_ns',
          'coverage_ns', 'sa_ns', 'plcp_ns', 'lcp_ns', 'candidate_ns', 'phrase_ns',
          'factor_postprocess_ns', 'bucket_ns', 'crossing_ns', 'propagation_ns',
          'finish_ns', 'scan_ns']
PHASES = HEADER[14:]

def memory():
    class Status(ctypes.Structure):
        _fields_ = [('length', ctypes.c_ulong), ('load', ctypes.c_ulong)] + [
            (x, ctypes.c_ulonglong) for x in ['total_physical', 'available_physical',
              'total_pagefile', 'available_pagefile', 'total_virtual', 'available_virtual', 'extended']]
    status = Status()
    status.length = ctypes.sizeof(status)
    if not ctypes.windll.kernel32.GlobalMemoryStatusEx(ctypes.byref(status)):
        raise OSError('GlobalMemoryStatusEx failed')
    return {name: getattr(status, name) for name in ['load','total_physical','available_physical']}

def save_csv(path, rows, fields=None):
    with path.open('w', encoding='utf-8', newline='') as f:
        writer = csv.DictWriter(f, fieldnames=fields or list(rows[0]))
        writer.writeheader()
        writer.writerows(rows)

def factor(row):
    return (float(row['candidate_ns']) + float(row['phrase_ns']) if '-linked' in row['method']
            or '-stack' in row['method'] else sum(float(row[x]) for x in
            ['plcp_ns','lcp_ns','factor_postprocess_ns']))

def analyze(output, rows, sigmas, powers):
    median = statistics.median
    summary, effects = [], []
    lookup = {(int(r['sigma']),int(r['n']),int(r['seed']),r['method']):r for r in rows}
    for sigma in sigmas:
        for power in powers:
            n = 2**power
            selected = [r for r in rows if int(r['n'])==n and int(r['sigma'])==sigma]
            seeds = sorted({int(r['seed']) for r in selected})
            if not seeds: continue
            for seed in seeds:
                group = [lookup[(sigma,n,seed,m)] for m in METHODS if (sigma,n,seed,m) in lookup]
                if len({(r['outputs'],r['checksum'],r['input_hash']) for r in group}) != 1:
                    raise RuntimeError(f'input/output mismatch sigma={sigma}, n={n}, seed={seed}')
            for method in METHODS:
                group = [r for r in selected if r['method']==method]
                if not group: continue
                times = [float(r['total_ns'])/float(r['outputs'])/1000 for r in group]
                item = dict(sigma=sigma,n=n,power=power,method=method,seeds=len(group),
                    total_us=median(times),min_seed_us=min(times),max_seed_us=max(times),
                    outputs_per_parent=median([int(r['outputs'])/int(r['samples']) for r in group]),
                    factor_us=median([factor(r)/int(r['outputs'])/1000 for r in group]))
                for phase in PHASES:
                    item[phase.replace('_ns','_us')] = median([
                        float(r[phase])/int(r['outputs'])/1000 for r in group])
                summary.append(item)
            if not all((sigma,n,s,m) in lookup for s in seeds for m in METHODS): continue
            pairs = [('A-linked|B0','00','A0-linked'),('A-linked|B1','0B','AB-linked'),
                     ('A-stack|B0','00','A0-stack'),('A-stack|B1','0B','AB-stack'),
                     ('B|A0','00','0B'),('B|linked','A0-linked','AB-linked'),
                     ('B|stack','A0-stack','AB-stack'),('AB-linked','00','AB-linked'),
                     ('AB-stack','00','AB-stack'),('stack|B0','A0-linked','A0-stack'),
                     ('stack|B1','AB-linked','AB-stack')]
            for label,before,after in pairs:
                deltas, percentages = [], []
                for seed in seeds:
                    a,b = lookup[(sigma,n,seed,before)],lookup[(sigma,n,seed,after)]
                    deltas.append((int(a['total_ns'])-int(b['total_ns']))/int(a['outputs'])/1000)
                    percentages.append(100*(1-int(b['total_ns'])/int(a['total_ns'])))
                effects.append(dict(sigma=sigma,n=n,effect=label,before=before,after=after,
                    saved_us=median(deltas),saved_pct=median(percentages),
                    min_saved_us=min(deltas),max_saved_us=max(deltas),seeds=len(seeds)))
    save_csv(output/'summary.csv',summary)
    if effects: save_csv(output/'effects.csv',effects)
    report = ['# Generation-inclusive LZ factorial sweep','',
        'All times are microseconds per implicit output word. Generation uses the existing '
        'uniform primitive-word rejection sampler, minimum-rotation canonicalization and '
        'workload hash. It samples random Lyndon representatives, not consecutive Duval enumeration.', '',
        'Total is directly timed generation + backend + exact indicator scan/checksum, including '
        'word allocation/destruction. Each method runs in its own pinned process; one untimed '
        'warm-up precedes three timed repeats. Each point has three independent seeds and '
        'one separately profiled pass per seed. Method order is shuffled deterministically per seed. '
        'Phase timings come from separate profiled passes; phase sums need not equal total. '
        'Post-SA factor excludes SA; no-LCP enclosing factor_postprocess includes candidate '
        '+ phrase and must not be added again. Savings use paired same-seed differences.', '',
        'All completed same-seed input hashes, accepted-rotation counts and output checksums agree. '
        'One accepted rotation is one implicit output; strings are not materialized. '
        'Counts/checksums verify agreement among implementations, not an independent correctness proof.','']
    if (output/'rerun_log.json').exists():
        report += ['The complete sigma=4 and sigma=26 cells at n=2^18 were rerun after '
            'an overlapping validation process affected their initial timing. Superseded data '
            'is preserved separately; raw.csv and these charts use only the replacement runs. '
            'See rerun_log.json.', '']
    for sigma in sigmas:
        report += [f'## sigma = {sigma}', '',
          '| n | 00 | 0B | A0-linked | AB-linked | A0-stack | AB-stack |',
          '|---:|---:|---:|---:|---:|---:|---:|']
        for power in powers:
            group = {r['method']:r for r in summary if r['sigma']==sigma and r['power']==power}
            if len(group)!=6: continue
            report.append(f'| 2^{power} ({2**power:,}) | '+' | '.join(
                f"{group[m]['total_us']:.6f}" for m in METHODS)+' |')
        report.append('')
    report += ['## Large-n paired effects', '',
        'Positive savings mean the after method is faster; negative values mean it is slower. '
        'Percentages use the before method as denominator within each seed, then take the seed median.', '',
        '| sigma | n | effect | before | after | saved us/output | saved % | seed range (us/output) |',
        '|---:|---:|:---|:---|:---|---:|---:|:---|']
    for r in effects:
        if r['n'] < 2**22: continue
        effect_label=r['effect'].replace('|',' / ')
        report.append(f"| {r['sigma']} | {r['n']:,} | {effect_label} | {r['before']} | "
            f"{r['after']} | {r['saved_us']:+.6f} | {r['saved_pct']:+.2f} | "
            f"{r['min_saved_us']:+.6f} to {r['max_saved_us']:+.6f} |")
    report += ['', '## Largest-n phases (us/output)', '',
        '| sigma | n | method | generation | SA | PLCP | LCP | candidate | phrase | factor total | crossing | propagation | scan |',
        '|---:|---:|:---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|']
    for sigma in sigmas:
        group=[r for r in summary if r['sigma']==sigma]
        if not group: continue
        largest=max(r['n'] for r in group)
        for r in group:
            if r['n']!=largest: continue
            report.append(f"| {sigma} | {largest:,} | {r['method']} | " + ' | '.join(
                f"{r[x]:.6f}" for x in ['generation_us','sa_us','plcp_us','lcp_us',
                'candidate_us','phrase_us','factor_us','crossing_us','propagation_us','scan_us'])+' |')
    (output/'report.md').write_text('\n'.join(report)+'\n',encoding='utf-8')
    import matplotlib
    matplotlib.use('Agg')
    import matplotlib.pyplot as plt
    overview, overview_axes = plt.subplots(2,2,figsize=(13,9))
    for sigma,ax in zip(sigmas,overview_axes.flat):
        for method in METHODS:
            group=[r for r in summary if r['sigma']==sigma and r['method']==method]
            ax.errorbar([r['n'] for r in group],[r['total_us'] for r in group],
                yerr=[[r['total_us']-r['min_seed_us'] for r in group],
                      [r['max_seed_us']-r['total_us'] for r in group]],
                marker='o',markersize=4,linewidth=1.7,capsize=2,label=method)
        ax.set_xscale('log',base=2)
        ax.set_xticks([2**p for p in powers], [f'$2^{{{p}}}$' for p in powers])
        ax.set_title(f'sigma = {sigma}')
        ax.set_xlabel('word length n')
        ax.set_ylabel('microseconds / implicit output word')
        ax.grid(alpha=.25)
        ax.legend(fontsize=8,ncol=2)
    overview.suptitle('Generation + indicator construction + exact output scan\n'
        'Three seed medians; error bars = seed min/max')
    overview.tight_layout()
    overview.savefig(output/'all_sigmas_total.png',dpi=170)
    plt.close(overview)
    for sigma in sigmas:
        fig,axes=plt.subplots(1,3,figsize=(18,5))
        for method in METHODS:
            group=[r for r in summary if r['sigma']==sigma and r['method']==method]
            xs=[r['n'] for r in group]
            ys=[r['total_us'] for r in group]
            axes[0].errorbar(xs,ys,yerr=[[r['total_us']-r['min_seed_us'] for r in group],
                [r['max_seed_us']-r['total_us'] for r in group]],marker='o',capsize=3,label=method)
            axes[1].plot(xs,[r['factor_us'] for r in group],marker='o',label=method)
            axes[2].plot(xs,[r['generation_us'] for r in group],marker='o',label=method)
        for ax,title in zip(axes,['Generation + backend + output scan',
                                  'Post-SA factorization only','Random Lyndon generation only']):
            ax.set_xscale('log',base=2)
            ax.set_xticks([2**p for p in powers], [f'$2^{{{p}}}$' for p in powers])
            ax.set_xlabel('word length n')
            ax.set_ylabel('microseconds / implicit output word')
            ax.set_title(title)
            ax.grid(alpha=.25)
        axes[0].legend(fontsize=9)
        axes[2].set_ylim(bottom=0)
        fig.suptitle(f'sigma = {sigma}; seed medians; total error bars = seed min/max')
        fig.tight_layout()
        fig.savefig(output/f'sigma{sigma}_factorial.png',dpi=160)
        plt.close(fig)

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--binary',type=Path,default=Path('build-win/lz_factorial_generated.exe'))
    parser.add_argument('--output',type=Path,default=Path('benchmarks/results/lz_factorial_generated_2026-10-07'))
    parser.add_argument('--powers',type=int,nargs='+',default=[10,14,18,20,22,24])
    parser.add_argument('--sigmas',type=int,nargs='+',default=[2,3,4,26])
    parser.add_argument('--seeds',type=int,nargs='+',default=[20261007,20365736,20470465])
    parser.add_argument('--core',type=int,default=2)
    parser.add_argument('--analyze-only',action='store_true')
    parser.add_argument('--rerun-points',nargs='*',default=[],
                        help='Replace selected sigma:power cells, preserving the old raw CSV')
    args=parser.parse_args()
    args.output.mkdir(parents=True,exist_ok=True)
    raw=args.output/'raw.csv'
    rows=list(csv.DictReader(raw.open(encoding='utf-8',newline=''))) if raw.exists() else []
    if args.rerun_points:
        points={tuple(map(int,x.split(':'))) for x in args.rerun_points}
        backup='raw_superseded_'+time.strftime('%Y%m%d_%H%M%S')+'.csv'
        save_csv(args.output/backup,rows,HEADER)
        rows=[r for r in rows if (int(r['sigma']),int(r['n']).bit_length()-1) not in points]
        save_csv(raw,rows,HEADER)
        (args.output/'rerun_log.json').write_text(json.dumps(dict(points=sorted(points),
            superseded_raw=backup,reason='Independent validation overlapped initial timing; '
            'replace the complete sigma=4 and sigma=26 cells at n=2^18'),indent=2),encoding='utf-8')
    if not args.analyze_only:
        metadata=dict(vars(args),binary=str(args.binary.resolve()),output=str(args.output.resolve()),
            start_memory=memory(),started=time.strftime('%Y-%m-%d %H:%M:%S'),
            generation='bench::make_workload Uniform; primitive rejection + least rotation + hash',
            repeats=3,profile_repeats=1,warmups=1)
        (args.output/'manifest.json').write_text(json.dumps(metadata,indent=2),encoding='utf-8')
        done={(int(r['sigma']),int(r['n']),int(r['seed']),r['method']) for r in rows}
        for power in args.powers:
            n=2**power
            for sigma in args.sigmas:
                changed=False
                for seed in args.seeds:
                    order=METHODS.copy()
                    random.Random(seed+sigma*100000+power).shuffle(order)
                    for method in order:
                        if (sigma,n,seed,method) in done: continue
                        # A conservative free-memory check, not a peak-memory estimate.
                        if memory()['available_physical'] < 100*n+512*1024**2:
                            raise RuntimeError(f'insufficient available physical memory at n={n}')
                        samples=max(1,262144//n)
                        cmd=[str(args.binary),str(n),str(sigma),str(samples),'3',str(seed),
                             str(args.core),method,'1']
                        print(f'START sigma={sigma} n=2^{power} seed={seed} {method}',flush=True)
                        start=time.monotonic()
                        result=subprocess.run(cmd,capture_output=True,text=True,check=True)
                        values=next(csv.reader([result.stdout.strip()]))
                        if len(values)!=len(HEADER): raise RuntimeError(result.stdout+result.stderr)
                        row=dict(zip(HEADER,values))
                        rows.append(row)
                        changed=True
                        with raw.open('a',encoding='utf-8',newline='') as f:
                            writer=csv.DictWriter(f,fieldnames=HEADER)
                            if f.tell()==0: writer.writeheader()
                            writer.writerow(row)
                        print(f"DONE sigma={sigma} n=2^{power} {method}: "
                              f"{float(row['ns_per_output'])/1000:.6f} us/output "
                              f"({time.monotonic()-start:.1f}s)",flush=True)
                if changed: analyze(args.output,rows,args.sigmas,args.powers)
    analyze(args.output,rows,args.sigmas,args.powers)
    expected={(sigma,2**power,seed,method) for sigma in args.sigmas for power in args.powers
              for seed in args.seeds for method in METHODS}
    completed={(int(r['sigma']),int(r['n']),int(r['seed']),r['method']) for r in rows}
    missing=expected-completed
    completion=dict(powers=args.powers,sigmas=args.sigmas,seeds=args.seeds,
        expected_rows=len(expected),completed_rows=len(expected & completed),
        complete=not missing,missing=[list(x) for x in sorted(missing)])
    (args.output/'completion.json').write_text(json.dumps(completion,indent=2),encoding='utf-8')
    if missing: raise RuntimeError(f'{len(missing)} requested measurements are missing')
    print(f'COMPLETE {len(rows)} rows; {args.output}',flush=True)

if __name__=='__main__': main()
