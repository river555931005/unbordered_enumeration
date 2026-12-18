"""Rebuild, verify first, then measure CR local and all seven controls on one Linux CPU."""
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

fields = ('n sigma seed policy parents start_hash changed t k cuts fresh full fallback '
          'patches outputs count_hash scan_hash elapsed_ns generation_ns first_ns rebuild_ns patch_ns').split()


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
    here = root/'benchmarks/cr_delta'
    exe = folder/'delta'
    compiler = os.environ.get('CXX','g++')
    flags = ['-O3', '-std=c++17', '-DNDEBUG', '-Wall', '-Wextra']
    inputs = [here/'benchmark.cpp', here/'run.py', src/'run_structure/cr_local_delta.h',
              src/'run_structure/circular_runs.h', src/'third_party/ellert_fischer/runs.hpp']
    with (folder/'checks.txt').open('w') as log:
        subprocess.run([compiler, *flags, '-I', str(src), str(inputs[0]), '-o', str(exe)],
                       check=True, stdout=log, stderr=subprocess.STDOUT)
        subprocess.run([str(exe),'--test'], check=True, stdout=log, stderr=subprocess.STDOUT,timeout=300)
    check('PASS 8 policies' in (folder/'checks.txt').read_text(), 'verification failed')
    seeds = list(range(291031,291039))
    sigmas = [2,3,4,8,16,26]
    lengths = list(range(8,19))
    rounds = 5
    if cfg.smoke:
        sigmas, lengths, rounds = [2,8], [10,12], 1
    rng = random.Random(903211)
    jobs = []
    offsets = {}
    for experiment, powers, reps in [('stream',lengths,rounds),('short',[10,14,18] if not cfg.smoke else [10],rounds),
                                    ('profile',lengths,1)]:
        for rep in range(reps):
            group = []
            for k in powers:
                n = 1 << k
                parents = 6 if experiment=='short' else max(128,(n+8*k-1)//(8*k))
                for sigma in sigmas:
                    shift = offsets.setdefault((experiment,n,sigma),rng.randrange(8))
                    for idx, seed in enumerate(seeds):
                        group.append((experiment,rep+1,n,sigma,seed,parents,(shift+idx+rep)%8))
            rng.shuffle(group)
            jobs.extend(group)
    meta = dict(started=stamp(),cpu=core,arch=platform.machine(),compiler=subprocess.check_output(
        [compiler,'--version'],text=True).splitlines()[0],flags=flags,build=digest(exe),
        hashes={p.relative_to(root).as_posix():digest(p) for p in inputs},seeds=seeds,sigmas=sigmas,
        powers=lengths,rounds=rounds,smoke=cfg.smoke,expected=len(jobs)*8,
        counts="Per seed median elapsed over independent launches, sum / sum actual outputs",
        order="Shuffle (n,sigma,seed) in each pass; rotate eight positions balanced per cell",
        policy="bits 4 log parameters, 2 EF patch, 1 incremental count and in-place indicator")
    def manifest():
        (folder/'manifest.json').write_text(json.dumps(meta,indent=2)+'\n')
    manifest()
    seen = {}
    written=0
    with (folder/'raw.csv').open('x',newline='') as f:
        writer=csv.DictWriter(f,fieldnames=['experiment','repeat','case','position']+fields)
        writer.writeheader()
        for case,(study,rep,n,s,seed,parents,shift) in enumerate(jobs,1):
            group=[]
            for pos in range(8):
                method=(pos+shift)%8
                args=[exe,method,n,s,seed,parents,int(study=='profile')]
                val=list(map(int,subprocess.check_output(list(map(str,args)),text=True,timeout=180).split(',')))
                check(len(val)==len(fields) and val[:5]==[n,s,seed,method,parents],args[1:])
                r=dict(zip(fields,val))
                check(r['full']+r['patches']==parents and r['fresh']+r['fallback']==r['full'] and
                      parents<=r['outputs']<=n*parents and r['elapsed_ns']>0, r)
                if study=='profile':
                    check(0<sum(val[-4:])<=r['elapsed_ns'],r)
                signature=tuple(val[:17])
                check(seen.setdefault((n,s,seed,parents,method),signature)==signature,'repeat mismatch')
                r.update(experiment=study,repeat=rep,case=case,position=pos)
                group.append(r)
            check(len({(r['start_hash'],r['changed'],r['outputs'],r['count_hash']) for r in group})==1,
                  ('output disagreement',case))
            check(len({r['scan_hash'] for r in group if not r['policy']%2})==1,('bitset mismatch',case))
            for kind in [0,1]:
                check(len({(r['full'],r['fresh'],r['fallback']) for r in group if r['policy']//4==kind})==1,
                      'different updates')
            writer.writerows(group)
            written+=8
            f.flush()
            if case%100==0:
                print(study,rep,written,'of',meta['expected'],stamp(),flush=True)
    check(written==meta['expected'],'incomplete')
    meta.update(completed=stamp(),rows=written,raw_sha256=digest(folder/'raw.csv'))
    manifest()


if __name__=='__main__':
    main()
