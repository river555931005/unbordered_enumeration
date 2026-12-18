#!/usr/bin/env python3
"""Paired fresh-process crossing ablations and the unmodified EF runs library."""
import argparse
import csv
import ctypes
import hashlib
import json
import platform
import random
import statistics
import subprocess
import time
from pathlib import Path

METHODS = ['AB-linked', 'AB-stack', 'logical', 'reuse', 'fused', 'reuse-fused', 'EF-author']
PHASES = {
    'Generation': ['generation_ns'],
    'Setup': ['reset_ns','doubled_ns','coverage_ns','bucket_ns'],
    'SA': ['sa_ns'],
    'Post-SA': ['plcp_ns','lcp_ns','factor_postprocess_ns'],
    'Crossing': ['crossing_ns'],
    'Propagation': ['propagation_ns'],
    'EF runs': ['runs_build_ns'],
    'EF coverage': ['runs_coverage_ns'],
    'Finish + scan': ['finish_ns','scan_ns'],
}

def memory():
    class Status(ctypes.Structure):
        _fields_ = [('length',ctypes.c_ulong),('load',ctypes.c_ulong)] + [
            (x,ctypes.c_ulonglong) for x in ['total','available','page_total','page_available',
                                           'virtual_total','virtual_available','extended']]
    status = Status()
    status.length = ctypes.sizeof(status)
    if not ctypes.windll.kernel32.GlobalMemoryStatusEx(ctypes.byref(status)):
        raise OSError('GlobalMemoryStatusEx failed')
    return dict(total=status.total,available=status.available,load=status.load)

def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def save_csv(path, rows):
    with path.open('w',encoding='utf-8',newline='') as f:
        writer = csv.DictWriter(f,fieldnames=list(rows[0]))
        writer.writeheader()
        writer.writerows(rows)

def verify(rows):
    groups, seen = {}, set()
    for r in rows:
        key = (r['family'],int(r['sigma']),int(r['n']),int(r['seed']))
        assert key+(r['method'],) not in seen, 'duplicate cell'
        seen.add(key+(r['method'],))
        evidence = tuple(int(r[k]) for k in ['outputs','checksum','input_hash'])
        assert evidence[0] > 0
        assert key not in groups or groups[key] == evidence, f'cross-method mismatch {key}'
        groups[key] = evidence

def analyze(output, rows, sigmas, powers):
    import matplotlib
    matplotlib.use('Agg')
    import matplotlib.pyplot as plt
    verify(rows)
    summary, grouped = [], {}
    for r in rows:
        grouped.setdefault((r['family'],int(r['sigma']),int(r['n']),r['method']),[]).append(r)
    for (family,sigma,n,method), group in sorted(grouped.items()):
        normalized = lambda key: [int(r[key])/int(r['outputs'])/1000 for r in group]
        row = dict(family=family,sigma=sigma,n=n,power=n.bit_length()-1,method=method,seeds=len(group))
        for key in ['total_ns','backend_ns','generation_ns','scan_ns','crossing_ns',
                    'runs_build_ns','runs_coverage_ns']:
            name = key.replace('_ns','_us')
            values = normalized(key)
            row[name] = statistics.mean(values)
            if key in ['total_ns','backend_ns','crossing_ns']:
                row['min_'+name],row['max_'+name] = min(values),max(values)
        for label, fields in PHASES.items():
            row[label] = statistics.mean(sum(int(r[k]) for k in fields)/int(r['outputs'])/1000
                                         for r in group)
        row['profile_sum_us'] = sum(row[k] for k in PHASES)
        for key in ['peak_working_set_bytes','peak_commit_bytes']:
            row[key.replace('_bytes','_mib')] = max(int(r[key]) for r in group)/2**20
        summary.append(row)
    save_csv(output/'summary.csv',summary)
    lookup = {(r['family'],r['sigma'],r['n'],r['method']):r for r in summary}
    effects=[]
    for family,sigma,n in sorted({(r['family'],r['sigma'],r['n']) for r in summary}):
        base = lookup.get((family,sigma,n,'AB-stack'))
        if base is None: continue
        for method in METHODS:
            if method == 'AB-stack': continue
            after = lookup.get((family,sigma,n,method))
            if after is None: continue
            effects.append(dict(family=family,sigma=sigma,n=n,method=method,
                baseline_total_us=base['total_us'],after_total_us=after['total_us'],
                saved_total_us=base['total_us']-after['total_us'],
                saved_total_pct=100*(1-after['total_us']/base['total_us']),
                baseline_crossing_us=base['crossing_us'],after_crossing_us=after['crossing_us'],
                saved_crossing_us=base['crossing_us']-after['crossing_us'] if method!='EF-author' else '',
                saved_crossing_pct=100*(1-after['crossing_us']/base['crossing_us']) if method!='EF-author' else '',
                peak_working_set_mib=after['peak_working_set_mib']))
    if effects: save_csv(output/'effects.csv',effects)
    figures = output/'per_point'
    figures.mkdir(exist_ok=True)
    colors=plt.rcParams['axes.prop_cycle'].by_key()['color']
    paths=[]
    for family,sigma,n in sorted({(r['family'],r['sigma'],r['n']) for r in summary}):
        group = [lookup.get((family,sigma,n,m)) for m in METHODS]
        if any(r is None for r in group): continue
        fig,axes=plt.subplots(1,2,figsize=(14,6))
        for ax,mode in zip(axes,['total','phases']):
            if mode == 'total':
                ys=[r['total_us'] for r in group]
                ax.bar(range(len(METHODS)),ys,color=[colors[i] for i in range(len(METHODS))],
                    yerr=[[r['total_us']-r['min_total_us'] for r in group],
                          [r['max_total_us']-r['total_us'] for r in group]],capsize=3)
                ax.set_title('Direct total: generation + backend + output scan')
            else:
                ys=[0.]*len(METHODS)
                for i,label in enumerate(PHASES):
                    heights=[r[label] for r in group]
                    ax.bar(range(len(METHODS)),heights,bottom=ys,label=label,color=colors[i])
                    ys=[a+b for a,b in zip(ys,heights)]
                ax.set_title('Disjoint measured phases (separate profile pass)')
            for i,y in enumerate(ys): ax.text(i,y,f'{y:.4f}',ha='center',va='bottom',fontsize=9)
            ax.set_ylim(0,max(ys)*1.23)
            ax.set_xticks(range(len(METHODS)),METHODS,rotation=30,ha='right')
            ax.set_ylabel('microseconds / implicit output word')
            ax.grid(axis='y',alpha=.2)
            ax.set_axisbelow(True)
        handles,labels=axes[1].get_legend_handles_labels()
        fig.legend(handles,labels,loc='upper center',bbox_to_anchor=(.5,.88),ncol=5,fontsize=9,frameon=False)
        fig.suptitle(f'{family}: sigma={sigma}, n=2^{n.bit_length()-1} ({n:,})',y=.98)
        fig.text(.5,.02,'Arithmetic seed means; total whiskers = seed ranges. EF replaces LZ, not just crossing.',
                 ha='center',fontsize=9)
        fig.tight_layout(rect=(0,.05,1,.77))
        name=f'{family}_sigma{sigma}_n{n}.png'
        fig.savefig(figures/name,dpi=160)
        plt.close(fig)
        paths.append((family,sigma,n,name))
    # Trends: actual times, never ratios. Keep detection separate from generation-inclusive total.
    uniform_sigmas=sorted({r['sigma'] for r in summary if r['family']=='uniform'})
    if uniform_sigmas:
        fig,axes=plt.subplots(len(uniform_sigmas),2,figsize=(14,3.6*len(uniform_sigmas)),squeeze=False)
        for axs,sigma in zip(axes,uniform_sigmas):
            for ax,key,title in zip(axs,['total_us','backend_us'],['Direct generation-inclusive total','Profiled complete backend']):
                for method in METHODS:
                    group=sorted([r for r in summary if r['family']=='uniform' and r['sigma']==sigma and r['method']==method],key=lambda r:r['n'])
                    ax.plot([r['n'] for r in group],[r[key] for r in group],marker='o',label=method)
                ax.set_xscale('log',base=2)
                ax.set_xticks([2**p for p in powers],[f'$2^{{{p}}}$' for p in powers])
                ax.set_title(f'sigma={sigma}: {title}')
                ax.set_ylabel('microseconds / implicit output word')
                ax.grid(alpha=.2)
                ax.set_ylim(bottom=0)
        axes[0,0].legend(ncol=3,fontsize=8)
        fig.tight_layout()
        fig.savefig(output/'all_sigmas_times.png',dpi=160)
        plt.close(fig)
    report=['# Crossing 與 Ellert–Fischer 實驗','',
        '所有時間均為 μs／實際 implicit output word；每個 seed 先取重複計時中位數，再取 seeds 算術平均。',
        '同一個 family、σ、n、seed 的所有方法，輸入 hash、輸出數與 rotation checksum 必須完全相同。',
        '這是抽樣 Lyndon parents，不是完整枚舉。所有方法重新量測，未混入 10/07 數據。','',
        'AB-linked / AB-stack：原有 shared crossing；reuse：跨輸入重用、邏輯長度、緩衝區只增不減；',
        'logical：只改成明確邏輯長度、可內聯 helper；不重用且不融合，作為實作重構的控制組。',
        'fused：融合 left LP text scan 與候選檢查，但不跨輸入保留；reuse-fused：兩者合併；',
        'EF-author：固定版本的作者完整 runs.hpp，含輸出 grouping/dedup/merge/shrink，沒有自行替換線性 LCE。','',
        '總時間含隨機 Lyndon 生成、完整後端、完整 indicator scan/checksum 和輸入銷毀；',
        '一趟 warm-up 後以重用同一 scratch 計時，故主要反映 steady-state。',
        '分段來自另外的 profile pass，不強制加總等於直接總時間；backend_ns 是包住內部分段的計時，不再加入分段總和。',
        'EF 不使用 LZ crossing，不能將其 crossing=0 解釋為 crossing 優化 100%。',
        'EF 與 LZ 共用原有 coverage/finish；因此 EF 演算法本身線性，不代表共用 coverage 的整合版自動繼承同一嚴格界。',
        '記憶體是每種方法獨立程序、含 warm-up/生成/profile 的 OS 尖峰 working set 與尖峰 commit，不是僅資料結構大小。','',
        '相對 AB-stack 的收益包含 helper 重構；相對 logical 的差值才能進一步隔離陣列重用／融合。',
        '已測逐一 witness 順序、early stop、窮舉 KMP differential，以及大週期字串。測試細節見 verification.txt。','',
        '## 實測時間','',
        '| family | σ | n | method | total | backend | crossing | EF runs | peak WS MiB |',
        '|---|---:|---:|---|---:|---:|---:|---:|---:|']
    for r in summary:
        report.append(f"| {r['family']} | {r['sigma']} | {r['n']:,} | {r['method']} | {r['total_us']:.6f} | "
            f"{r['backend_us']:.6f} | {r['crossing_us']:.6f} | {r['runs_build_us']:.6f} | {r['peak_working_set_mib']:.1f} |")
    report += ['', '## 圖表','', '[實際時間趨勢](all_sigmas_times.png)；[原始紀錄](raw.csv)；[優化差值](effects.csv)。','',
               '| family | σ | n | 比較圖 |','|---|---:|---:|---|']
    for family,sigma,n,name in paths:
        report.append(f'| {family} | {sigma} | {n:,} | [時間與分段](per_point/{name}) |')
    report.insert(1, 'Bounds-safe round: all LZ baselines and helpers include the same KMP bounds fixes; pre-fix data is superseded.')
    (output/'report.md').write_text('\n'.join(report)+'\n',encoding='utf-8')

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--binary',type=Path,default=Path('build-win/crossing_runs_experiment.exe'))
    parser.add_argument('--output',type=Path,default=Path('benchmarks/results/crossing_runs_idle_2026-10-15'))
    parser.add_argument('--powers',type=int,nargs='+',default=[10,14,18,20,22,24])
    parser.add_argument('--sigmas',type=int,nargs='+',default=[2,3,4,26])
    parser.add_argument('--seeds',type=int,nargs='+',default=[20261015,20365744,20470473])
    parser.add_argument('--families',nargs='+',default=['uniform'])
    parser.add_argument('--methods',nargs='+',choices=METHODS,default=METHODS)
    parser.add_argument('--repeats',type=int,default=3)
    parser.add_argument('--profile-repeats',type=int,default=1)
    parser.add_argument('--sample-symbols',type=int,default=262144)
    parser.add_argument('--core',type=int,default=2)
    parser.add_argument('--timeout',type=int,default=300)
    parser.add_argument('--analyze-only',action='store_true')
    args=parser.parse_args()
    args.output.mkdir(parents=True,exist_ok=True)
    raw=args.output/'raw.csv'
    rows=list(csv.DictReader(raw.open(encoding='utf-8'))) if raw.exists() else []
    verify(rows)
    binary_hash=sha(args.binary)
    manifest_path=args.output/'manifest.json'
    if not args.analyze_only:
        config={k:v for k,v in vars(args).items() if k not in ['binary','output','analyze_only']}
        if manifest_path.exists():
            manifest=json.loads(manifest_path.read_text(encoding='utf-8'))
            if manifest['binary_sha256']!=binary_hash or manifest['config']!=config:
                raise RuntimeError('resume requires identical executable and protocol; use a new output directory')
        else:
            sources={str(p):sha(p) for p in [Path('src/run_structure/repetition.cpp'),
                Path('src/run_structure/repetition.h'),Path('src/string_utils/KMP_LP.cpp'),
                Path('src/string_utils/KMP_LP.h'),
                Path('src/run_structure/crossing_experimental.h'),Path('src/third_party/ellert_fischer/runs.hpp'),
                Path('benchmarks/crossing_runs_experiment.cpp'),Path(__file__)]}
            manifest=dict(started=time.strftime('%Y-%m-%d %H:%M:%S'),config=config,
                binary=str(args.binary.resolve()),binary_sha256=binary_hash,sources=sources,
                platform=platform.platform(),start_memory=memory(),ef_commit='065dfae01cccc8fa7fa8b116cfa91f272c0b22ba',
                bounds_fix='LP pattern limit; LS pattern left limit; LS text nonnegative lookup',
                supersedes='crossing_runs_2026-10-15: pre-fix; crossing_runs_bounds_fixed_2026-10-15: interrupted after user confirmed competing work',
                background_load='User reports competing work ended before this fresh full-grid run; core pinned, frequency not locked')
            manifest_path.write_text(json.dumps(manifest,indent=2),encoding='utf-8')
        done={(r['family'],int(r['sigma']),int(r['n']),int(r['seed']),r['method']) for r in rows}
        for family in args.families:
            for power in args.powers:
                n=2**power
                for sigma in (args.sigmas if family in ['uniform','near_periodic'] else [2]):
                    for seed in args.seeds:
                        order=list(args.methods)
                        random.Random(seed+sigma*100000+power).shuffle(order)
                        for method in order:
                            key=(family,sigma,n,seed,method)
                            if key in done: continue
                            # Headroom prevents forcing a large EF run into swapping.
                            if memory()['available'] < 200*n+512*2**20:
                                raise RuntimeError(f'insufficient free memory for n={n}; completed data retained')
                            cmd=[str(args.binary.resolve()),str(n),str(sigma),str(max(1,args.sample_symbols//n)),
                                 str(args.repeats),str(seed),str(args.core),method,str(args.profile_repeats),family]
                            print(f'START {family} sigma={sigma} n=2^{power} seed={seed} {method}',flush=True)
                            begin=time.monotonic()
                            result=subprocess.run(cmd,capture_output=True,text=True,timeout=args.timeout)
                            if result.returncode:
                                raise RuntimeError(f'{cmd}: {result.stderr} {result.stdout}')
                            row=json.loads(result.stdout)
                            verify(rows+[row])
                            with raw.open('a',encoding='utf-8',newline='') as f:
                                writer=csv.DictWriter(f,fieldnames=list(row))
                                if f.tell()==0: writer.writeheader()
                                writer.writerow(row)
                            rows.append(row)
                            done.add(key)
                            print(f"DONE {time.monotonic()-begin:.2f}s, {row['total_ns']/row['outputs']/1000:.5f} us/output, "
                                  f"peak WS {row['peak_working_set_bytes']/2**20:.1f} MiB",flush=True)
        expected=len(args.seeds)*len(args.methods)*len(args.powers)*sum(
            len(args.sigmas) if f in ['uniform','near_periodic'] else 1 for f in args.families)
        assert len(rows)==expected, (len(rows),expected)
        (args.output/'completion.json').write_text(json.dumps(dict(rows=len(rows),expected=expected,
            completed=time.strftime('%Y-%m-%d %H:%M:%S'),raw_sha256=sha(raw),end_memory=memory()),indent=2),encoding='utf-8')
    analyze(args.output,rows,args.sigmas,args.powers)
    print(f'COMPLETE {len(rows)} measurements: {args.output / "report.md"}',flush=True)

if __name__=='__main__':
    main()
