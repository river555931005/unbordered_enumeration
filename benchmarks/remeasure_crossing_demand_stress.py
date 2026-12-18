#!/usr/bin/env python3
"""One whole-input quality rerun of stress cases, then provenance-safe assembly."""
import argparse
import json
import shutil
import sys
import time
from pathlib import Path

import run_crossing_adaptive as harness
import run_crossing_demand as demand
from run_crossing_runs_experiment import save_csv


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--primary',type=Path,default=Path('benchmarks/results/crossing_demand_stress_2026-10-16'))
    p.add_argument('--rerun',type=Path,default=Path('benchmarks/results/crossing_demand_stress_quality_2026-10-16'))
    p.add_argument('--output',type=Path,default=Path('benchmarks/results/crossing_demand_stress_verified_2026-10-16'))
    p.add_argument('--threshold',type=float,default=1.25)
    a=p.parse_args(); demand.configure()
    original_manifest=json.loads((a.primary/'manifest.json').read_text(encoding='utf-8'))
    original_complete=json.loads((a.primary/'completion.json').read_text(encoding='utf-8'))
    primary=harness.read(a.primary/'raw.csv')
    assert len(primary)==original_complete['rows']==original_complete['expected']==90
    assert harness.sha(a.primary/'raw.csv')==original_complete['raw_sha256']
    harness.verify(primary)
    groups={harness.key(r)[:4] for r in primary
            if int(r['max_repeat_ns'])>a.threshold*int(r['min_repeat_ns'])}
    assert groups, 'No quality rerun needed'
    selection=dict(created=time.strftime('%Y-%m-%d %H:%M:%S'),threshold=a.threshold,
        groups=[list(k) for k in sorted(groups)],expected_cells=len(groups)*5,
        primary_raw_sha256=harness.sha(a.primary/'raw.csv'),runner_sha256=harness.sha(Path(__file__)),
        policy='One rerun of all five methods for every input with any max/min above threshold; unconditional replacement, never fastest-batch selection')
    a.rerun.mkdir(parents=True,exist_ok=True)
    record=a.rerun/'quality_selection.json'
    if record.exists():
        old=json.loads(record.read_text(encoding='utf-8'))
        assert all(old[k]==selection[k] for k in selection if k!='created')
    else:
        record.write_text(json.dumps(selection,indent=2),encoding='utf-8')
        shutil.copy2(Path(__file__),a.rerun/'quality_selection_runner.py')
    original_cases=harness.cases
    def selected_cases(args):
        for family,sigma,power,seed,method in original_cases(args):
            if (family,sigma,2**power,seed) in groups:
                yield family,sigma,power,seed,method
    harness.cases=selected_cases
    original_analyze=harness.analyze
    def analyze(root,rows):
        original_analyze(root,rows); demand.factorial(root,rows)
    harness.analyze=analyze
    sys.argv=[sys.argv[0],'--output',str(a.rerun)]
    for name,value in original_manifest['config'].items():
        sys.argv.append('--'+name.replace('_','-'))
        sys.argv.extend(str(v) for v in value) if isinstance(value,list) else sys.argv.append(str(value))
    print(f'STRESS QUALITY: {len(groups)} whole inputs / {len(groups)*5} cells',flush=True)
    harness.main()
    replacement=harness.read(a.rerun/'raw.csv')
    assert len(replacement)==len(groups)*5
    assert {harness.key(r) for r in replacement}=={k+(m,) for k in groups for m in harness.METHODS}
    rerun_manifest=json.loads((a.rerun/'manifest.json').read_text(encoding='utf-8'))
    assert rerun_manifest['sources']==original_manifest['sources']
    assert rerun_manifest['binary_sha256']==original_manifest['binary_sha256']
    new={harness.key(r):r for r in replacement}
    merged=[]; provenance=[]; superseded=[]
    for index,row in enumerate(primary,1):
        k=harness.key(row); selected=new.get(k,row)
        assert all(row[f]==selected[f] for f in ['samples','outputs','checksum','input_hash','detailed'])
        merged.append(selected)
        provenance.append(dict(family=k[0],sigma=k[1],n=k[2],seed=k[3],method=k[4],
                               source=str(a.rerun if k in new else a.primary)))
        if k in new:
            superseded.append(dict(source=str(a.primary),source_data_row=index,
                family=k[0],sigma=k[1],n=k[2],seed=k[3],method=k[4],
                before_total_us=harness.val(row,'total_ns'),remeasured_total_us=harness.val(selected,'total_ns')))
    harness.verify(merged)
    root=a.output
    if (root/'raw.csv').exists(): raise RuntimeError('Refusing to overwrite assembled stress data')
    root.mkdir(parents=True,exist_ok=True)
    save_csv(root/'raw.csv',merged)
    save_csv(root/'selection_provenance.csv',provenance)
    save_csv(root/'superseded_rows.csv',superseded)
    for label,folder in [('primary',a.primary),('quality_rerun',a.rerun)]:
        target=root/'measurement_sources'/label; target.mkdir(parents=True,exist_ok=True)
        for name in ['raw.csv','manifest.json','completion.json','quality_selection.json','quality_selection_runner.py']:
            if (folder/name).exists(): shutil.copy2(folder/name,target/name)
    manifest=dict(original_manifest)
    manifest['assembly']=dict(created=time.strftime('%Y-%m-%d %H:%M:%S'),
        primary_raw_sha256=harness.sha(a.primary/'raw.csv'),rerun_raw_sha256=harness.sha(a.rerun/'raw.csv'),
        quality_threshold=a.threshold,quality_rerun_groups=len(groups),superseded_rows=len(superseded),
        policy=selection['policy'])
    (root/'manifest.json').write_text(json.dumps(manifest,indent=2),encoding='utf-8')
    shutil.copy2(a.primary/'source_snapshot.zip',root/'source_snapshot.zip')
    (root/'completion.json').write_text(json.dumps(dict(rows=90,expected=90,
        completed=time.strftime('%Y-%m-%d %H:%M:%S'),raw_sha256=harness.sha(root/'raw.csv')),indent=2),encoding='utf-8')
    original_analyze(root,merged); demand.factorial(root,merged)
    print(f'STRESS VERIFIED: 90 cells; {len(superseded)} original records retained: {root}',flush=True)


if __name__=='__main__': main()
