#!/usr/bin/env python3
"""Lossless delivery snapshot, separate from the frozen timing-input manifest."""
import hashlib
import json
import zipfile
from pathlib import Path
from run_crossing_factorial import ROOT

def sha(p): return hashlib.sha256(p.read_bytes()).hexdigest()

def main():
    root=ROOT
    sources=[Path('benchmarks')/name for name in [
        'summarize_crossing_factorial.py','validate_crossing_factorial.py',
        'archive_crossing_factorial.py','verify_crossing_runs_experiment.py']]
    files=[]
    for suffix in ['*.csv','*.json','*.md','*.txt']: files+=list(root.glob(suffix))
    files=[p for p in files if p.name!='delivery_provenance.json']
    files+=list((root/'verification').glob('*'))
    with zipfile.ZipFile(root/'data_snapshot.zip','w',zipfile.ZIP_DEFLATED) as z:
        for p in sorted(files): z.write(p,p.relative_to(root).as_posix())
        for p in sources: z.write(p,'analysis/'+p.name)
    with zipfile.ZipFile(root/'data_snapshot.zip') as z:
        assert z.testzip() is None
        assert z.read('raw.csv')==(root/'raw.csv').read_bytes()
    result=dict(raw_sha256=sha(root/'raw.csv'),
        artifact_sha256={name:sha(root/name) for name in ['data_snapshot.zip','figures.zip','source_snapshot.zip']},
        analysis_sources={str(p):sha(p) for p in sources})
    (root/'delivery_provenance.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(result,indent=2))

if __name__=='__main__': main()
