"""Paired crossover-free CR patch measurements, one isolated CPU, no external dependencies."""
import argparse
import csv
import hashlib
import json
import os
from pathlib import Path
import platform
import random
import subprocess
import time

fields = ('n sigma seed policy parents start_hash changed t k fresh full fallback patches '
          'outputs count_hash first_count warm_ns elapsed_ns generation_ns first_ns plain_ns rebuild_ns head_ns '
          'navigate_ns certify_ns head_ef_ns root_ef_ns parent_ns leaf_ns interval_ns '
          'head_groups head_failed checks failed head_ef root_ef parent leaf cuts width intervals head_cuts nonzero').split()
def digest(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()


def stamp():
    return time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime())


def check(ok, msg):
    if not ok:
        raise RuntimeError(str(msg))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    parser.add_argument("--root", default=Path(__file__).resolve().parents[2], type=Path)
    parser.add_argument("--smoke", action="store_true")
    cfg = parser.parse_args()
    folder = cfg.out.resolve()
    folder.mkdir(exist_ok=False, parents=True)
    core = min(os.sched_getaffinity(0))
    os.sched_setaffinity(0, {core})
    root = cfg.root.resolve()
    src = root/'src'
    here = root/'benchmarks/cr_intervals'
    exe = folder/'delta'
    compiler = os.environ.get('CXX','g++')
    flags = ['-O3', '-std=c++17', '-DNDEBUG', '-Wall', '-Wextra']
    inputs = [here/'benchmark.cpp', here/'active.py',here/'active_inputs.csv', src/'run_structure/cr_local_delta.h',
              src/'run_structure/cr_hierarchy.h', src/'run_structure/cr_head_intervals.h',
              src/'run_structure/circular_runs.h', src/'third_party/ellert_fischer/runs.hpp']
    with (folder/'checks.txt').open('w') as log:
        subprocess.run([compiler, *flags, '-I', str(src), str(inputs[0]), '-o', str(exe)],
                       check=True, stdout=log, stderr=subprocess.STDOUT)
        subprocess.run([str(exe),'--test'], check=True, stdout=log, stderr=subprocess.STDOUT,timeout=300)
    check('PASS 4 variants' in (folder/'checks.txt').read_text(), 'verification failed')
    # All 8192 starts with a nonempty candidate list in the independent 1024-start probe.
    with (here/'active_inputs.csv').open() as inp:
        active=list(csv.DictReader(inp))
    check(len(active)==18 and all(int(r['n'])==8192 for r in active),'input list')
    seeds=sorted(set(int(r['seed']) for r in active))
    sigmas=sorted(set(int(r['sigma']) for r in active))
    lengths=[13]
    rounds=3
    jobs=[]
    rng=random.Random(701261)
    for rep in range(rounds+1):
        batch=[]
        for idx,r in enumerate(active):
            order=[8,9] if (rep+idx)%2 else [9,8]
            batch.append(('active',rep,8192,int(r['sigma']),int(r['seed']),8192,order))
        rng.shuffle(batch)
        jobs.extend(batch)
    meta=dict(started=stamp(),cpu=core,arch=platform.machine(),compiler=subprocess.check_output(
        [compiler,'--version'],text=True).splitlines()[0],flags=flags,build=digest(exe),
        hashes={p.relative_to(root).as_posix():digest(p) for p in inputs},seeds=seeds,sigmas=sigmas,
        powers=lengths,rounds=rounds,smoke=cfg.smoke,expected=sum(len(j[-1]) for j in jobs),
        counts="Per seed median total time, sum divided by actual outputs. Repeat zero is a separate profile.",
        order="Random group order within each pass; method rotation by seed, length, sigma and repeat",
        policy="5 logarithmic brute, 7 logarithmic EF, 8 hierarchical with EF fallback, 9 exact head intervals")
    def manifest():
        (folder/'manifest.json').write_text(json.dumps(meta,indent=2)+'\n')
    manifest()
    seen={}
    written=0
    with (folder/'raw.csv').open('x',newline='') as f:
        writer=csv.DictWriter(f,fieldnames=['experiment','repeat','case','position']+fields,lineterminator='\n')
        writer.writeheader()
        for case,(study,rep,n,s,seed,parents,order) in enumerate(jobs,1):
            group=[]
            for pos,method in enumerate(order):
                args=[exe,method,n,s,seed,parents,int(rep==0)]
                val=list(map(int,subprocess.check_output(list(map(str,args)),text=True,timeout=180).split(',')))
                check(len(val)==len(fields) and val[:5]==[n,s,seed,method,parents],args[1:])
                r=dict(zip(fields,val))
                check(r['full']+r['patches']==parents and r['fresh']+r['fallback']==r['full'] and
                      parents<=r['outputs']<=n*parents and 0<r['warm_ns']<r['elapsed_ns'],r)
                if rep==0:
                    if method==9:
                        check(r['intervals']>0, 'expected active head')
                    check(0<sum(val[18:30])<=r['elapsed_ns'],r)
                signature=tuple(val[:16])
                check(seen.setdefault((study,n,s,seed,method),signature)==signature,'repeat mismatch')
                r.update(experiment=study,repeat=rep,case=case,position=pos)
                group.append(r)
            check(len({(r['start_hash'],r['changed'],r['outputs'],r['count_hash'],r['full'],r['first_count'])
                      for r in group})==1,('output disagreement',case))
            writer.writerows(group)
            written+=len(group)
            f.flush()
            if case%100==0:
                print(study,rep,written,'of',meta['expected'],stamp(),flush=True)
    check(written==meta['expected'],'incomplete')
    meta.update(completed=stamp(),rows=written,raw_sha256=digest(folder/'raw.csv'))
    manifest()


if __name__=='__main__':
    main()
