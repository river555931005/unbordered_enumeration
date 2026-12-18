#!/usr/bin/env python3
"""Full 2^3 period/coverage experiment; profiling is not a treatment factor."""
import argparse
import csv
import hashlib
import itertools
import json
import os
import platform
import random
import statistics
import subprocess
import time
import zipfile
from pathlib import Path
from run_crossing_runs_experiment import memory, save_csv

METHODS=['base']+[''.join(x) for x in itertools.product('01',repeat=3)]
ROOT=Path('benchmarks/results/crossing_factorial_2026-10-15')
TOP=['reset','doubled','coverage_init','sa','post_sa','buckets_init','crossing','propagation','finish','release']
TABLES=['lp_right','lp_text','ls_left','ls_text']
STAGES={'Generation':['coarse_generation_ns'],
    'Setup':['coarse_reset_ns','coarse_doubled_ns','coarse_coverage_init_ns','coarse_buckets_init_ns'],
    'SA':['coarse_sa_ns'],'Post-SA':['coarse_post_sa_ns'],
    'Crossing':['coarse_crossing_ns'],'Propagation':['coarse_propagation_ns'],
    'Finish + scan':['coarse_finish_ns','coarse_scan_ns'],'Release':['coarse_release_ns']}

def sha(p): return hashlib.sha256(p.read_bytes()).hexdigest()
def read(p): return list(csv.DictReader(p.open(encoding='utf-8'))) if p.exists() else []
def key(r): return (r['family'],int(r['sigma']),int(r['n']),int(r['seed']),r['method'])
def verify(rows):
    seen=set(); groups={}; batches={}
    for r in rows:
        k=key(r); assert k not in seen,k; seen.add(k)
        identity=tuple(int(r[f]) for f in ['samples','outputs','checksum','input_hash'])
        assert identity[1]>0
        assert groups.setdefault(k[:4],identity)==identity,k
        if r['method']!='base': batches.setdefault(k[:4],[]).append(r)
    for k,group in batches.items():
        for field in ['count_cross_stored','count_prop_stored','count_valid_intervals','count_boundaries','count_factors']:
            assert len({int(r[field]) for r in group})<=1,(k,field)
        for direction in ['left','right']:
            assert len({int(r['count_'+direction+'_candidates'])+int(r['count_'+direction+'_skipped']) for r in group})<=1,(k,direction)
    return seen

def accounting(r,mode):
    v=lambda field:int(r[mode+'_'+field+'_ns'])
    d={}
    d['backend_gap']=v('backend')-sum(v(s) for s in TOP)
    if r['method']!='base':
        d['crossing_gap']=v('crossing')-sum(v(s) for s in TABLES+['left_loop','right_loop'])
        if mode=='detail':
            d['candidate_self']=v('left_loop')+v('right_loop')-v('cross_report')
            d['cross_report_other']=v('cross_report')-v('cross_store')-v('cross_coverage')
            d['propagation_self']=v('propagation')-v('prop_report')
            d['prop_report_other']=v('prop_report')-v('prop_store')-v('prop_coverage')
    assert all(x>=0 for x in d.values()),(key(r),mode,d)
    return d

def analyze(root,rows):
    verify(rows)
    grouped={}
    audit=[]
    for r in rows:
        grouped.setdefault((r['family'],int(r['sigma']),int(r['n']),r['method']),[]).append(r)
        for mode in ['coarse','detail']:
            if mode=='detail' and not int(r['detailed']): continue
            audit.append(dict(family=r['family'],sigma=r['sigma'],n=r['n'],seed=r['seed'],method=r['method'],mode=mode,**accounting(r,mode)))
    save_csv_union(root/'accounting_raw.csv',audit)
    summary=[]
    for (family,sigma,n,method),group in sorted(grouped.items()):
        item=dict(family=family,sigma=sigma,n=n,method=method,seeds=len(group))
        item['detail_seeds']=sum(int(r['detailed']) for r in group)
        for field in group[0]:
            if field.endswith('_ns') or field.startswith('count_'):
                suffix=field[:-3]+'_us' if field.endswith('_ns') else field
                selected=[r for r in group if not field.startswith('detail_') or int(r['detailed'])]
                values=[int(r[field])/int(r['outputs'])/1000 if field.endswith('_ns') else int(r[field]) for r in selected]
                item[suffix]=statistics.mean(values) if values else 0.
        ts=[int(r['total_ns'])/int(r['outputs'])/1000 for r in group]
        item.update(total_us=statistics.mean(ts),min_total_us=min(ts),max_total_us=max(ts),
            peak_ws_mib=max(int(r['peak_working_set_bytes']) for r in group)/2**20)
        for label,fields in STAGES.items():
            item[label]=sum(item[f[:-3]+'_us'] for f in fields)
        summary.append(item)
    save_csv(root/'summary.csv',summary)
    lookup={(r['family'],int(r['sigma']),int(r['n']),int(r['seed']),r['method']):r for r in rows}
    edges=[]; contrasts=[]
    for family,sigma,n,seed in sorted({k[:4] for k in lookup}):
        group={m:lookup[(family,sigma,n,seed,m)] for m in METHODS if (family,sigma,n,seed,m) in lookup}
        if len(group)!=9: continue
        val=lambda m,field:int(group[m][field])/int(group[m]['outputs'])/1000
        for factor in range(3):
            for before in METHODS[1:]:
                if before[factor]!='0': continue
                after=before[:factor]+'1'+before[factor+1:]
                e=dict(family=family,sigma=sigma,n=n,seed=seed,factor='ABC'[factor],before=before,after=after)
                for field in ['total_ns','coarse_crossing_ns','coarse_propagation_ns','coarse_finish_ns']:
                    name=field[:-3]+'_us'; a,b=val(before,field),val(after,field)
                    e['before_'+name]=a; e['after_'+name]=b; e['saved_'+name]=a-b
                edges.append(e)
        # Main effects average the four conditional on/off comparisons.
        for factor in 'ABC':
            es=[e for e in edges if (e['family'],e['sigma'],e['n'],e['seed'],e['factor'])==(family,sigma,n,seed,factor)]
            contrasts.append(dict(family=family,sigma=sigma,n=n,seed=seed,effect=factor,
                convention='mean(off-on); positive saves time',value_us=statistics.mean(e['saved_total_us'] for e in es)))
        for i,j in [(0,1),(0,2),(1,2)]:
            other=3-i-j
            for level in '01':
                y={}
                for a,b in itertools.product('01',repeat=2):
                    bits=['0']*3; bits[i]=a; bits[j]=b; bits[other]=level
                    y[a+b]=val(''.join(bits),'total_ns')
                contrasts.append(dict(family=family,sigma=sigma,n=n,seed=seed,
                    effect='ABC'[i]+'ABC'[j]+'|'+'ABC'[other]+'='+level,
                    convention='T11-T10-T01+T00; negative is extra joint saving',
                    value_us=y['11']-y['10']-y['01']+y['00']))
        triple=sum((1 if m.count('1')%2 else -1)*val(m,'total_ns') for m in METHODS[1:])
        contrasts.append(dict(family=family,sigma=sigma,n=n,seed=seed,effect='ABC',
            convention='T111-T110-T101-T011+T100+T010+T001-T000',value_us=triple))
    save_csv(root/'conditional_effects_raw.csv',edges)
    save_csv(root/'factorial_contrasts_raw.csv',contrasts)
    edge_groups={}
    for e in edges: edge_groups.setdefault((e['family'],e['sigma'],e['n'],e['factor'],e['before'],e['after']),[]).append(e)
    edge_summary=[]
    for k,g in sorted(edge_groups.items()):
        e=dict(zip(['family','sigma','n','factor','before','after'],k)); e['seeds']=len(g)
        for f in g[0]:
            if f.endswith('_us'): e[f]=statistics.mean(x[f] for x in g)
        e['saved_total_pct']=100*e['saved_total_us']/e['before_total_us']
        e['winning_seeds']=sum(x['saved_total_us']>0 for x in g)
        edge_summary.append(e)
    save_csv(root/'conditional_effects.csv',edge_summary)
    spreads=[int(r['max_repeat_ns'])/int(r['min_repeat_ns']) for r in rows]
    diagnostics=dict(rows=len(rows),median_repeat_max_min=statistics.median(spreads),
        max_repeat_max_min=max(spreads),rows_above_1p25=sum(x>1.25 for x in spreads),
        detail_overhead_median=statistics.median(int(r['detail_backend_ns'])/int(r['coarse_backend_ns']) for r in rows if int(r['detailed'])))
    (root/'timing_diagnostics.json').write_text(json.dumps(diagnostics,indent=2),encoding='utf-8')
    plot(root,summary)
    report=['# Crossing：完整三變因實驗','',
        'A=left period cap；B=right period cap；C=64-bit deferred difference coverage。無 SIMD。',
        'base 是原 AB-stack；000 是新實驗管線的零改動控制組。八組都保留，不能只比較 000 與 111。',
        '時間皆為 μs／實際 implicit output word，含生成與輸出掃描。三次直接總計時取中位數，再對 seeds 取算術平均。',
        'coarse 每筆另測一趟；detail 僅固定第一個 seed 再測一趟每-callback 診斷。兩者不能混加，detail 不是三-seed 平均。',
        'detail 的 store/coverage 時間受時鐘與快取擾動影響，不當成未插樁總時間的精確分攤；搭配 operation counts 判讀。',
        'A/B 只裁剪候選迴圈，不截短 LP/LS preprocessing。C 保留 witness、改變 coverage 與 finish；不能只看 crossing。',
        '所有 timed parents 都是 primitive，至少有一個 unbordered rotation，因此 immediate coverage 不會 complete；',
        '非 primitive 的 early-stop 退化另以正確性測試檢查，不由此平均值推論。','',
        '## 全部實測時間','',
        '| σ | n | method | total | coarse crossing | coarse propagation | finish | peak WS MiB |',
        '|---:|---:|---|---:|---:|---:|---:|---:|']
    for r in summary:
        report.append(f"| {r['sigma']} | {r['n']:,} | {r['method']} | {r['total_us']:.6f} | {r['coarse_crossing_us']:.6f} | {r['coarse_propagation_us']:.6f} | {r['coarse_finish_us']:.6f} | {r['peak_ws_mib']:.1f} |")
    report+=['','## 每個 n、σ 的圖','']
    for sigma,n in sorted({(r['sigma'],r['n']) for r in summary}):
        report.append(f'- σ={sigma}, n={n:,}：[總時間與分段](per_point/sigma{sigma}_n{n}.png)、[crossing 細分診斷](detail/sigma{sigma}_n{n}.png)。')
    report+=['','[條件式差值](conditional_effects.csv)：每個變因在其餘兩因子的四種設定下分開比較。',
        '[交互作用](factorial_contrasts_raw.csv)：保留公式及單位，不將差分中的差分除以任意分母。',
        '[operation counts 與所有平均](summary.csv)；[原始資料](raw.csv)；[分段完整性](accounting_raw.csv)。',
        '[全部圖 ZIP](figures.zip)；[噪音診斷](timing_diagnostics.json)。','']
    (root/'report.md').write_text('\n'.join(report),encoding='utf-8')
    with zipfile.ZipFile(root/'figures.zip','w',zipfile.ZIP_DEFLATED) as z:
        for folder in ['per_point','detail']:
            for p in sorted((root/folder).glob('*.png')): z.write(p,p.relative_to(root).as_posix())

def save_csv_union(path,rows):
    fields=list(dict.fromkeys(k for r in rows for k in r))
    with path.open('w',encoding='utf-8',newline='') as f:
        w=csv.DictWriter(f,fieldnames=fields); w.writeheader(); w.writerows(rows)

def plot(root,summary):
    import matplotlib
    matplotlib.use('Agg')
    import matplotlib.pyplot as plt
    for folder in ['per_point','detail']: (root/folder).mkdir(exist_ok=True)
    for sigma,n in sorted({(r['sigma'],r['n']) for r in summary}):
        d={r['method']:r for r in summary if r['sigma']==sigma and r['n']==n}
        methods=[m for m in METHODS if m in d]; xs=range(len(methods))
        fig,axes=plt.subplots(1,2,figsize=(15,6.5))
        ys=[d[m]['total_us'] for m in methods]
        axes[0].bar(xs,ys,yerr=[[d[m]['total_us']-d[m]['min_total_us'] for m in methods],
            [d[m]['max_total_us']-d[m]['total_us'] for m in methods]],capsize=3)
        axes[0].set_title('Uninstrumented total: generation + backend + output scan')
        for i,y in enumerate(ys): axes[0].text(i,y,f'{y:.4f}',ha='center',va='bottom',fontsize=8)
        bottom=[0.]*len(methods)
        for label in STAGES:
            heights=[d[m][label] for m in methods]; axes[1].bar(xs,heights,bottom=bottom,label=label)
            bottom=[a+b for a,b in zip(bottom,heights)]
        axes[1].set_title('Separate coarse profile: disjoint measured phases')
        handles,labels=axes[1].get_legend_handles_labels()
        fig.legend(handles,labels,loc='upper center',bbox_to_anchor=(.5,.9),ncol=4,frameon=False)
        for ax in axes:
            ax.set_xticks(list(xs),methods,rotation=25); ax.set_ylabel('microseconds / implicit output word')
            ax.grid(axis='y',alpha=.2); ax.set_axisbelow(True); ax.set_ylim(0,ax.get_ylim()[1]*1.15)
        fig.suptitle(f'sigma={sigma}, n=2^{n.bit_length()-1} ({n:,}); bits = A(left), B(right), C(coverage)')
        seeds=max(r['seeds'] for r in d.values())
        fig.text(.5,.02,f'{seeds}-seed means; total whiskers = seed ranges. No SIMD. Profile sums need not equal direct totals.',ha='center',fontsize=9)
        fig.tight_layout(rect=(0,.05,1,.79)); fig.savefig(root/'per_point'/f'sigma{sigma}_n{n}.png',dpi=150); plt.close(fig)
        methods=[m for m in methods if m!='base']; xs=range(len(methods))
        fig,axes=plt.subplots(1,2,figsize=(15,6.5))
        coarse_parts=[('LP(right)','coarse_lp_right_us'),('LP text','coarse_lp_text_us'),
            ('LS(left)','coarse_ls_left_us'),('LS text','coarse_ls_text_us'),
            ('Left candidates + report','coarse_left_loop_us'),('Right candidates + report','coarse_right_loop_us')]
        detailed_parts=[('LP(right)','detail_lp_right_us'),('LP text','detail_lp_text_us'),
            ('LS(left)','detail_ls_left_us'),('LS text','detail_ls_text_us'),
            ('Candidate self','candidate_self'),('Witness storage','detail_cross_store_us'),
            ('Coverage updates','detail_cross_coverage_us'),('Report other','report_other')]
        labels=list(dict.fromkeys(label for label,field in coarse_parts+detailed_parts))
        colors=dict(zip(labels,plt.rcParams['axes.prop_cycle'].by_key()['color']))
        legend={}
        for ax,parts,title in zip(axes,[coarse_parts,detailed_parts],['Coarse crossing: no per-witness clocks','Diagnostic crossing: per-witness clocks (perturbed)']):
            bottom=[0.]*len(methods)
            for label,field in parts:
                heights=[]
                for m in methods:
                    r=d[m]
                    if field=='candidate_self': y=r['detail_left_loop_us']+r['detail_right_loop_us']-r['detail_cross_report_us']
                    elif field=='report_other': y=r['detail_cross_report_us']-r['detail_cross_store_us']-r['detail_cross_coverage_us']
                    else: y=r[field]
                    heights.append(max(0.,y))
                bars=ax.bar(xs,heights,bottom=bottom,label=label,color=colors[label]); legend.setdefault(label,bars)
                bottom=[a+b for a,b in zip(bottom,heights)]
            ax.set_xticks(list(xs),methods,rotation=25); ax.set_ylabel('microseconds / implicit output word')
            ax.set_title(title,fontsize=10); ax.grid(axis='y',alpha=.2); ax.set_axisbelow(True)
            for i,y in enumerate(bottom): ax.text(i,y,f'{y:.4f}',ha='center',va='bottom',fontsize=8)
            ax.set_ylim(0,max(bottom)*1.18)
        fig.legend(list(legend.values()),list(legend),loc='upper center',bbox_to_anchor=(.5,.9),ncol=5,fontsize=8,frameon=False)
        fig.suptitle(f'Crossing internals: sigma={sigma}, n=2^{n.bit_length()-1}',y=.995)
        detail_seeds=max(r['detail_seeds'] for r in d.values())
        fig.text(.5,.02,f'Coarse: {seeds} seeds. Diagnostic: {detail_seeds} fixed seed(s). Never mix passes; diagnostic components are not direct-total speedups.',ha='center',fontsize=9)
        fig.tight_layout(rect=(0,.05,1,.78)); fig.savefig(root/'detail'/f'sigma{sigma}_n{n}.png',dpi=150); plt.close(fig)

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--output',type=Path,default=ROOT); p.add_argument('--binary',type=Path,default=Path('build-win/crossing_factorial.exe'))
    p.add_argument('--powers',type=int,nargs='+',default=[20,22,24]); p.add_argument('--sigmas',type=int,nargs='+',default=[2,3,4,8,16,26,52])
    p.add_argument('--seeds',type=int,nargs='+',default=[20261015,20365744,20470473])
    p.add_argument('--detail-seeds',type=int,nargs='+',default=[20261015])
    p.add_argument('--repeats',type=int,default=3); p.add_argument('--core',type=int,default=2)
    p.add_argument('--sample-symbols',type=int,default=262144); p.add_argument('--timeout',type=int,default=600)
    p.add_argument('--analyze-only',action='store_true'); args=p.parse_args()
    if not set(args.detail_seeds).intersection(args.seeds):
        p.error('detail-seeds must include at least one measured seed')
    args.output.mkdir(parents=True,exist_ok=True); raw=args.output/'raw.csv'; rows=read(raw); done=verify(rows)
    if not args.analyze_only:
        config={k:v for k,v in vars(args).items() if k not in ['output','binary','analyze_only']}
        config['methods']=METHODS
        sources=[Path('CMakeLists.txt'),Path(__file__),Path('benchmarks/crossing_factorial.cpp'),Path('benchmarks/bench_common.h')]
        sources += [q for q in Path('src').rglob('*') if q.is_file() and q.suffix in ['.h','.hpp','.cpp','.cc']]
        sources += list(Path('tests').glob('*.cpp'))
        sources += [Path('benchmarks/CROSSING_FACTORIAL_PROTOCOL.md')]
        hashes={str(q):sha(q) for q in sources}; digest=sha(args.binary)
        manifest=args.output/'manifest.json'
        if manifest.exists():
            old=json.loads(manifest.read_text(encoding='utf-8'))
            assert old['config']==config and old['binary_sha256']==digest and old['sources']==hashes,'resume changed inputs'
        else:
            flags=Path('build-win/CMakeFiles/crossing_factorial.dir/flags.make').read_text()
            assert 'HARDENING' not in flags and '-mavx' not in flags
            cpu=platform.processor()
            if os.name=='nt':
                import winreg
                with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE,r'HARDWARE\DESCRIPTION\System\CentralProcessor\0') as cpu_key:
                    cpu=winreg.QueryValueEx(cpu_key,'ProcessorNameString')[0].strip()
            m=dict(started=time.strftime('%Y-%m-%d %H:%M:%S'),config=config,binary=str(args.binary.resolve()),
                binary_sha256=digest,sources=hashes,flags=flags,platform=platform.platform(),memory=memory(),
                cpu=cpu,logical_processors=os.cpu_count(),branch='codex/crossing-period-coverage-factorial',
                compiler=subprocess.run(['C:/llvm-mingw-20241119-msvcrt-x86_64/bin/g++.exe','--version'],capture_output=True,text=True,check=True).stdout,
                factors=dict(A='left period cap',B='right period cap',C='deferred int64 difference coverage'),
                profiling='warmup=1; direct=3 median; coarse=1 all seeds; detailed_callback_clocks=1 only predeclared detail_seeds; never mix passes',
                simd='No explicit SIMD/intrinsics/ISA flags; ordinary compiler optimization unchanged')
            manifest.write_text(json.dumps(m,indent=2),encoding='utf-8')
            with zipfile.ZipFile(args.output/'source_snapshot.zip','w',zipfile.ZIP_DEFLATED) as z:
                for q in sources: z.write(q,q.resolve().relative_to(Path.cwd()).as_posix())
        for power in args.powers:
            n=2**power
            for sigma in args.sigmas:
                for seed in args.seeds:
                    order=METHODS.copy(); random.Random(seed+100000*sigma+power).shuffle(order)
                    for method in order:
                        k=('uniform',sigma,n,seed,method)
                        if k in done: continue
                        if memory()['available']<160*n+512*2**20: raise RuntimeError('insufficient memory; complete rows preserved')
                        detail=int(seed in args.detail_seeds)
                        cmd=[str(args.binary.resolve()),str(n),str(sigma),str(max(1,args.sample_symbols//n)),str(args.repeats),str(seed),str(args.core),method,'uniform',str(detail)]
                        print(f'START {len(rows)+1}: sigma={sigma} n=2^{power} seed={seed} method={method}',flush=True)
                        begin=time.monotonic(); result=subprocess.run(cmd,capture_output=True,text=True,timeout=args.timeout)
                        if result.returncode: raise RuntimeError(result.stderr+'\n'+result.stdout)
                        row=json.loads(result.stdout); verify(rows+[row]); accounting(row,'coarse')
                        if detail: accounting(row,'detail')
                        with raw.open('a',encoding='utf-8',newline='') as f:
                            writer=csv.DictWriter(f,fieldnames=list(row))
                            if not f.tell(): writer.writeheader()
                            writer.writerow(row)
                        rows.append(row); done.add(k)
                        print(f"DONE {time.monotonic()-begin:.2f}s; {row['total_ns']/row['outputs']/1000:.6f} us/output; outputs={row['outputs']}",flush=True)
        expected=len(args.powers)*len(args.sigmas)*len(args.seeds)*len(METHODS)
        assert len(rows)==expected
        (args.output/'completion.json').write_text(json.dumps(dict(rows=len(rows),expected=expected,completed=time.strftime('%Y-%m-%d %H:%M:%S'),raw_sha256=sha(raw)),indent=2),encoding='utf-8')
    analyze(args.output,rows); print(f'COMPLETE {len(rows)} rows: {args.output/"report.md"}',flush=True)

if __name__=='__main__': main()
