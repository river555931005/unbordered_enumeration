#!/usr/bin/env python3
"""One quality-triggered whole-input rerun, retaining the frozen timing engine."""
import argparse
import json
import shutil
import sys
import time
from pathlib import Path

import run_crossing_adaptive as harness
import run_crossing_demand as demand


def accepted_before_quality_rerun():
    roots = [Path('benchmarks/results')/name for name in [
        'crossing_demand_factorial_2026-10-16',
        'crossing_demand_remeasure_sigma8_2026-10-16',
        'crossing_demand_remaining_2026-10-16']]
    batches = [harness.read(p/'raw.csv') for p in roots]
    assert [len(b) for b in batches] == [481,5,45]
    rows = batches[0][:475] + batches[1] + batches[2]
    assert len(rows) == 525
    harness.verify(rows)
    return roots, rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, default=Path(
        'benchmarks/results/crossing_demand_quality_rerun_2026-10-16'))
    parser.add_argument('--threshold', type=float, default=1.25)
    a = parser.parse_args()
    demand.configure()
    roots, rows = accepted_before_quality_rerun()
    triggers = [r for r in rows if int(r['max_repeat_ns']) > a.threshold*int(r['min_repeat_ns'])]
    groups = {harness.key(r)[:4] for r in triggers}
    assert groups, 'No fluctuating whole-input groups to rerun'
    a.output.mkdir(parents=True, exist_ok=True)
    selection = dict(created=time.strftime('%Y-%m-%d %H:%M:%S'),threshold=a.threshold,
        policy='One rerun of all five methods for every input with any repeat max/min above threshold; retain rerun unconditionally, not the faster batch',
        source_raw_sha256={str(p):harness.sha(p/'raw.csv') for p in roots},
        groups=[list(k) for k in sorted(groups)], expected_cells=len(groups)*5,
        triggers=[dict(family=r['family'],sigma=int(r['sigma']),n=int(r['n']),seed=int(r['seed']),
                       method=r['method'],repeat_max_min=int(r['max_repeat_ns'])/int(r['min_repeat_ns'])) for r in triggers],
        runner_sha256=harness.sha(Path(__file__)))
    record=a.output/'quality_selection.json'
    if record.exists():
        old=json.loads(record.read_text(encoding='utf-8'))
        assert all(old[k]==selection[k] for k in selection if k!='created'), 'Refusing changed selection'
    else:
        record.write_text(json.dumps(selection,indent=2),encoding='utf-8')
        shutil.copy2(Path(__file__),a.output/'quality_selection_runner.py')
    original_cases = harness.cases
    def selected_cases(args):
        for family,sigma,power,seed,method in original_cases(args):
            if (family,sigma,2**power,seed) in groups:
                yield family,sigma,power,seed,method
    harness.cases=selected_cases
    original_analyze=harness.analyze
    def analyze(root, measured):
        original_analyze(root,measured)
        demand.factorial(root,measured)
    harness.analyze=analyze
    sys.argv=[sys.argv[0],'--output',str(a.output)]
    print(f'PREDECLARED {len(groups)} whole inputs / {len(groups)*5} cells; threshold={a.threshold}; no fastest-batch selection',flush=True)
    harness.main()


if __name__=='__main__':
    main()
