"""Frozen, sequential, paired crossing comparison. No discarded timing rows."""
import argparse, csv, ctypes, datetime, hashlib, json, os, platform
from pathlib import Path
import subprocess, time, zipfile

ROOT=Path(__file__).resolve().parents[1]
METHODS=['00','11','sieve4']
SIGMAS=[2,3,4,8,16,26,52]
LENGTHS=[1<<e for e in [10,14,18,21,24]]
SEEDS=[171100,171101,171102]

class FileTime(ctypes.Structure):
    _fields_=[('low',ctypes.c_uint32),('high',ctypes.c_uint32)]
def cpu_times():
    values=[FileTime() for _ in range(3)]
    if not ctypes.windll.kernel32.GetSystemTimes(*(ctypes.byref(v) for v in values)):
        return None
    idle,kernel,user=[v.low+(v.high<<32) for v in values]
    return idle,kernel+user
def now():
    return datetime.datetime.now(datetime.timezone(datetime.timedelta(hours=8))).isoformat()
def sha(p): return hashlib.sha256(p.read_bytes()).hexdigest()
def cases(stress=False):
    if not stress:
        for n in LENGTHS:
            for sigma in SIGMAS:
                for seed_index,seed in enumerate(SEEDS):
                    yield dict(n=n,sigma=sigma,seed=seed,family='uniform',
                               samples=64 if n<=1024 else 8 if n<=16384 else 1,
                               detailed=int(seed_index==0))
    else:
        for n in [1<<18,1<<21]:
            for family,sigma in [('almost_unary',2),('fibonacci',2),('near_periodic',2),
                                  ('near_periodic',8),('near_periodic',52)]:
                yield dict(n=n,sigma=sigma,seed=171200,family=family,samples=1,detailed=1)
def flatten(r):
    return {k:v for k,v in r.items() if not isinstance(v,(list,dict))}
def main():
    p=argparse.ArgumentParser(); p.add_argument('--output',type=Path,required=True)
    p.add_argument('--stress',action='store_true'); p.add_argument('--resume',action='store_true')
    a=p.parse_args(); out=a.output.resolve(); out.mkdir(parents=True,exist_ok=True)
    binary=ROOT/'build-cmake/crossing_certificate.exe'
    manifest=out/'manifest.json'; sources={}
    for pattern in ['src/**/*','tests/*.cpp','benchmarks/*','CMakeLists.txt']:
        for f in ROOT.glob(pattern):
            if f.is_file() and '__pycache__' not in f.parts: sources[str(f.relative_to(ROOT))]=sha(f)
    if not a.resume:
        if (out/'raw.jsonl').exists(): raise RuntimeError('existing raw data; use a new output')
        config=dict(started=now(),protocol='7 sigma x 5 n x 3 seeds; 3 total + 3 coarse repeats',
                    methods=METHODS,sigmas=SIGMAS,lengths=LENGTHS,seeds=SEEDS,stress=a.stress,
                    core=2,budget_factor=8,repeats=3,primary_method='sieve4',
                    pilot_note='4/8-byte exploratory trials excluded; 4-byte primary frozen before main sweep',
                    platform=platform.platform(),logical_cpus=os.cpu_count(),
                    binary_sha256=sha(binary),source_sha256=sources,
                    compiler=subprocess.check_output(['clang++','--version'],text=True).splitlines()[0],
                    flags='-O3 -DNDEBUG -std=c++17; libsais v2.8.5; no new SIMD/hash matching',
                    timing='total=median uninstrumented run; coarse=arithmetic mean of three separate runs; detailed=one separate first-seed run',
                    exclusion_policy='none; preserve every row and flag spread >1.25, no rerun selection')
        manifest.write_text(json.dumps(config,indent=2,ensure_ascii=False),encoding='utf-8')
        with zipfile.ZipFile(out/'source_snapshot.zip','w',zipfile.ZIP_DEFLATED) as z:
            for name in sources: z.write(ROOT/name,name)
    else:
        config=json.loads(manifest.read_text(encoding='utf-8'))
        if config['binary_sha256']!=sha(binary): raise RuntimeError('binary changed')
    rows=[]
    if (out/'raw.jsonl').exists():
        rows=[json.loads(line) for line in (out/'raw.jsonl').read_text(encoding='utf-8').splitlines()]
    def key(r): return tuple(r[k] for k in ['family','sigma','n','seed','method'])
    done={key(r) for r in rows}; groups=list(cases(a.stress)); total=len(groups)*len(METHODS)
    for group_index,c in enumerate(groups):
        methods=METHODS[group_index%3:]+METHODS[:group_index%3]
        block=[r for r in rows if all(r[k]==c[k] for k in ['family','sigma','n','seed'])]
        for m in methods:
            args={**c,'method':m}
            if key(args) in done: continue
            cmd=[str(binary),str(c['n']),str(c['sigma']),str(c['samples']),'3',str(c['seed']),
                 '2',m,c['family'],str(c['detailed']),'8']
            before=cpu_times(); start=time.monotonic(); stamp=now()
            proc=subprocess.run(cmd,cwd=ROOT,capture_output=True,text=True)
            if proc.returncode:
                (out/'failure.txt').write_text(str(cmd)+'\n'+proc.stdout+'\n'+proc.stderr,encoding='utf-8')
                raise RuntimeError('benchmark failed: '+proc.stderr)
            row=json.loads(proc.stdout); after=cpu_times()
            row.update(started=stamp,wall_seconds=time.monotonic()-start,execution_index=len(rows))
            row['system_cpu_busy_pct']=100*(1-(after[0]-before[0])/(after[1]-before[1])) if before and after and after[1]>before[1] else -1
            row['total_repeat_spread']=row['max_repeat_ns']/row['min_repeat_ns']
            crosses=[r['crossing_ns'] for r in row['coarse_rounds']]
            row['crossing_repeat_spread']=max(crosses)/max(1,min(crosses))
            for other in block:
                for field in ['outputs','checksum','input_hash','count_cross_stored','count_prop_stored',
                              'count_boundaries','count_window_characters','count_factors']:
                    if row[field]!=other[field]: raise RuntimeError('paired mismatch '+field)
            exclusive=['reset','doubled','coverage_init','sa','post_sa','buckets_init','crossing','propagation','finish','release']
            for r in row['coarse_rounds']:
                residual=r['backend_ns']-sum(r[k+'_ns'] for k in exclusive)
                if residual<0: raise RuntimeError('overlapping phase accounting')
                r['backend_residual_ns']=residual
            with (out/'raw.jsonl').open('a',encoding='utf-8') as f: f.write(json.dumps(row,ensure_ascii=False)+'\n')
            rows.append(row); block.append(row); done.add(key(row))
            print(f"{len(rows)}/{total} {c['family']} sigma={c['sigma']} n={c['n']} seed={c['seed']} {m} total={row['total_ns']/1e9:.4f}s crossing={row['coarse_crossing_ns']/1e9:.4f}s cpu={row['system_cpu_busy_pct']:.1f}%",flush=True)
    with (out/'raw.csv').open('w',newline='',encoding='utf-8-sig') as f:
        writer=csv.DictWriter(f,fieldnames=list(flatten(rows[0]))); writer.writeheader()
        writer.writerows(flatten(r) for r in rows)
    config.update(completed=now(),rows=len(rows),paired_checks_passed=True)
    manifest.write_text(json.dumps(config,indent=2,ensure_ascii=False),encoding='utf-8')
    print('COMPLETE',len(rows),flush=True)
if __name__=='__main__': main()
