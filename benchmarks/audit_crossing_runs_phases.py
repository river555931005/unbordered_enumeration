#!/usr/bin/env python3
"""Audit disjoint counters against their SAME-PASS enclosing backend timer."""
import argparse
import csv
import statistics
from pathlib import Path
from run_crossing_runs_experiment import PHASES, save_csv, verify

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--input',type=Path,default=Path('benchmarks/results/crossing_runs_idle_2026-10-15'))
    args=parser.parse_args()
    rows=list(csv.DictReader((args.input/'raw.csv').open(encoding='utf-8')))
    verify(rows)
    audited=[]
    for r in rows:
        outputs=int(r['outputs'])
        fields=[key for label,keys in PHASES.items() if label not in ['Generation','Finish + scan'] for key in keys]
        fields.append('finish_ns')
        accounted=sum(int(r[key]) for key in fields)
        backend=int(r['backend_ns'])
        residual=backend-accounted
        if residual < 0:
            raise RuntimeError(f'overlapping counters (or independently medianed profiles): {r}')
        audited.append(dict(family=r['family'],sigma=int(r['sigma']),n=int(r['n']),
            seed=int(r['seed']),method=r['method'],outputs=outputs,
            profiled_backend_us=backend/outputs/1000,
            accounted_backend_us=accounted/outputs/1000,
            unattributed_backend_us=residual/outputs/1000,
            unattributed_backend_pct=100*residual/backend,
            crossing_share_backend_pct=100*int(r['crossing_ns'])/backend,
            direct_total_us=int(r['total_ns'])/outputs/1000,
            separate_profile_generation_backend_scan_us=(int(r['generation_ns'])+backend+int(r['scan_ns']))/outputs/1000))
    save_csv(args.input/'backend_accounting_raw.csv',audited)
    grouped={}
    for r in audited: grouped.setdefault((r['family'],r['sigma'],r['n'],r['method']),[]).append(r)
    summary=[]
    metrics=[key for key in audited[0] if key.endswith('_us') or key.endswith('_pct')]
    for (family,sigma,n,method),group in sorted(grouped.items()):
        item=dict(family=family,sigma=sigma,n=n,method=method,seeds=len(group))
        item.update({key:statistics.mean(r[key] for r in group) for key in metrics})
        summary.append(item)
    save_csv(args.input/'backend_accounting.csv',summary)
    (args.input/'backend_accounting.md').write_text(
        '# 分段計時完整性檢查\n\n'
        'backend_ns 是同一趟 profile 的包覆計時。將互不重疊的內部分段扣掉後，'
        '剩下的 unattributed_backend 包含未設計時器的工作、物件銷毀與計時器開銷。'
        '這是 accounting residual，不是獨立量測的演算法階段，不能再歸因給 crossing。\n\n'
        '沒有拿 unprofiled total 補齊任何分段。direct_total 和 profile_generation_backend_scan '
        '來自不同 passes，不應要求相等。預設只做一個 profile pass，避免逐欄取中位數破壞可加性。\n\n'
        '[每個 seed](backend_accounting_raw.csv)；[每個 n、σ、method 的平均](backend_accounting.csv)。\n',
        encoding='utf-8')
    print(f'PASS: {len(audited)} nonnegative same-pass residuals; {len(summary)} method cells')

if __name__=='__main__': main()
