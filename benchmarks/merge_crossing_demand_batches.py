#!/usr/bin/env python3
"""Assemble predeclared whole-input reruns without modifying primary records."""
import argparse
import csv
import json
import shutil
import time
from pathlib import Path

import run_crossing_adaptive as harness
import run_crossing_demand as demand
from run_crossing_runs_experiment import save_csv


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--output', type=Path, default=Path(
        'benchmarks/results/crossing_demand_verified_2026-10-16'))
    p.add_argument('--primary', type=Path, default=Path(
        'benchmarks/results/crossing_demand_factorial_2026-10-16'))
    p.add_argument('--rerun', type=Path, default=Path(
        'benchmarks/results/crossing_demand_remeasure_sigma8_2026-10-16'))
    p.add_argument('--remaining', type=Path, default=Path(
        'benchmarks/results/crossing_demand_remaining_2026-10-16'))
    p.add_argument('--quality', type=Path, default=Path(
        'benchmarks/results/crossing_demand_quality_rerun_2026-10-16'))
    a = p.parse_args()
    demand.configure()
    folders = [a.primary, a.rerun, a.remaining, a.quality]
    manifests = [json.loads((r/'manifest.json').read_text(encoding='utf-8')) for r in folders]
    batches = [harness.read(r/'raw.csv') for r in folders]
    assert [len(r) for r in batches[:3]] == [481, 5, 45]
    for manifest, rows in zip(manifests, batches):
        assert manifest['sources'] == manifests[0]['sources']
        assert manifest['binary_sha256'] == manifests[0]['binary_sha256']
        harness.verify(rows)
        for row in rows:
            assert int(row['repeats']) == manifests[0]['config']['repeats']
            assert int(row['budget']) == manifests[0]['config']['budget']
            assert int(row['samples']) == max(1, manifests[0]['config']['sample_symbols']//int(row['n']))
            assert int(row['detailed']) == int(int(row['seed']) in manifests[0]['config']['detail_seeds'])
    for folder, rows in zip(folders[1:], batches[1:]):
        complete = json.loads((folder/'completion.json').read_text(encoding='utf-8'))
        assert complete['rows'] == complete['expected'] == len(rows)
        assert complete['raw_sha256'] == harness.sha(folder/'raw.csv')
    replacement = {harness.key(r) for r in batches[1]}
    assert replacement == {('uniform', 8, 2**24, 20470474, m) for m in harness.METHODS}
    remaining = {harness.key(r) for r in batches[2]}
    assert remaining == {('uniform', s, 2**24, seed, m)
                         for s in [16, 26, 52]
                         for seed in manifests[0]['config']['seeds'] for m in harness.METHODS}
    trusted = batches[0][:475]
    assert {harness.key(r) for r in batches[0][475:480]} == replacement
    assert harness.key(batches[0][480]) == ('uniform', 16, 2**24, 20261016, '11')
    initial = trusted + batches[1] + batches[2]
    lookup = {harness.key(r): r for r in initial}
    quality = json.loads((a.quality/'quality_selection.json').read_text(encoding='utf-8'))
    triggers = {harness.key(r)[:4] for r in initial
                if int(r['max_repeat_ns']) > quality['threshold']*int(r['min_repeat_ns'])}
    assert triggers == {tuple(k) for k in quality['groups']}
    assert len(batches[3]) == quality['expected_cells'] == len(triggers)*5
    assert {harness.key(r) for r in batches[3]} == {k+(m,) for k in triggers for m in harness.METHODS}
    assert quality['source_raw_sha256'] == {str(folder):harness.sha(folder/'raw.csv') for folder in folders[:3]}
    lookup.update((harness.key(r),r) for r in batches[3])
    config = argparse.Namespace(**manifests[0]['config'])
    order = [(f, s, 2**power, seed, m) for f, s, power, seed, m in harness.cases(config)]
    assert set(lookup) == set(order) and len(initial) == 525
    rows = [lookup[k] for k in order]
    harness.verify(rows)
    root = a.output
    if (root/'raw.csv').exists():
        raise RuntimeError('Refusing to overwrite assembled data; use a new output directory')
    root.mkdir(parents=True, exist_ok=True)
    origins = {}
    for folder, batch in zip(folders, [trusted, batches[1], batches[2], batches[3]]):
        digest = harness.sha(folder/'raw.csv')
        for index, row in enumerate(batch, 1):
            origins[harness.key(row)] = dict(source=str(folder), source_data_row=index,
                                             source_raw_sha256=digest)
    provenance = []
    for row in rows:
        k = harness.key(row)
        provenance.append(dict(zip(['family','sigma','n','seed','method'], k), **origins[k]))
    rejected = []
    comparison = []
    for folder,batch in zip(folders,batches):
        for index, old in enumerate(batch,1):
            k = harness.key(old)
            if origins[k]['source'] == str(folder):
                continue
            new = lookup[k]
            assert all(old[f] == new[f] for f in ['samples','outputs','checksum','input_hash','detailed'])
            reason=('One whole-input rerun triggered by repeat max/min > threshold'
                    if k[:4] in triggers else 'Whole-input replacement after common-stage load disturbance')
            rejected.append(dict(source=str(folder), source_data_row=index,
                                 family=k[0],sigma=k[1],n=k[2],seed=k[3],method=k[4],reason=reason))
            item = dict(family=k[0],sigma=k[1],n=k[2],seed=k[3],method=k[4],
                        source_before=str(folder),source_after=origins[k]['source'])
            for field in ['total_ns','coarse_generation_ns','coarse_sa_ns','coarse_crossing_ns']:
                item['before_'+field[:-3]+'_us'] = harness.val(old,field)
                item['remeasured_'+field[:-3]+'_us'] = harness.val(new,field)
            comparison.append(item)
    save_csv(root/'raw.csv', rows)
    save_csv(root/'selection_provenance.csv', provenance)
    save_csv(root/'superseded_rows.csv', rejected)
    save_csv(root/'excluded_primary_rows.csv', [r for r in rejected if r['source']==str(a.primary)])
    save_csv(root/'remeasurement_comparison.csv', comparison)
    archived = []
    for label, folder in zip(['primary_interrupted','sigma8_whole_input_rerun','remaining_whole_inputs','quality_whole_input_rerun'],folders):
        target = root/'measurement_sources'/label
        target.mkdir(parents=True, exist_ok=True)
        for name in ['raw.csv','manifest.json','completion.json','timing_diagnostics.json','quality_selection.json','quality_selection_runner.py','TIMING_STATE_INTERRUPTED.md']:
            if (folder/name).exists():
                shutil.copy2(folder/name, target/name)
        archived.append(dict(label=label, path=str(folder), rows=len(harness.read(folder/'raw.csv')),
                             raw_sha256=harness.sha(folder/'raw.csv')))
    manifest = dict(manifests[0])
    manifest['assembly'] = dict(created=time.strftime('%Y-%m-%d %H:%M:%S'),
        sources=archived, primary_prefix_before_quality_screen=475,
        accepted_primary_rows=sum(origins[k]['source']==str(a.primary) for k in order),
        excluded_records=len(rejected),quality_rerun_groups=len(triggers),quality_threshold=quality['threshold'],
        policy='Predeclared whole-input reruns, never fastest-method or fastest-repeat selection',
        order_note='Sigma8 rerun has seed index zero in its batch, so cyclic method order differs; recorded raw order is preserved in each source CSV',
        disturbance='Primary sigma8 n2^24 seed20470474 and following incomplete sigma16 block; all five treatments replaced together',
        load_observation='At disturbance system CPU was 42-60 percent on 16 logical processors; benchmark was stopped before remeasurement')
    (root/'manifest.json').write_text(json.dumps(manifest,indent=2),encoding='utf-8')
    shutil.copy2(a.primary/'source_snapshot.zip',root/'source_snapshot.zip')
    (root/'completion.json').write_text(json.dumps(dict(rows=525,expected=525,
        completed=time.strftime('%Y-%m-%d %H:%M:%S'),raw_sha256=harness.sha(root/'raw.csv'),
        note='Assembled from unchanged-binary/source batches; see selection_provenance.csv'),indent=2),encoding='utf-8')
    harness.analyze(root, rows)
    demand.factorial(root, rows)
    print(f'COMPLETE: 525 accepted cells; {len(rejected)} superseded rows retained under measurement_sources: {root}')


if __name__ == '__main__':
    main()
