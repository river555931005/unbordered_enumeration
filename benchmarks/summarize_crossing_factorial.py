#!/usr/bin/env python3
"""Average conditional causal contrasts and operation counts, preserving all cells."""
import argparse
import hashlib
import itertools
import json
import statistics
import zipfile
from pathlib import Path
from run_crossing_factorial import ROOT, METHODS, read, verify, save_csv

def complete_crossing_figures(root,summaries):
    """Include the same-pass accounting residual, never a direct-total patch."""
    import matplotlib.pyplot as plt
    tables=['lp_right','lp_text','ls_left','ls_text']
    coarse=[('LP(right)','lp_right'),('LP text','lp_text'),('LS(left)','ls_left'),('LS text','ls_text'),
        ('Left candidates + report','left_loop'),('Right candidates + report','right_loop'),('Other crossing / timer residual','residual')]
    detail=[('LP(right)','lp_right'),('LP text','lp_text'),('LS(left)','ls_left'),('LS text','ls_text'),
        ('Candidate self (perturbed)','candidate_self'),('Witness storage','cross_store'),
        ('Coverage updates','cross_coverage'),('Report other (perturbed)','report_other'),('Other crossing / timer residual','residual')]
    labels=list(dict.fromkeys(label for label,field in coarse+detail))
    palette=plt.get_cmap('tab20').colors; colors=dict(zip(labels,palette))
    for sigma,n in sorted({(int(r['sigma']),int(r['n'])) for r in summaries}):
        d={r['method']:r for r in summaries if int(r['sigma'])==sigma and int(r['n'])==n}
        methods=METHODS[1:]; fig,axes=plt.subplots(1,2,figsize=(15,6.5)); legend={}
        for ax,mode,parts in zip(axes,['coarse','detail'],[coarse,detail]):
            bottom=[0.]*8
            for label,field in parts:
                ys=[]
                for method in methods:
                    r=d[method]; v=lambda f:float(r[mode+'_'+f+'_us'])
                    if field=='residual': value=v('crossing')-sum(v(f) for f in tables+['left_loop','right_loop'])
                    elif field=='candidate_self': value=v('left_loop')+v('right_loop')-v('cross_report')
                    elif field=='report_other': value=v('cross_report')-v('cross_store')-v('cross_coverage')
                    else: value=v(field)
                    assert value>=-1e-9,(sigma,n,method,mode,field,value)
                    ys.append(max(0.,value))
                bars=ax.bar(range(8),ys,bottom=bottom,label=label,color=colors[label]); legend.setdefault(label,bars)
                bottom=[a+b for a,b in zip(bottom,ys)]
            for i,y in enumerate(bottom): ax.text(i,y,f'{y:.4f}',ha='center',va='bottom',fontsize=8)
            ax.set_xticks(range(8),methods,rotation=25); ax.set_ylim(0,max(bottom)*1.18)
            ax.set_ylabel('microseconds / implicit output word'); ax.grid(axis='y',alpha=.2); ax.set_axisbelow(True)
            ax.set_title('Full coarse crossing (incl. residual)' if mode=='coarse' else 'Full diagnostic crossing (clock-perturbed)',fontsize=10)
        fig.legend(list(legend.values()),list(legend),loc='upper center',bbox_to_anchor=(.5,.91),ncol=4,fontsize=8,frameon=False)
        fig.suptitle(f'Crossing internals: sigma={sigma}, n=2^{n.bit_length()-1}',y=.995)
        fig.text(.5,.015,'Coarse: three seeds. Diagnostic: one fixed seed. Residual is same-pass unassigned work/clock overhead, not a separate measured stage.',ha='center',fontsize=8)
        fig.tight_layout(rect=(0,.06,1,.76)); fig.savefig(root/'detail'/f'sigma{sigma}_n{n}.png',dpi=150); plt.close(fig)

def main():
    p=argparse.ArgumentParser(description=__doc__); p.add_argument('--input',type=Path,default=ROOT); args=p.parse_args()
    root=args.input; rows=read(root/'raw.csv'); verify(rows)
    lookup={(int(r['sigma']),int(r['n']),int(r['seed']),r['method']):r for r in rows}
    points=sorted({k[:2] for k in lookup}); seeds=sorted({k[2] for k in lookup})
    phases=[k for k in rows[0] if k.startswith('coarse_') and k.endswith('_ns')]
    counters=[k for k in rows[0] if k.startswith('count_')]
    effects=[]
    for sigma,n in points:
        for factor in range(3):
            pairs=[]
            for method in METHODS[1:]:
                if method[factor]=='1': continue
                after=method[:factor]+'1'+method[factor+1:]
                for seed in seeds: pairs.append((lookup[sigma,n,seed,method],lookup[sigma,n,seed,after]))
            row=dict(sigma=sigma,n=n,factor='ABC'[factor],conditional_pairs=len(pairs))
            for field in ['total_ns']+phases:
                name=field[:-3]+'_us'
                before=[int(a[field])/int(a['outputs'])/1000 for a,b in pairs]
                after=[int(b[field])/int(b['outputs'])/1000 for a,b in pairs]
                row['before_'+name]=statistics.mean(before); row['after_'+name]=statistics.mean(after)
                row['saved_'+name]=statistics.mean(a-b for a,b in zip(before,after))
            row['saved_total_pct']=100*row['saved_total_us']/row['before_total_us']
            row['winning_pairs']=sum(int(a['total_ns'])>int(b['total_ns']) for a,b in pairs)
            for field in counters:
                row['before_'+field]=statistics.mean(int(a[field]) for a,b in pairs)
                row['after_'+field]=statistics.mean(int(b[field]) for a,b in pairs)
                row['saved_'+field]=statistics.mean(int(a[field])-int(b[field]) for a,b in pairs)
            effects.append(row)
    save_csv(root/'factor_attribution.csv',effects)
    raw_interactions=read(root/'factorial_contrasts_raw.csv'); grouped={}
    for r in raw_interactions: grouped.setdefault((int(r['sigma']),int(r['n']),r['effect'],r['convention']),[]).append(r)
    interactions=[]
    for (sigma,n,effect,convention),group in sorted(grouped.items()):
        values=[float(r['value_us']) for r in group]
        interactions.append(dict(sigma=sigma,n=n,effect=effect,convention=convention,seeds=len(group),
            value_us=statistics.mean(values),min_us=min(values),max_us=max(values)))
    save_csv(root/'factorial_contrasts.csv',interactions)
    summaries=read(root/'summary.csv'); d={(int(r['sigma']),int(r['n']),r['method']):r for r in summaries}
    comparisons=[]
    for sigma,n in points:
        for before in ['base','000']:
            for after in METHODS[1:]:
                if before==after: continue
                a,b=d[sigma,n,before],d[sigma,n,after]
                av,bv=float(a['total_us']),float(b['total_us'])
                wins=sum(int(lookup[sigma,n,s,before]['total_ns'])>int(lookup[sigma,n,s,after]['total_ns']) for s in seeds)
                comparisons.append(dict(sigma=sigma,n=n,before=before,after=after,before_us=av,after_us=bv,
                    saved_us=av-bv,saved_pct=100*(av-bv)/av,winning_seeds=wins,seeds=len(seeds),
                    before_ws_mib=float(a['peak_ws_mib']),after_ws_mib=float(b['peak_ws_mib'])))
    save_csv(root/'baseline_comparisons.csv',comparisons)
    largest=max(n for sigma,n in points); sigmas=sorted({s for s,n in points})
    import matplotlib
    matplotlib.use('Agg')
    import matplotlib.pyplot as plt
    complete_crossing_figures(root,summaries)
    fig,axes=plt.subplots((len(sigmas)+1)//2,2,figsize=(16,3.7*((len(sigmas)+1)//2)),squeeze=False)
    for ax,sigma in itertools.zip_longest(axes.flat,sigmas):
        if sigma is None: ax.axis('off'); continue
        g=[d[sigma,largest,m] for m in METHODS]; values=[float(r['total_us']) for r in g]
        ax.bar(range(9),values,color=['#777777']+['#2878b5' if m[-1]=='0' else '#db8244' for m in METHODS[1:]])
        for i,y in enumerate(values): ax.text(i,y,f'{y:.4f}',ha='center',va='bottom',fontsize=8)
        ax.set_xticks(range(9),METHODS,rotation=20); ax.set_ylim(0,max(values)*1.18)
        ax.set_ylabel('microseconds / implicit output word'); ax.set_title(f'sigma={sigma}, n=2^{largest.bit_length()-1}')
        ax.grid(axis='y',alpha=.2); ax.set_axisbelow(True)
    fig.suptitle('Complete factorial at largest n: actual generation-inclusive total time',y=.998)
    fig.text(.5,.005,'ABC = left period cap / right period cap / deferred coverage. Gray: original control; blue: DSU; orange: difference coverage.',ha='center',fontsize=10)
    fig.tight_layout(rect=(0,.02,1,.98)); fig.savefig(root/'largest_n_totals.png',dpi=150); plt.close(fig)
    with zipfile.ZipFile(root/'figures.zip','w',zipfile.ZIP_DEFLATED) as z:
        for folder in ['per_point','detail']:
            for path in sorted((root/folder).glob('*.png')): z.write(path,path.relative_to(root).as_posix())
        z.write(root/'largest_n_totals.png','largest_n_totals.png')
    lines=['# 因子歸因與交互作用','',
        '以下每個因子的主效果平均其餘兩因子的四種設定 × 三個 seeds，共 12 個配對差值。',
        '正的 saved 表示省時；時間為 μs／implicit output word。不是直接拿 000 與 111 當作各因子的效果。',
        '總時間與 coarse 分段來自不同 passes，不將分段省時硬加總成總時間省時。',
        'A/B 改變候選及被排除的 report 數，不改變 KMP 表的內容。C 改變 coverage 與 finish，不改變 witness。',
        'SA、LP/LS 前處理的時間若隨 A/B 波動，不能解讀為 A/B 消除了該階段的工作。','',
        '| σ | n | 因子 | off 平均 | on 平均 | 省下總時間 | 省下 crossing | 省下 propagation | 省下 finish | 較快配對 |',
        '|---:|---:|---|---:|---:|---:|---:|---:|---:|---:|']
    for r in effects:
        lines.append(f"| {r['sigma']} | {r['n']:,} | {r['factor']} | {r['before_total_us']:.6f} | {r['after_total_us']:.6f} | {r['saved_total_us']:+.6f} | {r['saved_coarse_crossing_us']:+.6f} | {r['saved_coarse_propagation_us']:+.6f} | {r['saved_coarse_finish_us']:+.6f} | {r['winning_pairs']}/12 |")
    lines+=['','[全部 operation-count 差值](factor_attribution.csv)；[主效果與交互作用](factorial_contrasts.csv)；',
        '[原版及 000 的所有配對比較](baseline_comparisons.csv)；[所有八組及逐點圖](report.md)。','',
        '兩因子交互作用的公式為 T11-T10-T01+T00，負值表示合併後有額外省時。',
        '每個公式均在固定第三因子下計算；另列三因子 contrast，不以不同分母混算百分比。','']
    (root/'attribution.md').write_text('\n'.join(lines),encoding='utf-8')
    evidence=dict(factor_rows=len(effects),interaction_rows=len(interactions),comparison_rows=len(comparisons),
        raw_sha256=hashlib.sha256((root/'raw.csv').read_bytes()).hexdigest(),
        analyzer_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest())
    (root/'attribution_provenance.json').write_text(json.dumps(evidence,indent=2),encoding='utf-8')
    print(json.dumps(evidence,indent=2))

if __name__=='__main__': main()
