#!/usr/bin/env python3
"""Complete 2x2 demand / period-cap ablation, plus the production AB-stack."""
import json
import statistics as st
from pathlib import Path
import run_crossing_adaptive as harness
from run_crossing_runs_experiment import save_csv

def factorial(root,rows):
    lookup={harness.key(r):r for r in rows}; edges=[]; effects=[]
    for family,sigma,n,seed in sorted({k[:4] for k in lookup}):
        group={m:lookup[(family,sigma,n,seed,m)] for m in ['00','01','10','11']
               if (family,sigma,n,seed,m) in lookup}
        if len(group)!=4: continue
        values=lambda field:{m:harness.val(r,field) for m,r in group.items()}
        for factor,before,after in [('D','00','10'),('D','01','11'),('C','00','01'),('C','10','11')]:
            e=dict(family=family,sigma=sigma,n=n,seed=seed,factor=factor,before=before,after=after)
            for field in ['total_ns','coarse_crossing_ns','coarse_propagation_ns']:
                y=values(field); unit=field[:-3]+'_us'
                e['before_'+unit]=y[before]; e['after_'+unit]=y[after]; e['saved_'+unit]=y[before]-y[after]
            edges.append(e)
        e=dict(family=family,sigma=sigma,n=n,seed=seed)
        for field in ['total_ns','coarse_crossing_ns','coarse_propagation_ns']:
            y=values(field); unit=field[:-3]+'_us'
            e['D_saved_'+unit]=(y['00']-y['10']+y['01']-y['11'])/2
            e['C_saved_'+unit]=(y['00']-y['01']+y['10']-y['11'])/2
            e['interaction_'+unit]=y['11']-y['10']-y['01']+y['00']
        effects.append(e)
    save_csv(root/'conditional_effects_raw.csv',edges)
    save_csv(root/'factorial_effects_raw.csv',effects)
    def aggregate(data,keys,path):
        grouped={}
        for row in data: grouped.setdefault(tuple(row[k] for k in keys),[]).append(row)
        out=[]
        for key,group in sorted(grouped.items()):
            x=dict(zip(keys,key)); x['seeds']=len(group)
            for field in group[0]:
                if field.endswith('_us'): x[field]=st.mean(r[field] for r in group)
            out.append(x)
        save_csv(root/path,out)
    aggregate(edges,['family','sigma','n','factor','before','after'],'conditional_effects.csv')
    aggregate(effects,['family','sigma','n'],'factorial_effects.csv')
    with (root/'report.md').open('a',encoding='utf-8') as f:
        f.write('\n## 完整 2×2 歸因\n\nD = demand-driven matching；C = period cap。\n\n'
                '[四條條件式比較](conditional_effects.csv) · [主效應與交互作用](factorial_effects.csv)。\n\n'
                '主效應為其他因子兩種設定下的平均 off−on；正值代表省時。'
                '交互作用 = T11−T10−T01+T00，負值代表額外共同收益。單位均為 μs/output。\n')

def configure():
    harness.METHODS=['base','00','01','10','11']
    harness.MAIN_METHOD='11'; harness.REFERENCES=['base','00']
    harness.DEFAULT_BINARY=Path('build-win/crossing_demand.exe')
    harness.PROTOCOL=Path('benchmarks/CROSSING_DEMAND_PROTOCOL.md')
    harness.EXTRA_SOURCES=[Path(__file__)]
    harness.EXPERIMENT='demand'
    harness.OVERVIEW_METHODS=['base','00','11']
    harness.LABELS={'base':'Existing AB-stack','00':'00 shared','01':'01 cap only',
                    '10':'10 demand only','11':'11 demand + cap'}
    harness.COLORS={'base':'#8090a0','00':'#3274a1','01':'#79b6d2','10':'#9a68b0','11':'#1a9c72'}

if __name__=='__main__':
    configure()
    original=harness.analyze
    def analyze(root,rows): original(root,rows); factorial(root,rows)
    harness.analyze=analyze
    harness.main()
