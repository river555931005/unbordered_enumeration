#!/usr/bin/env python3
"""Replace one objectively flagged WHOLE point, preserving all primary records."""
import argparse
import csv
import hashlib
import json
import shutil
import time
import zipfile
from pathlib import Path
from run_crossing_runs_experiment import METHODS, save_csv, verify

def read(path): return list(csv.DictReader(path.open(encoding='utf-8')))
def sha(path): return hashlib.sha256(path.read_bytes()).hexdigest()
def key(r): return (r['family'],int(r['sigma']),int(r['n']),int(r['seed']),r['method'])

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--primary',type=Path,default=Path('benchmarks/results/crossing_runs_bounds_fixed_2026-10-15'))
    parser.add_argument('--replacement',type=Path,required=True)
    args=parser.parse_args()
    a,b=(json.loads((d/'manifest.json').read_text(encoding='utf-8')) for d in [args.primary,args.replacement])
    assert a['binary_sha256']==b['binary_sha256'] and a['sources']==b['sources']
    for field in a['config']:
        if field not in ['powers','sigmas']:
            assert a['config'][field]==b['config'][field],field
    assert b['config']['families']==['uniform'] and b['config']['sigmas']==[2] and b['config']['powers']==[22]
    assert b['config']['methods']==METHODS and len(b['config']['seeds'])==3
    raw=args.primary/'raw.csv'
    primary,replacement=read(raw),read(args.replacement/'raw.csv')
    verify(primary)
    verify(replacement)
    assert len(primary)==504 and len(replacement)==21
    old={key(r):r for r in primary}
    new={key(r):r for r in replacement}
    expected={('uniform',2,2**22,s,m) for s in b['config']['seeds'] for m in METHODS}
    assert set(new)==expected
    comparison=[]
    for k,r in new.items():
        previous=old[k]
        assert all(previous[f]==r[f] for f in ['outputs','checksum','input_hash','samples','repeats','profile_repeats'])
        comparison.append(dict(family=k[0],sigma=k[1],n=k[2],seed=k[3],method=k[4],
            primary_total_us=int(previous['total_ns'])/int(r['outputs'])/1000,
            replacement_total_us=int(r['total_ns'])/int(r['outputs'])/1000,
            primary_generation_us=int(previous['generation_ns'])/int(r['outputs'])/1000,
            replacement_generation_us=int(r['generation_ns'])/int(r['outputs'])/1000))
    backup=args.primary/'raw_primary_before_state_rerun.csv'
    if backup.exists(): raise RuntimeError('already merged; refusing to overwrite primary provenance')
    shutil.copy2(raw,backup)
    shutil.copy2(args.primary/'completion.json',args.primary/'completion_primary.json')
    with zipfile.ZipFile(args.primary/'figures_primary_before_state_rerun.zip','w',zipfile.ZIP_DEFLATED) as z:
        for p in sorted(args.primary.glob('*.png')): z.write(p,p.name)
        for p in sorted((args.primary/'per_point').glob('*.png')): z.write(p,'per_point/'+p.name)
    merged=[new.get(key(r),r) for r in primary]
    verify(merged)
    save_csv(raw,merged)
    save_csv(args.primary/'state_rerun_comparison.csv',comparison)
    log=dict(replaced_rows=21,point=dict(family='uniform',sigma=2,n=2**22),
        reason='Abrupt common generation-time change during primary seed 20470473; replace the complete point, not selected winners.',
        protocol='Identical binary/source hashes; same samples, repeats, profile passes, core, method order seed and all three input seeds.',
        primary_raw_sha256=sha(backup),replacement_raw_sha256=sha(args.replacement/'raw.csv'),
        replacement=str(args.replacement),final_raw_sha256=sha(raw),merged=time.strftime('%Y-%m-%d %H:%M:%S'))
    (args.primary/'rerun_log.json').write_text(json.dumps(log,indent=2),encoding='utf-8')
    completion=json.loads((args.primary/'completion_primary.json').read_text(encoding='utf-8'))
    completion.update(raw_sha256=sha(raw),postprocessing='one whole-point timing-state rerun; see rerun_log.json')
    (args.primary/'completion.json').write_text(json.dumps(completion,indent=2),encoding='utf-8')
    print('Merged 21 replacement rows; all 504 cells retained; primary records and figures preserved')

if __name__=='__main__': main()
