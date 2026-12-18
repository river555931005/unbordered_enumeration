#!/usr/bin/env python3
"""Validate frozen source/binary provenance, exact outputs, work bounds and figures."""
import argparse
import csv
import hashlib
import json
import statistics
import time
import xml.etree.ElementTree as ET
import zipfile
from pathlib import Path
from run_crossing_adaptive import METHODS, cases, verify
import run_crossing_adaptive as harness

def sha(path): return hashlib.sha256(path.read_bytes()).hexdigest()

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('root',type=Path)
    p.add_argument('--verification',type=Path,default=Path('benchmarks/results/crossing_adaptive_verification_2026-10-16'))
    p.add_argument('--expected-tests',type=int,default=99)
    a=p.parse_args(); root=a.root
    manifest=json.loads((root/'manifest.json').read_text(encoding='utf-8'))
    completion=json.loads((root/'completion.json').read_text(encoding='utf-8'))
    rows=list(csv.DictReader((root/'raw.csv').open(encoding='utf-8')))
    seen=verify(rows)
    config=argparse.Namespace(**manifest['config'])
    expected={(f,s,2**power,seed,m) for f,s,power,seed,m in cases(config)}
    assert seen==expected and len(rows)==completion['rows']==completion['expected']
    assert sha(root/'raw.csv')==completion['raw_sha256']
    assert sha(Path(manifest['binary']))==manifest['binary_sha256']
    with zipfile.ZipFile(root/'source_snapshot.zip') as z:
        assert z.testzip() is None
        for path,digest in manifest['sources'].items():
            assert sha(Path(path))==digest,path
            member=Path(path).resolve().relative_to(Path.cwd()).as_posix()
            assert hashlib.sha256(z.read(member)).hexdigest()==digest,path
    tests=[]
    for name in ['release','hardened']:
        path=a.verification/(name+'.xml'); t=ET.parse(path).getroot()
        assert int(t.attrib['tests'])==a.expected_tests and int(t.attrib['failures'])==int(t.attrib['errors'])==0
        binary=Path('build-win')/('test_all.exe' if name=='release' else 'test_all_hardened.exe')
        tests.append(dict(name=name,tests=a.expected_tests,seconds=float(t.attrib['time']),sha256=sha(path),binary_sha256=sha(binary)))
    tables={}; fallbacks={}; pairwins={}; identity={}
    for r in rows:
        group=(r['family'],int(r['sigma']),int(r['n']),int(r['seed']))
        identity.setdefault(group,{})[r['method']]=r
        assert 0<int(r['outputs'])<=int(r['n'])*int(r['samples'])
        if r['method']!='base':
            assert int(r['count_window_characters'])<=4*(2*int(r['n'])+1)*int(r['samples'])
        if r['method'] in ['control','00','01']:
            assert int(r['count_table_entries'])==2*int(r['count_window_characters'])
        if r['method'] in ['adaptive','10','11']:
            assert int(r['count_table_entries'])<=2*int(r['count_window_characters'])
            count=int(r['count_left_fallbacks'])+int(r['count_right_fallbacks'])
            assert count<=int(r['count_boundaries'])
            tables[r['family']]=tables.get(r['family'],0)+int(r['count_table_entries'])
            fallbacks[r['family']]=fallbacks.get(r['family'],0)+count
    for group,d in identity.items():
        assert set(d)==set(harness.METHODS)
        before=float(d['base']['total_ns']); after=float(d[harness.MAIN_METHOD]['total_ns'])
        tally=pairwins.setdefault(group[0],dict(wins=0,pairs=0))
        tally['pairs']+=1; tally['wins']+=int(before>after)
    from PIL import Image
    images=[]
    for path in sorted(root.rglob('*.png')):
        with Image.open(path) as im: size=im.size; im.verify()
        images.append(dict(path=path.relative_to(root).as_posix(),size=size,sha256=sha(path)))
    with zipfile.ZipFile(root/'figures.zip') as z:
        assert z.testzip() is None and len(z.namelist())==len(images)
    result=dict(status='PASS',checked=time.strftime('%Y-%m-%d %H:%M:%S'),cells=len(rows),
        paired_inputs=len(identity),pair_wins_vs_base=pairwins,tests=tests,
        binary_sha256=manifest['binary_sha256'],raw_sha256=sha(root/'raw.csv'),
        source_files=len(manifest['sources']),fallbacks_by_family=fallbacks,
        adaptive_table_entries_by_family=tables,
        median_repeat_max_min=statistics.median(int(r['max_repeat_ns'])/int(r['min_repeat_ns']) for r in rows),
        images=images,validator_sha256=sha(Path(__file__)))
    (root/'validation.json').write_text(json.dumps(result,indent=2),encoding='utf-8')
    with zipfile.ZipFile(root/'verification_snapshot.zip','w',zipfile.ZIP_DEFLATED) as z:
        for name in ['release','hardened']:
            path=a.verification/(name+'.xml'); z.write(path,path.name)
        z.write(Path(__file__),Path(__file__).name)
        z.write(root/'validation.json','validation.json')
    print(json.dumps({k:v for k,v in result.items() if k!='images'},indent=2))

if __name__=='__main__': main()
