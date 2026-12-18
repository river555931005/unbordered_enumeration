#!/usr/bin/env python3
"""Paired differences, variance diagnostics and compact actual-time figures."""
import argparse
import csv
import hashlib
import json
import statistics
import zipfile
from pathlib import Path
from run_crossing_runs_experiment import METHODS, verify, save_csv

PAIRS = [('AB-stack',m) for m in ['logical','reuse','fused','reuse-fused','EF-author']] + [
    ('logical','reuse'),('logical','fused'),('logical','reuse-fused'),
    ('reuse','reuse-fused'),('fused','reuse-fused'),('AB-linked','EF-author')]

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--input',type=Path,default=Path('benchmarks/results/crossing_runs_idle_2026-10-15'))
    args=parser.parse_args()
    output=args.input
    rows=list(csv.DictReader((output/'raw.csv').open(encoding='utf-8')))
    verify(rows)
    lookup={(r['family'],int(r['sigma']),int(r['n']),int(r['seed']),r['method']):r for r in rows}
    cells=sorted({key[:4] for key in lookup})
    paired=[]
    for family,sigma,n,seed in cells:
        for before,after in PAIRS:
            a=lookup.get((family,sigma,n,seed,before))
            b=lookup.get((family,sigma,n,seed,after))
            if a is None or b is None: continue
            outputs=int(a['outputs'])
            row=dict(family=family,sigma=sigma,n=n,seed=seed,before=before,after=after,
                     outputs=outputs,input_hash=a['input_hash'],checksum=a['checksum'])
            for key in ['total_ns','backend_ns','crossing_ns']:
                unit=key.replace('_ns','_us')
                av,bv=(int(r[key])/outputs/1000 for r in [a,b])
                row['before_'+unit],row['after_'+unit]=av,bv
                if key=='crossing_ns' and 'EF-author' in [before,after]:
                    row['saved_'+unit]=row['saved_'+unit.replace('_us','_pct')]=''
                else:
                    row['saved_'+unit]=av-bv
                    row['saved_'+unit.replace('_us','_pct')]=100*(1-bv/av) if av else ''
            paired.append(row)
    save_csv(output/'paired_effects.csv',paired)
    summaries=[]
    for family,sigma,n,before,after in sorted({(r['family'],r['sigma'],r['n'],r['before'],r['after']) for r in paired}):
        group=[r for r in paired if (r['family'],r['sigma'],r['n'],r['before'],r['after'])==(family,sigma,n,before,after)]
        item=dict(family=family,sigma=sigma,n=n,before=before,after=after,seeds=len(group))
        for stage in ['total','backend','crossing']:
            for prefix in ['before_','after_']:
                item[prefix+stage+'_us']=statistics.mean(r[prefix+stage+'_us'] for r in group)
            values=[r['saved_'+stage+'_us'] for r in group]
            if all(isinstance(v,(int,float)) for v in values):
                item['saved_'+stage+'_us']=statistics.mean(values)
                item['min_saved_'+stage+'_us']=min(values)
                item['max_saved_'+stage+'_us']=max(values)
                item['winning_'+stage+'_seeds']=sum(v>0 for v in values)
                base=item['before_'+stage+'_us']
                item['saved_'+stage+'_pct']=100*item['saved_'+stage+'_us']/base if base else ''
            else:
                for suffix in ['_us','_pct']: item['saved_'+stage+suffix]=''
                for prefix in ['min_saved_','max_saved_']: item[prefix+stage+'_us']=''
                item['winning_'+stage+'_seeds']=''
        summaries.append(item)
    save_csv(output/'paired_summary.csv',summaries)
    spread=[int(r['max_repeat_ns'])/int(r['min_repeat_ns']) for r in rows]
    noise=dict(rows=len(rows),median_repeat_max_min=statistics.median(spread),
               max_repeat_max_min=max(spread),rows_above_1p25=sum(v>1.25 for v in spread),
               rows_above_1p5=sum(v>1.5 for v in spread))
    (output/'timing_diagnostics.json').write_text(json.dumps(noise,indent=2),encoding='utf-8')
    import matplotlib
    matplotlib.use('Agg')
    import matplotlib.pyplot as plt
    summary=list(csv.DictReader((output/'summary.csv').open(encoding='utf-8')))
    sigmas=sorted({int(r['sigma']) for r in summary if r['family']=='uniform'})
    if sigmas:
        largest=max(int(r['n']) for r in summary if r['family']=='uniform')
        fig,axes=plt.subplots(len(sigmas),2,figsize=(14,3.8*len(sigmas)),squeeze=False)
        for axs,sigma in zip(axes,sigmas):
            group={r['method']:r for r in summary if r['family']=='uniform' and int(r['sigma'])==sigma and int(r['n'])==largest}
            methods=[m for m in METHODS if m in group]
            for ax,key,label in zip(axs,['total_us','peak_working_set_mib'],
                                   ['microseconds / implicit output word','peak working set (MiB)']):
                values=[float(group[m][key]) for m in methods]
                ax.bar(range(len(methods)),values,color=plt.rcParams['axes.prop_cycle'].by_key()['color'][:len(methods)])
                for i,v in enumerate(values): ax.text(i,v,f'{v:.4f}' if key=='total_us' else f'{v:.1f}',ha='center',va='bottom',fontsize=9)
                ax.set_xticks(range(len(methods)),methods,rotation=25,ha='right')
                ax.set_ylim(0,max(values)*1.18)
                ax.set_ylabel(label)
                ax.set_title(f'sigma={sigma}, n=2^{largest.bit_length()-1}')
                ax.grid(axis='y',alpha=.2)
                ax.set_axisbelow(True)
        fig.suptitle('Largest measured n: actual total time and process peak memory',y=.995)
        fig.tight_layout(rect=(0,0,1,.98))
        fig.savefig(output/'largest_n_time_memory.png',dpi=160)
        plt.close(fig)
    lines=['# 配對實驗摘要','',
           '單位：μs／implicit output word。時間表為三個 seeds 的算術平均；差值先以同 seed 配對。',
           '百分比採平均時間差／平均 baseline 時間；另附每 seed 的完整差值，不混用分母。',
           'EF 比較的是整個後端；不把 EF 的零 crossing 欄位當作 crossing 省時。','',
           f"共 {len(rows)} 筆；重複量測 max/min 的中位數 {noise['median_repeat_max_min']:.3f}，"
           f"最大 {noise['max_repeat_max_min']:.3f}；其中 {noise['rows_above_1p25']} 筆超過 1.25。",
           '存在排程／系統波動；小幅差異及只在單一 seed 出現的勝負，不足以保證穩定改善。',
           '分段僅一趟獨立 profile，分段小差異尤其不能視為確定的效能結論。','',
           '## 相對原 AB-stack：所有測點總時間','',
           '| family | σ | n | method | AB-stack | after | 省下 μs | 省下 % | 較快 seeds |',
           '|---|---:|---:|---|---:|---:|---:|---:|---:|']
    for r in summaries:
        if r['before']!='AB-stack': continue
        lines.append(f"| {r['family']} | {r['sigma']} | {r['n']:,} | {r['after']} | "
            f"{r['before_total_us']:.6f} | {r['after_total_us']:.6f} | {r['saved_total_us']:+.6f} | "
            f"{r['saved_total_pct']:+.2f} | {r['winning_total_seeds']}/{r['seeds']} |")
    lines += ['', '## 隔離重用與融合：相對 logical 控制組','',
              '| family | σ | n | method | logical crossing | after crossing | 省下 μs | 省下 % | 較快 seeds |',
              '|---|---:|---:|---|---:|---:|---:|---:|---:|']
    for r in summaries:
        if r['before']!='logical': continue
        lines.append(f"| {r['family']} | {r['sigma']} | {r['n']:,} | {r['after']} | "
            f"{r['before_crossing_us']:.6f} | {r['after_crossing_us']:.6f} | {r['saved_crossing_us']:+.6f} | "
            f"{r['saved_crossing_pct']:+.2f} | {r['winning_crossing_seeds']}/{r['seeds']} |")
    lines += ['', '[完整時間報告及逐點圖](report.md)；[時間趨勢](all_sigmas_times.png)；',
              '[最大 n 的時間／記憶體](largest_n_time_memory.png)；[配對原始差值](paired_effects.csv)。','']
    (output/'evidence.md').write_text('\n'.join(lines),encoding='utf-8')
    with zipfile.ZipFile(output/'figures.zip','w',zipfile.ZIP_DEFLATED) as z:
        for p in sorted(output.glob('*.png')): z.write(p,p.name)
        for p in sorted((output/'per_point').glob('*.png')): z.write(p,'per_point/'+p.name)
    (output/'analysis_provenance.json').write_text(json.dumps(dict(
        raw_sha256=hashlib.sha256((output/'raw.csv').read_bytes()).hexdigest(),
        analyzer_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
        paired_observations=len(paired),paired_cells=len(summaries),timing_diagnostics=noise),indent=2),encoding='utf-8')
    print(f'Paired evidence: {len(paired)} observations, {len(summaries)} cells, {output/"evidence.md"}')

if __name__=='__main__': main()
