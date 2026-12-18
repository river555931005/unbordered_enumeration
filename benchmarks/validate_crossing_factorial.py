#!/usr/bin/env python3
"""Validate the complete frozen no-SIMD factorial delivery."""
import argparse
import hashlib
import itertools
import json
import zipfile
from pathlib import Path
from PIL import Image
from run_crossing_factorial import METHODS, ROOT, read, verify, accounting

def sha(path): return hashlib.sha256(path.read_bytes()).hexdigest()

def main():
    p=argparse.ArgumentParser(description=__doc__); p.add_argument('--input',type=Path,default=ROOT); args=p.parse_args()
    root=args.input; m=json.loads((root/'manifest.json').read_text(encoding='utf-8')); c=m['config']
    assert c['methods']==METHODS and c['sigmas']==[2,3,4,8,16,26,52] and c['powers']==[20,22,24]
    assert c['seeds']==[20261015,20365744,20470473] and c['detail_seeds']==[20261015]
    assert c['repeats']==3 and c['core']==2 and c['sample_symbols']==262144
    rows=read(root/'raw.csv'); actual=verify(rows)
    expected=set(itertools.product(['uniform'],c['sigmas'],[2**x for x in c['powers']],c['seeds'],METHODS))
    assert len(rows)==567 and actual==expected
    assert len(read(root/'summary.csv'))==189
    assert len(read(root/'conditional_effects_raw.csv'))==756
    assert len(read(root/'conditional_effects.csv'))==252
    assert len(read(root/'factorial_contrasts_raw.csv'))==630
    assert len(read(root/'accounting_raw.csv'))==756
    assert len(read(root/'factor_attribution.csv'))==63
    assert len(read(root/'factorial_contrasts.csv'))==210
    assert len(read(root/'baseline_comparisons.csv'))==315
    detail_rows=0
    for r in rows:
        assert int(r['samples'])==1 and int(r['repeats'])==3
        assert 0<int(r['outputs'])<=int(r['n'])
        assert 0<int(r['min_repeat_ns'])<=int(r['total_ns'])<=int(r['max_repeat_ns'])
        assert int(r['detailed'])==int(int(r['seed']) in c['detail_seeds'])
        accounting(r,'coarse')
        if int(r['detailed']): accounting(r,'detail'); detail_rows+=1
        else: assert all(int(v)==0 for k,v in r.items() if k.startswith('detail_'))
        if r['method']!='base':
            a,b,d=map(int,r['method']); assert int(r['mask'])==a+2*b+4*d
            assert int(r['count_cross_calls'])==int(r['count_period_rejected'])+int(r['count_cross_stored'])
            assert int(r['count_coverage_calls'])==int(r['count_cross_stored'])+int(r['count_prop_stored'])
            if not a: assert int(r['count_left_skipped'])==0
            if not b: assert int(r['count_right_skipped'])==0
            if d:
                assert int(r['count_find_calls'])==int(r['count_find_hops'])==0
                assert int(r['count_diff_updates'])==2*int(r['count_valid_intervals'])
            else:
                assert int(r['count_diff_updates'])==0
                assert int(r['count_new_marks'])==int(r['n'])-int(r['outputs'])
                assert int(r['count_find_calls'])==int(r['count_valid_intervals'])+2*int(r['count_new_marks'])
    assert detail_rows==189
    completion=json.loads((root/'completion.json').read_text(encoding='utf-8'))
    assert completion['rows']==completion['expected']==567
    assert completion['raw_sha256']==sha(root/'raw.csv')
    assert m['binary_sha256']==sha(Path(m['binary']))
    for name,digest in m['sources'].items(): assert sha(Path(name))==digest,name
    with zipfile.ZipFile(root/'source_snapshot.zip') as z:
        assert z.testzip() is None and len(z.namelist())==len(set(z.namelist()))==len(m['sources'])
        for name,digest in m['sources'].items():
            archive_name=Path(name).resolve().relative_to(Path.cwd()).as_posix()
            assert hashlib.sha256(z.read(archive_name)).hexdigest()==digest,name
    verification=json.loads((root/'verification.json').read_text(encoding='utf-8'))
    assert all(v['returncode']==0 for v in verification)
    for v in verification:
        if v['name'] in ['release','hardened']:
            assert v['tests']==94 and v['failures']==v['disabled']==0
    images=list((root/'per_point').glob('*.png'))+list((root/'detail').glob('*.png'))+[root/'largest_n_totals.png']
    assert len(list((root/'per_point').glob('*.png')))==len(list((root/'detail').glob('*.png')))==21
    for path in images:
        with Image.open(path) as im: assert im.width>=2000 and im.height>=900; im.verify()
    with zipfile.ZipFile(root/'figures.zip') as z:
        assert len(z.namelist())==43 and z.testzip() is None
        for path in images: assert z.read(path.relative_to(root).as_posix())==path.read_bytes()
    historical={
        'lz_factorial_generated_2026-10-07':'efd8e9236fc9f9dfeb9a98f80fbdc3ef8fd4153ec92c9144698fefad4a976d7c',
        'crossing_runs_idle_2026-10-15':'0813bf86873d8538c53a10be85e80dc04237963722f2019156e4cff99610e6df',
    }
    for name,digest in historical.items(): assert sha(Path('benchmarks/results')/name/'raw.csv')==digest,name
    report=dict(status='PASS',measurements=567,point_seed_batches=63,summary_rows=189,
        complete_factorial_methods=8,additional_original_controls=1,sigmas=7,lengths=3,
        coarse_profiles=567,detailed_profiles=189,conditional_pairs=756,contrasts=630,figures=43,
        release_tests=94,hardened_tests=94,raw_sha256=sha(root/'raw.csv'),binary_sha256=m['binary_sha256'],
        source_files=len(m['sources']),historical_raw_unchanged=True,validator_sha256=sha(Path(__file__)))
    (root/'validation.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(report,indent=2))

if __name__=='__main__': main()
