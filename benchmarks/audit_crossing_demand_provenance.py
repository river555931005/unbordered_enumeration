#!/usr/bin/env python3
"""Verify that every accepted CSV row comes from one intact whole-input batch."""
import csv
import hashlib
import json
import time
from pathlib import Path

import run_crossing_adaptive as harness
import run_crossing_demand as demand


def read(path): return list(csv.DictReader(path.open(encoding='utf-8')))
def sha(path): return hashlib.sha256(path.read_bytes()).hexdigest()


def audit(root,stress=False):
    manifest=json.loads((root/'manifest.json').read_text(encoding='utf-8'))
    accepted={harness.key(r):r for r in read(root/'raw.csv')}
    provenance=read(root/'selection_provenance.csv')
    assert len(accepted)==len(provenance)==(90 if stress else 525)
    assembly=manifest['assembly']; sources={}; copies={}
    if stress:
        for label,name in [('primary','crossing_demand_stress_2026-10-16'),
                           ('quality_rerun','crossing_demand_stress_quality_2026-10-16')]:
            sources[str(Path('benchmarks/results')/name)]=label
    else:
        sources={x['path']:x['label'] for x in assembly['sources']}
    for source,label in sources.items():
        folder=root/'measurement_sources'/label
        original=Path(source)
        assert sha(original/'raw.csv')==sha(folder/'raw.csv')
        archived=json.loads((folder/'manifest.json').read_text(encoding='utf-8'))
        assert archived['sources']==manifest['sources'] and archived['binary_sha256']==manifest['binary_sha256']
        copies[source]=read(folder/'raw.csv')
        selection=folder/'quality_selection.json'
        if selection.exists():
            meta=json.loads(selection.read_text(encoding='utf-8'))
            assert sha(folder/'quality_selection_runner.py')==meta['runner_sha256']
    owners={}; seen=set()
    for entry in provenance:
        key=harness.key(entry); assert key not in seen; seen.add(key)
        source=entry['source']; rows=copies[source]
        if 'source_data_row' in entry:
            row=rows[int(entry['source_data_row'])-1]
            assert entry['source_raw_sha256']==sha(root/'measurement_sources'/sources[source]/'raw.csv')
        else:
            row={harness.key(r):r for r in rows}[key]
        assert row==accepted[key],key
        owners.setdefault(key[:4],set()).add(source)
    assert seen==set(accepted)
    assert all(len(value)==1 for value in owners.values()), 'Mixed-treatment source selection'
    superseded=read(root/'superseded_rows.csv')
    assert sum(len(rows) for rows in copies.values())==len(accepted)+len(superseded)
    for row in superseded:
        key=harness.key(row)
        source=row['source']
        assert harness.key(copies[source][int(row['source_data_row'])-1])==key
        assert source not in owners[key[:4]]
    result=dict(status='PASS',checked=time.strftime('%Y-%m-%d %H:%M:%S'),
        accepted_rows=len(accepted),whole_input_groups=len(owners),
        original_rows_retained=sum(len(r) for r in copies.values()),superseded_rows=len(superseded),
        one_source_per_whole_input=True,exact_source_row_equality=True,
        raw_sha256=sha(root/'raw.csv'),auditor_sha256=sha(Path(__file__)))
    (root/'provenance_validation.json').write_text(json.dumps(result,indent=2),encoding='utf-8')
    print(json.dumps(result,indent=2))


if __name__=='__main__':
    demand.configure()
    audit(Path('benchmarks/results/crossing_demand_verified_2026-10-16'))
    audit(Path('benchmarks/results/crossing_demand_stress_verified_2026-10-16'),stress=True)
