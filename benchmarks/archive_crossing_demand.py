#!/usr/bin/env python3
"""Package only completed/validated results; old results are read-only checks."""
import argparse
import hashlib
import json
import time
import zipfile
from pathlib import Path

def sha(path): return hashlib.sha256(path.read_bytes()).hexdigest()

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--root',type=Path,default=Path('benchmarks/results/crossing_demand_verified_2026-10-16'))
    parser.add_argument('--stress',type=Path,default=Path('benchmarks/results/crossing_demand_stress_verified_2026-10-16'))
    args=parser.parse_args(); root=args.root; stress=args.stress
    old={
        'benchmarks/results/crossing_factorial_2026-10-15/raw.csv':'953ffe66e032359a6badd0ff0d155fca692f85a28695db548d1c5e56c0bae06f',
        'benchmarks/results/crossing_runs_idle_2026-10-15/raw.csv':'0813bf86873d8538c53a10be85e80dc04237963722f2019156e4cff99610e6df',
        'benchmarks/results/lz_factorial_generated_2026-10-07/raw.csv':'efd8e9236fc9f9dfeb9a98f80fbdc3ef8fd4153ec92c9144698fefad4a976d7c'}
    for path,digest in old.items(): assert sha(Path(path))==digest,path
    validations={}
    for label,folder,expected in [('uniform',root,525),('stress',stress,90)]:
        v=json.loads((folder/'validation.json').read_text(encoding='utf-8'))
        assert v['status']=='PASS' and v['cells']==expected
        provenance=json.loads((folder/'provenance_validation.json').read_text(encoding='utf-8'))
        assert provenance['status']=='PASS' and provenance['accepted_rows']==expected
        assert provenance['raw_sha256']==sha(folder/'raw.csv')
        validations[label]=dict(cells=expected,raw_sha256=sha(folder/'raw.csv'),
                               validation_sha256=sha(folder/'validation.json'))
    helpers=[Path('benchmarks')/name for name in [
        'summarize_crossing_demand.py','archive_crossing_demand.py',
        'validate_crossing_demand.py','validate_crossing_adaptive.py',
        'run_crossing_demand.py','run_crossing_adaptive.py',
        'merge_crossing_demand_batches.py','remeasure_crossing_demand_fluctuations.py',
        'remeasure_crossing_demand_stress.py','polish_crossing_demand_plots.py',
        'audit_crossing_demand_provenance.py','sample_system_load.py']]
    meta=dict(created=time.strftime('%Y-%m-%d %H:%M:%S'),validations=validations,
              unchanged_older_raw=old,helpers={str(p):sha(p) for p in helpers},
              scope='Complete 2x2 demand/cap plus AB-stack; implicit output; no prototype timing pooled')
    (root/'delivery_provenance.json').write_text(json.dumps(meta,indent=2),encoding='utf-8')
    destination=root/'delivery.zip'
    with zipfile.ZipFile(destination,'w',zipfile.ZIP_DEFLATED) as z:
        for label,folder in [('uniform',root),('stress',stress)]:
            for path in sorted(folder.rglob('*')):
                if not path.is_file() or path.name in ['delivery.zip','delivery_package.json','figures.zip']: continue
                if path.suffix not in ['.csv','.json','.md','.png','.zip','.py']: continue
                z.write(path,Path(label)/path.relative_to(folder))
        for path in helpers: z.write(path,Path('analysis')/path.name)
    with zipfile.ZipFile(destination) as z: assert z.testzip() is None
    package=dict(archive=str(destination),sha256=sha(destination),bytes=destination.stat().st_size)
    (root/'delivery_package.json').write_text(json.dumps(package,indent=2),encoding='utf-8')
    print(json.dumps(package,indent=2))

if __name__=='__main__': main()
