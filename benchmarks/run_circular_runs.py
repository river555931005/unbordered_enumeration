"""Circular runs (cr) against the LZ baselines and EF; same protocol as
run_crossing_batch.py (frozen, sequential, paired; idle gate; whole-group
re-measurement).  No row is ever
discarded or replaced: re-measurement of a fluctuating group is appended as a
new round of *all* methods of that group.

  python benchmarks/run_circular_runs.py --output DIR [--stress [--families F ...]] [--resume]
  python benchmarks/run_circular_runs.py --output DIR --remeasure   # flagged groups
"""
import argparse, csv, ctypes, datetime, hashlib, json, os, platform, subprocess, time, zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BINARY = ROOT / 'build-runs' / 'crossing_batch_bench.exe'
METHODS = ['shared', 'demand', 'sieve4', 'c100', 'c111', 'ef', 'cr']
CR_PHASES = ['init', 'rotation', 'order0', 'order1', 'finish']
SIGMAS = [2, 3, 4, 8, 16, 26, 52]
LENGTHS = [1 << e for e in (6, 10, 14, 18, 21, 24)]
SEEDS = [191100, 191101, 191102]
SAMPLES = {1 << 6: 4096, 1 << 10: 256, 1 << 14: 16, 1 << 18: 2}
STRESS = [('almost_unary', 2), ('fibonacci', 2), ('thue_morse', 2),
          ('near_periodic', 2), ('near_periodic', 8), ('near_periodic', 52)]
STRESS_LENGTHS = [1 << 18, 1 << 21, 1 << 24]
REPEATS, CORE, BUDGET, SPREAD = 3, 2, 8, 1.25
IDLE_BUSY_PCT, IDLE_MAX_WAIT_S = 20.0, 6 * 3600


class FileTime(ctypes.Structure):
    _fields_ = [('low', ctypes.c_uint32), ('high', ctypes.c_uint32)]


def cpu_times():
    v = [FileTime() for _ in range(3)]
    if not ctypes.windll.kernel32.GetSystemTimes(*(ctypes.byref(x) for x in v)):
        return None
    idle, kernel, user = [x.low + (x.high << 32) for x in v]
    return idle, kernel + user


def busy_between(a, b):
    if not a or not b or b[1] <= a[1]:
        return -1.0
    return 100.0 * (1 - (b[0] - a[0]) / (b[1] - a[1]))


def wait_idle():
    """Wait until the system is quiet (5 s windows).  Never skips a group."""
    start = time.monotonic()
    while True:
        a = cpu_times(); time.sleep(5); b = cpu_times()
        busy = busy_between(a, b)
        if busy < IDLE_BUSY_PCT or time.monotonic() - start > IDLE_MAX_WAIT_S:
            return busy, time.monotonic() - start


def now():
    return datetime.datetime.now(datetime.timezone(datetime.timedelta(hours=8))).isoformat()


def sha(p):
    return hashlib.sha256(Path(p).read_bytes()).hexdigest()


def groups(stress, families=None):
    if not stress:
        for n in LENGTHS:
            for sigma in SIGMAS:
                for seed in SEEDS:
                    yield dict(family='uniform', sigma=sigma, n=n, seed=seed, samples=SAMPLES.get(n, 1))
    else:
        for n in STRESS_LENGTHS:
            for family, sigma in STRESS:
                if families and family not in families:
                    continue
                yield dict(family=family, sigma=sigma, n=n, seed=191200, samples=1)


def gkey(r):
    return (r['family'], r['sigma'], r['n'], r['seed'])


def run_one(c, method, round_id, index):
    cmd = [str(BINARY), str(c['n']), str(c['sigma']), str(c['samples']), str(REPEATS),
           str(c['seed']), str(CORE), method, c['family'], str(BUDGET)]
    before, start, stamp = cpu_times(), time.monotonic(), now()
    proc = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True)
    if proc.returncode:
        raise RuntimeError(f'benchmark failed {cmd}: {proc.stderr}')
    row = json.loads(proc.stdout)
    row.update(round=round_id, started=stamp, wall_seconds=time.monotonic() - start,
               execution_index=index, system_cpu_busy_pct=busy_between(before, cpu_times()))
    row['total_spread'] = row['max_total_ns'] / max(1, row['min_total_ns'])
    cross = [r['crossing_ns'] for r in row['timer_rounds']]
    row['crossing_spread'] = max(cross) / max(1, min(cross)) if method not in ('ef', 'cr') else 1.0
    exclusive = ['reset', 'doubled', 'init', 'sa', 'post_sa', 'buckets_init', 'crossing', 'paint',
                 'propagation', 'finish', 'release']
    for r in row['timer_rounds']:
        r['backend_residual_ns'] = r['backend_ns'] - sum(r[k + '_ns'] for k in exclusive) \
            - r['ef_runs_ns'] - r['ef_coverage_ns'] - sum(r['cr_' + k + '_ns'] for k in CR_PHASES)
        if r['backend_residual_ns'] < 0:
            raise RuntimeError('overlapping phase accounting')
    return row


def check_pairs(block):
    ref = block[0]
    for r in block[1:]:
        for f in ('outputs', 'checksum', 'input_hash'):
            if r[f] != ref[f]:
                raise RuntimeError(f'paired mismatch {f}: {r["method"]} vs {ref["method"]}')
    lz = [r for r in block if r['method'] not in ('ef', 'cr')]
    for r in lz[1:]:
        for f in ('count_factors', 'count_boundaries', 'count_window_characters'):
            if r[f] != lz[0][f]:
                raise RuntimeError(f'paired mismatch {f}')


def flagged(block):
    return any(r['total_spread'] > SPREAD or r['crossing_spread'] > SPREAD for r in block)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--output', type=Path, required=True)
    ap.add_argument('--stress', action='store_true')
    ap.add_argument('--resume', action='store_true')
    ap.add_argument('--remeasure', action='store_true')
    ap.add_argument('--smoke', action='store_true', help='n=2^6,2^10 only; not formal data')
    ap.add_argument('--families', nargs='+', help='stress families to run (default: all)')
    a = ap.parse_args()
    out = a.output.resolve(); out.mkdir(parents=True, exist_ok=True)
    raw = out / 'raw.jsonl'; manifest = out / 'manifest.json'
    rows = [json.loads(l) for l in raw.read_text(encoding='utf-8').splitlines()] if raw.exists() else []
    if not a.resume and not a.remeasure:
        if rows:
            raise RuntimeError('existing raw data; use --resume or a new directory')
        sources = {}
        for pattern in ('src/**/*', 'tests/*.cpp', 'benchmarks/*.cpp', 'benchmarks/*.h',
                        'benchmarks/*.py', 'CMakeLists.txt'):
            for f in ROOT.glob(pattern):
                if f.is_file() and '__pycache__' not in f.parts:
                    sources[str(f.relative_to(ROOT)).replace('\\', '/')] = sha(f)
        config = dict(started=now(), stress=a.stress, smoke=a.smoke, families=a.families,
                      methods=METHODS, sigmas=SIGMAS,
                      lengths=STRESS_LENGTHS if a.stress else LENGTHS,
                      seeds=[191200] if a.stress else SEEDS, samples=SAMPLES, repeats=REPEATS,
                      core=CORE, budget_factor=BUDGET, spread_flag=SPREAD,
                      idle_gate=dict(busy_pct=IDLE_BUSY_PCT, max_wait_s=IDLE_MAX_WAIT_S),
                      platform=platform.platform(), logical_cpus=os.cpu_count(),
                      binary_sha256=sha(BINARY), source_sha256=sources,
                      compiler=subprocess.check_output(['clang++', '--version'], text=True).splitlines()[0],
                      flags='CMake Release (-O3 -DNDEBUG), C++17, libsais v2.8.5, no SIMD intrinsics',
                      git_head=subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=ROOT, text=True).strip(),
                      timing='total: median of 3 uninstrumented repeats (all kept); timers: 3 separate '
                             'rounds, phase timers only; counters: 1 separate round; core: 3 separate '
                             'rounds with null crossing reporter',
                      exclusion_policy='none; spread>1.25 groups are re-measured as a whole group and '
                                       'both rounds kept')
        manifest.write_text(json.dumps(config, indent=2, ensure_ascii=False), encoding='utf-8')
        with zipfile.ZipFile(out / 'source_snapshot.zip', 'w', zipfile.ZIP_DEFLATED) as z:
            for name in sources:
                z.write(ROOT / name, name)
    else:
        config = json.loads(manifest.read_text(encoding='utf-8'))
        if config['binary_sha256'] != sha(BINARY):
            raise RuntimeError('binary changed since the manifest was frozen')

    todo = list(groups(config['stress'], config.get('families')))
    if config.get('smoke'):
        todo = [c for c in todo if c['n'] <= 1 << 10][:6]
    if a.remeasure:
        by = {}
        for r in rows:
            by.setdefault(gkey(r), []).append(r)
        latest = {}
        for k, rs in by.items():
            last = max(r['round'] for r in rs)
            latest[k] = [r for r in rs if r['round'] == last]
        todo = [c for c in todo if gkey(c) in latest and flagged(latest[gkey(c)])]
        print('re-measuring', len(todo), 'groups', flush=True)
    done = {(gkey(r), r['method'], r['round']) for r in rows}
    for gi, c in enumerate(todo):
        k = gkey(c)
        round_id = (max([r['round'] for r in rows if gkey(r) == k], default=-1) + 1) if a.remeasure else 0
        shift = gi % len(METHODS)
        order = METHODS[shift:] + METHODS[:shift]
        block = [r for r in rows if gkey(r) == k and r['round'] == round_id]
        busy, waited = -1.0, 0.0
        if len(block) < len(METHODS) and not config.get('smoke'):
            busy, waited = wait_idle()
        for m in order:
            if (k, m, round_id) in done:
                continue
            row = run_one(c, m, round_id, len(rows))
            row.update(pre_group_busy_pct=busy, pre_group_wait_s=waited)
            block.append(row); check_pairs(block)
            with raw.open('a', encoding='utf-8') as f:
                f.write(json.dumps(row, ensure_ascii=False) + '\n')
            rows.append(row); done.add((k, m, round_id))
            print(f"{len(rows)} r{round_id} {c['family']} s={c['sigma']} n={c['n']} seed={c['seed']} {m:6} "
                  f"total={row['total_ns']/1e6/c['samples']:.3f}ms/parent spread={row['total_spread']:.2f} "
                  f"cpu={row['system_cpu_busy_pct']:.1f}%", flush=True)
    flat = [{k: v for k, v in r.items() if not isinstance(v, (list, dict))} for r in rows] or [{}]
    with (out / 'raw.csv').open('w', newline='', encoding='utf-8-sig') as f:
        w = csv.DictWriter(f, fieldnames=list(flat[0])); w.writeheader(); w.writerows(flat)
    config.setdefault('runs', []).append(dict(finished=now(), rows=len(rows), remeasure=a.remeasure))
    manifest.write_text(json.dumps(config, indent=2, ensure_ascii=False), encoding='utf-8')
    print('COMPLETE', len(rows), flush=True)


if __name__ == '__main__':
    main()
