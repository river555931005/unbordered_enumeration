#!/usr/bin/env python3
"""Read-only integrity checks for the completed bounds-fixed experiment."""
import argparse
import csv
import hashlib
import itertools
import json
import zipfile
from pathlib import Path
from PIL import Image
from run_crossing_runs_experiment import METHODS, verify


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def read(path):
    return list(csv.DictReader(path.open(encoding='utf-8')))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--input', type=Path, default=Path(
        'benchmarks/results/crossing_runs_idle_2026-10-15'))
    args = parser.parse_args()
    root = args.input
    manifest = json.loads((root/'manifest.json').read_text(encoding='utf-8'))
    config = manifest['config']
    assert config['powers'] == [10, 14, 18, 20, 22, 24]
    assert config['sigmas'] == [2, 3, 4, 26]
    assert config['methods'] == METHODS and len(config['seeds']) == 3
    assert config['repeats'] == 3 and config['profile_repeats'] == 1
    assert config['core'] == 2 and config['sample_symbols'] == 262144
    rows = read(root/'raw.csv')
    verify(rows)
    keys = [(r['family'], int(r['sigma']), int(r['n']), int(r['seed']), r['method']) for r in rows]
    expected = set(itertools.product(['uniform'], config['sigmas'],
        [2**p for p in config['powers']], config['seeds'], METHODS))
    assert len(keys) == 504 and set(keys) == expected
    for r in rows:
        n, samples, outputs = (int(r[k]) for k in ['n', 'samples', 'outputs'])
        assert samples == max(1, 262144//n)
        assert 0 < outputs <= n*samples
        assert int(r['repeats']) == 3 and int(r['profile_repeats']) == 1
        assert 0 < int(r['min_repeat_ns']) <= int(r['total_ns']) <= int(r['max_repeat_ns'])
    assert sha(Path(manifest['binary'])) == manifest['binary_sha256']
    for name, digest in manifest['sources'].items():
        assert sha(Path(name)) == digest, name
    completion = json.loads((root/'completion.json').read_text(encoding='utf-8'))
    assert completion['rows'] == completion['expected'] == 504
    assert completion['raw_sha256'] == sha(root/'raw.csv')
    assert len(read(root/'summary.csv')) == 168
    assert len(read(root/'paired_effects.csv')) == 792
    assert len(read(root/'paired_summary.csv')) == 264
    assert len(read(root/'backend_accounting_raw.csv')) == 504
    assert len(read(root/'backend_accounting.csv')) == 168
    verification = json.loads((root/'verification.json').read_text(encoding='utf-8'))
    assert {r['name'] for r in verification} == {'probe_original', 'probe_helper', 'release', 'hardened'}
    assert all(r['returncode'] == 0 for r in verification)
    for test in [r for r in verification if r['name'] in ['release', 'hardened']]:
        assert test['tests'] == 89 and test['failures'] == test['disabled'] == 0
    assert 'competing work ended' in manifest['background_load']
    assert not (root/'rerun_log.json').exists(), 'final round must be a complete fresh grid'
    images = sorted(root.glob('*.png')) + sorted((root/'per_point').glob('*.png'))
    assert len(list((root/'per_point').glob('*.png'))) == 24
    for path in images:
        with Image.open(path) as im:
            assert im.width >= 1000 and im.height >= 500
            im.verify()
    with zipfile.ZipFile(root/'figures.zip') as z:
        assert z.testzip() is None
        assert len(z.namelist()) == len(images)
        for path in images:
            assert z.read(path.relative_to(root).as_posix()) == path.read_bytes()
    provenance = json.loads((root/'build_provenance.json').read_text(encoding='utf-8'))
    assert provenance['binary_sha256'] == manifest['binary_sha256']
    assert 'HARDENING' not in provenance['flags']
    with zipfile.ZipFile(root/'source_snapshot.zip') as z:
        assert z.testzip() is None
        assert len(z.namelist()) == len(set(z.namelist()))
        assert set(z.namelist()) == set(provenance['source_sha256'])
        for name, digest in provenance['source_sha256'].items():
            assert hashlib.sha256(z.read(name)).hexdigest() == digest, name
    historical = Path('benchmarks/results/lz_factorial_generated_2026-10-07/raw.csv')
    assert sha(historical) == 'efd8e9236fc9f9dfeb9a98f80fbdc3ef8fd4153ec92c9144698fefad4a976d7c'
    result = dict(status='PASS', measurements=504, distinct_parent_batches=72,
        summary_rows=168, figures=len(images), per_point_figures=24,
        paired_rows=792, whole_point_replacement_rows=0,
        release_tests=89, hardened_tests=89,
        raw_sha256=sha(root/'raw.csv'), binary_sha256=manifest['binary_sha256'],
        source_snapshot_files=len(provenance['source_sha256']), historical_archive_unchanged=True)
    (root/'validation.json').write_text(json.dumps(result, indent=2)+'\n', encoding='utf-8')
    print(json.dumps(result, indent=2))


if __name__ == '__main__':
    main()
