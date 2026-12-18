#!/usr/bin/env python3
"""Fresh-process paired benchmark for exact adaptive crossing; immutable runs."""
import argparse
import csv
import hashlib
import json
import os
import platform
import random
import statistics as st
import subprocess
import time
import zipfile
from pathlib import Path
from run_crossing_runs_experiment import memory, save_csv

METHODS = ['base', 'control', 'adaptive']
TOP = ['reset','doubled','coverage_init','sa','post_sa','buckets_init',
       'crossing','propagation','finish','release']
STAGES = {
    'Generation':['generation'], 'Setup':['reset','doubled','coverage_init','buckets_init'],
    'SA':['sa'], 'Post-SA':['post_sa'], 'Crossing':['crossing'],
    'Propagation':['propagation'], 'Finish + scan':['finish','scan'],
    'Release + residual':['release','backend_residual'],
}
LABELS = {'base':'Existing AB-stack', 'control':'Shared control', 'adaptive':'Adaptive exact'}
COLORS = {'base':'#8090a0', 'control':'#3274a1', 'adaptive':'#1a9c72'}
MAIN_METHOD = 'adaptive'
REFERENCES = ['base','control']
DEFAULT_BINARY = Path('build-win/crossing_adaptive.exe')
PROTOCOL = Path('benchmarks/CROSSING_ADAPTIVE_PROTOCOL.md')
EXTRA_SOURCES = []
EXPERIMENT = 'adaptive'
OVERVIEW_METHODS = None

def sha(path): return hashlib.sha256(path.read_bytes()).hexdigest()
def read(path): return list(csv.DictReader(path.open(encoding='utf-8'))) if path.exists() else []
def key(r): return (r['family'],int(r['sigma']),int(r['n']),int(r['seed']),r['method'])
def val(r,field): return int(r[field])/int(r['outputs'])/1000

def verify(rows):
    seen=set(); groups={}; counters={}
    for r in rows:
        k=key(r); assert k not in seen,k; seen.add(k)
        identity=tuple(int(r[f]) for f in ['samples','outputs','checksum','input_hash'])
        assert identity[1]>0,k
        assert groups.setdefault(k[:4],identity)==identity,k
        if r['method']!='base':
            c=tuple(int(r[f]) for f in ['count_cross_stored','count_prop_stored','count_boundaries','count_factors','count_window_characters'])
            assert counters.setdefault(k[:4],c)==c,(k,'witness-count mismatch')
            assert int(r['count_character_comparisons']) <= int(r['budget'])*int(r['count_window_characters']),k
        for mode in ['coarse','detail']:
            if mode=='detail' and not int(r['detailed']): continue
            backend=int(r[mode+'_backend_ns'])
            assert backend >= sum(int(r[mode+'_'+s+'_ns']) for s in TOP),(k,mode,'backend accounting')
            if mode=='detail':
                assert int(r[mode+'_crossing_ns']) >= sum(int(r[mode+'_'+s+'_ns']) for s in ['left_pass','right_pass','fallback']),(k,mode,'nested accounting')
    return seen

def cases(args):
    for family in args.families:
        sigmas=[2] if family in ['fibonacci','thue_morse','almost_unary'] else args.sigmas
        for power in args.powers:
            for sigma in sigmas:
                for index,seed in enumerate(args.seeds):
                    order=METHODS.copy()
                    random.Random(sigma*100000+power+sum(map(ord,family))).shuffle(order)
                    shift=index%len(order); order=order[shift:]+order[:shift]
                    for method in order: yield family,sigma,power,seed,method

def analyze(root,rows):
    verify(rows); grouped={}; rawlookup={key(r):r for r in rows}
    for r in rows: grouped.setdefault((r['family'],int(r['sigma']),int(r['n']),r['method']),[]).append(r)
    summary=[]
    for (family,sigma,n,method),group in sorted(grouped.items()):
        x=dict(family=family,sigma=sigma,n=n,method=method,seeds=len(group),
               outputs_min=min(int(r['outputs']) for r in group),outputs_max=max(int(r['outputs']) for r in group),
               peak_ws_mib=max(int(r['peak_working_set_bytes']) for r in group)/2**20)
        for f in group[0]:
            selected=[r for r in group if not f.startswith('detail_') or int(r['detailed'])]
            if f.endswith('_ns'):
                x[f[:-3]+'_us']=st.mean(val(r,f) for r in selected) if selected else 0.
            elif f.startswith('count_'):
                x[f]=st.mean(int(r[f]) for r in group)
        totals=[val(r,'total_ns') for r in group]
        crossing=[val(r,'coarse_crossing_ns') for r in group]
        x.update(total_us=st.mean(totals),min_total_us=min(totals),max_total_us=max(totals),
                 min_crossing_us=min(crossing),max_crossing_us=max(crossing))
        x['coarse_backend_residual_us']=x['coarse_backend_us']-sum(x['coarse_'+s+'_us'] for s in TOP)
        for label,stages in STAGES.items(): x[label]=sum(x['coarse_'+s+'_us'] for s in stages)
        summary.append(x)
    save_csv(root/'summary.csv',summary)
    comparisons=[]
    for family,sigma,n in sorted({k[:3] for k in grouped}):
        group={r['method']:r for r in summary if (r['family'],r['sigma'],r['n'])==(family,sigma,n)}
        if set(group)!=set(METHODS): continue
        for before in REFERENCES:
            a,b=group[before],group[MAIN_METHOD]
            x=dict(family=family,sigma=sigma,n=n,before=before,after=MAIN_METHOD)
            for f in ['total_us','coarse_crossing_us','coarse_propagation_us']:
                x['before_'+f]=a[f]; x['after_'+f]=b[f]; x['saved_'+f]=a[f]-b[f]
                x['saved_'+f+'_pct']=100*(a[f]-b[f])/a[f]
            seeds=sorted({k[3] for k in rawlookup if k[:3]==(family,sigma,n)})
            wins=sum(val(rawlookup[(family,sigma,n,seed,before)],'total_ns')>
                     val(rawlookup[(family,sigma,n,seed,MAIN_METHOD)],'total_ns') for seed in seeds)
            x.update(winning_seeds=wins,seeds=len(seeds))
            comparisons.append(x)
    save_csv(root/'comparisons.csv',comparisons)
    diagnostics=dict(rows=len(rows),median_repeat_max_min=st.median(int(r['max_repeat_ns'])/int(r['min_repeat_ns']) for r in rows),
        max_repeat_max_min=max(int(r['max_repeat_ns'])/int(r['min_repeat_ns']) for r in rows),
        rows_above_1p25=sum(int(r['max_repeat_ns'])>1.25*int(r['min_repeat_ns']) for r in rows))
    (root/'timing_diagnostics.json').write_text(json.dumps(diagnostics,indent=2),encoding='utf-8')
    plot(root,summary)
    description = ('base = 原 AB-stack；00 = shared 控制組；01 = 僅 cap；10 = 僅 demand；11 = demand + cap。'
                   if EXPERIMENT=='demand' else
                   'base = 原 AB-stack；control = 同一新管線使用舊 shared crossing；adaptive = 有比較量上限的零預建表路徑。')
    report=['# Exact crossing：測量結果','',
        '所有時間皆為 μs / 實際 implicit output word，包含生成、canonicalization、backend、indicator 掃描/checksum。',
        '每格 fresh process、core 2、1 warm-up、3 次直接總時間取中位數；跨 seeds 取平均。',
        '分段另跑一趟，不能強迫其加總等於未插樁總時間；左右 pass/fallback 是 crossing 的內含診斷，不重複相加。',
        description,
        '新演算法不改 parser、coverage、propagation 或輸出語意；無 SIMD。','',
        '| family | σ | n | method | total | crossing | propagation | actual K range | peak WS MiB |',
        '|---|---:|---:|---|---:|---:|---:|---|---:|']
    for r in summary:
        report.append(f"| {r['family']} | {r['sigma']} | {r['n']:,} | {r['method']} | {r['total_us']:.6f} | {r['coarse_crossing_us']:.6f} | {r['coarse_propagation_us']:.6f} | {r['outputs_min']:,}–{r['outputs_max']:,} | {r['peak_ws_mib']:.1f} |")
    report += ['','## 直接比較','',
        '| family | σ | n | before | total before → adaptive | crossing before → adaptive | total saved | winning seeds |',
        '|---|---:|---:|---|---|---|---:|---|']
    for r in comparisons:
        report.append(f"| {r['family']} | {r['sigma']} | {r['n']:,} | {r['before']} | {r['before_total_us']:.6f} → {r['after_total_us']:.6f} | {r['before_coarse_crossing_us']:.6f} → {r['after_coarse_crossing_us']:.6f} | {r['saved_total_us_pct']:.2f}% | {r['winning_seeds']}/{r['seeds']} |")
    report += ['','[原始資料](raw.csv) · [平均與所有分段](summary.csv) · [配對差值](comparisons.csv) · [全部圖](figures.zip)','',
        '這是抽樣 parent 的逐 rotation implicit enumeration，不是窮舉所有 σⁿ 字串，也不將 n 當成輸出個數。',
        '大 n 每個 seed 只有一個 parent；不同 n/σ 的每 output 時間也受實際 unbordered rotation 密度影響。',
        '理論、fallback 與 witness 不變性的論證見 source_snapshot.zip 內 '+PROTOCOL.name+'。','']
    (root/'report.md').write_text('\n'.join(report),encoding='utf-8')
    with zipfile.ZipFile(root/'figures.zip','w',zipfile.ZIP_DEFLATED) as z:
        for p in sorted(root.rglob('*.png')): z.write(p,p.relative_to(root))

def plot(root,summary):
    import matplotlib
    matplotlib.use('Agg')
    import matplotlib.pyplot as plt
    (root/'per_point').mkdir(exist_ok=True)
    for family,sigma,n in sorted({(r['family'],r['sigma'],r['n']) for r in summary}):
        d={r['method']:r for r in summary if (r['family'],r['sigma'],r['n'])==(family,sigma,n)}
        methods=[m for m in METHODS if m in d]
        fig,axes=plt.subplots(1,3,figsize=(17,6))
        for ax,field,title,minimum,maximum in [
            (axes[0],'total_us','Uninstrumented total (generation included)','min_total_us','max_total_us'),
            (axes[1],'coarse_crossing_us','Crossing only (separate coarse pass)','min_crossing_us','max_crossing_us')]:
            ys=[d[m][field] for m in methods]
            ax.bar(range(len(methods)),ys,color=[COLORS[m] for m in methods],
                yerr=[[d[m][field]-d[m][minimum] for m in methods],[d[m][maximum]-d[m][field] for m in methods]],capsize=4)
            for i,y in enumerate(ys): ax.text(i,y,f'{y:.4f}',ha='center',va='bottom')
            ax.set_title(title,fontsize=11)
        bottom=[0.]*len(methods)
        for label in STAGES:
            hs=[d[m][label] for m in methods]
            axes[2].bar(range(len(methods)),hs,bottom=bottom,label=label)
            bottom=[a+b for a,b in zip(bottom,hs)]
        axes[2].set_title('Disjoint stages (separate coarse pass)',fontsize=11)
        for ax in axes:
            ax.set_xticks(range(len(methods)),[LABELS[m] for m in methods],rotation=18,ha='right')
            ax.set_ylabel('microseconds / implicit output word'); ax.grid(axis='y',alpha=.2); ax.set_axisbelow(True)
            ax.set_ylim(0,ax.get_ylim()[1]*1.17)
        handles,labels=axes[2].get_legend_handles_labels()
        fig.legend(handles,labels,ncol=4,loc='upper center',bbox_to_anchor=(.5,.91),frameon=False)
        fig.suptitle(f'Exact crossing redesign | {family}, sigma={sigma}, n=2^{n.bit_length()-1} ({n:,})')
        fig.text(.5,.015,'Seed means; whiskers = seed ranges. Same actual outputs/checksum. Profiling and direct totals are separate passes.',ha='center',fontsize=10)
        fig.tight_layout(rect=(0,.05,1,.81))
        fig.savefig(root/'per_point'/f'{family}_sigma{sigma}_n{n}.png',dpi=150); plt.close(fig)
    uniform=[r for r in summary if r['family']=='uniform']
    if not uniform: return
    largest=max(r['n'] for r in uniform)
    d={(r['sigma'],r['method']):r for r in uniform if r['n']==largest}
    sigmas=sorted({s for s,m in d})
    overview=OVERVIEW_METHODS or METHODS
    fig,axes=plt.subplots(1,2,figsize=(17,6.5)); width=.76/len(overview)
    for ax,field,title in [(axes[0],'total_us','Total time: generation + backend + output scan'),
                            (axes[1],'coarse_crossing_us','Crossing only: separate coarse profile')]:
        for j,m in enumerate(overview):
            xs=[i+(j-(len(overview)-1)/2)*width for i in range(len(sigmas))]; ys=[d[s,m][field] for s in sigmas]
            ax.bar(xs,ys,width,color=COLORS[m],label=LABELS[m])
            for x,y in zip(xs,ys): ax.text(x,y,f'{y:.3f}',ha='center',va='bottom',fontsize=8)
        ax.set_xticks(range(len(sigmas)),[str(s) for s in sigmas]); ax.set_xlabel('Alphabet size (sigma)')
        ax.set_ylabel('microseconds / implicit output word'); ax.set_title(title,fontsize=11)
        ax.grid(axis='y',alpha=.2); ax.set_axisbelow(True); ax.set_ylim(0,ax.get_ylim()[1]*1.1)
    fig.suptitle(f'Adaptive exact crossing | n=2^{largest.bit_length()-1} ({largest:,})')
    fig.legend(*axes[0].get_legend_handles_labels(),loc='upper center',bbox_to_anchor=(.5,.94),ncol=len(overview),frameon=False)
    fig.text(.5,.02,'Same parser, witnesses, propagation and output. No SIMD. Main versions shown; every treatment is retained in per-point plots and tables.',ha='center',fontsize=10)
    fig.tight_layout(rect=(0,.05,1,.87)); fig.savefig(root/'largest_n.png',dpi=160); plt.close(fig)
    fig,axes=plt.subplots(2,4,figsize=(17,8.5)); axes=list(axes.flat)
    for ax,sigma in zip(axes,sigmas):
        ns=sorted({r['n'] for r in uniform if r['sigma']==sigma})
        for method in METHODS:
            points={r['n']:r for r in uniform if r['sigma']==sigma and r['method']==method}
            ax.plot(ns,[points[n]['total_us'] for n in ns],'-o',color=COLORS[method],label=LABELS[method],ms=4)
        ax.set_xscale('log',base=2); ax.set_xticks(ns,[f'$2^{{{n.bit_length()-1}}}$' for n in ns])
        ax.set_title(f'sigma={sigma}'); ax.set_ylabel('microseconds / implicit output'); ax.grid(alpha=.2)
    for ax in axes[len(sigmas):]: ax.axis('off')
    fig.suptitle('Actual total time across n (generation included; not a ratio plot)')
    fig.legend(*axes[0].get_legend_handles_labels(),loc='upper center',bbox_to_anchor=(.5,.95),ncol=len(METHODS),frameon=False)
    fig.tight_layout(rect=(0,.02,1,.9)); fig.savefig(root/'trend.png',dpi=150); plt.close(fig)

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--output',type=Path,required=True)
    p.add_argument('--binary',type=Path,default=DEFAULT_BINARY)
    p.add_argument('--powers',type=int,nargs='+',default=[14,18,20,22,24])
    p.add_argument('--sigmas',type=int,nargs='+',default=[2,3,4,8,16,26,52])
    p.add_argument('--seeds',type=int,nargs='+',default=[20261016,20365745,20470474])
    p.add_argument('--detail-seeds',type=int,nargs='*',default=[20261016])
    p.add_argument('--families',nargs='+',default=['uniform'])
    p.add_argument('--sample-symbols',type=int,default=262144)
    p.add_argument('--repeats',type=int,default=3); p.add_argument('--core',type=int,default=2)
    p.add_argument('--budget',type=int,default=8); p.add_argument('--timeout',type=int,default=600)
    p.add_argument('--analyze-only',action='store_true'); a=p.parse_args()
    root=a.output; root.mkdir(parents=True,exist_ok=True); raw=root/'raw.csv'; rows=read(raw); done=verify(rows)
    if not a.analyze_only:
        config={k:v for k,v in vars(a).items() if k not in ['output','binary','analyze_only']}
        files=[Path('CMakeLists.txt'),Path(__file__),Path('benchmarks/crossing_adaptive.cpp'),
               Path('benchmarks/bench_common.h'),PROTOCOL,
               Path('benchmarks/run_crossing_runs_experiment.py')]+EXTRA_SOURCES
        files += [q for q in Path('src').rglob('*') if q.is_file() and q.suffix in ['.cpp','.cc','.h','.hpp']]
        files += list(Path('tests').glob('*.cpp'))
        hashes={str(q):sha(q) for q in files}; digest=sha(a.binary); manifest=root/'manifest.json'
        if manifest.exists():
            old=json.loads(manifest.read_text(encoding='utf-8'))
            assert old['config']==config and old['sources']==hashes and old['binary_sha256']==digest,'refusing changed-input resume'
        else:
            flags=Path('build-win/CMakeFiles')/(a.binary.stem+'.dir')/'flags.make'
            flags=flags.read_text()
            assert 'HARDENING' not in flags and '-mavx' not in flags
            cpu=platform.processor()
            if os.name=='nt':
                import winreg
                with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE,r'HARDWARE\DESCRIPTION\System\CentralProcessor\0') as k:
                    cpu=winreg.QueryValueEx(k,'ProcessorNameString')[0].strip()
            m=dict(started=time.strftime('%Y-%m-%d %H:%M:%S'),config=config,sources=hashes,
                   binary=str(a.binary.resolve()),binary_sha256=digest,flags=flags,platform=platform.platform(),
                   cpu=cpu,logical_processors=os.cpu_count(),memory=memory(),
                   branch='codex/crossing-algorithm-redesign',methods=METHODS,
                   units='microseconds per actual implicit output; parent generation included',
                   profiling='1 warmup; direct repetitions median; coarse separate; detailed predeclared seeds only')
            m['method_order']='randomized per family/sigma/n, cyclically rotated over seeds; not fully position-balanced when seeds < methods'
            m['experiment']=EXPERIMENT
            manifest.write_text(json.dumps(m,indent=2),encoding='utf-8')
            with zipfile.ZipFile(root/'source_snapshot.zip','w',zipfile.ZIP_DEFLATED) as z:
                for q in files: z.write(q,q.resolve().relative_to(Path.cwd()).as_posix())
        for family,sigma,power,seed,method in cases(a):
            n=2**power; k=(family,sigma,n,seed,method)
            if k in done: continue
            if memory()['available'] < 160*n+512*2**20: raise RuntimeError('insufficient memory; rows preserved')
            detail=int(seed in a.detail_seeds)
            cmd=[str(a.binary.resolve()),str(n),str(sigma),str(max(1,a.sample_symbols//n)),str(a.repeats),
                 str(seed),str(a.core),method,family,str(detail),str(a.budget)]
            print(f'START {len(rows)+1}: {family} sigma={sigma} n=2^{power} seed={seed} method={method}',flush=True)
            begin=time.monotonic(); result=subprocess.run(cmd,capture_output=True,text=True,timeout=a.timeout)
            if result.returncode: raise RuntimeError(result.stderr+'\n'+result.stdout)
            row=json.loads(result.stdout); verify(rows+[row])
            with raw.open('a',encoding='utf-8',newline='') as f:
                w=csv.DictWriter(f,fieldnames=list(row))
                if not f.tell(): w.writeheader()
                w.writerow(row)
            rows.append(row); done.add(k)
            print(f"DONE {time.monotonic()-begin:.2f}s; {val(row,'total_ns'):.6f} us/output; K={row['outputs']:,}; fallback={int(row['count_left_fallbacks'])+int(row['count_right_fallbacks'])}",flush=True)
        expected=len(list(cases(a))); assert len(rows)==expected,(len(rows),expected)
        (root/'completion.json').write_text(json.dumps(dict(rows=len(rows),expected=expected,
            completed=time.strftime('%Y-%m-%d %H:%M:%S'),raw_sha256=sha(raw)),indent=2),encoding='utf-8')
    analyze(root,rows); print(f'COMPLETE {len(rows)} cells: {root/"report.md"}',flush=True)

if __name__=='__main__': main()
