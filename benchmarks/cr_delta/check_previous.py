"""Optional cross-check against the pre-existing seed-v2 implicit binary (not timed)."""
import argparse
import csv
import subprocess
from pathlib import Path
a=argparse.ArgumentParser(description=__doc__)
a.add_argument("previous",type=Path)
a.add_argument("current",type=Path)
a.add_argument("file",type=Path)
args=a.parse_args()
def run(*argv):
    return list(map(int,subprocess.check_output(list(map(str,argv)),text=True,timeout=90).split(',')))
rows=[]
for n in [256,1024,4096,16384,65536,262144]:
    for sigma in [2,3,4,8,16,26]:
        for seed in [291031,291032]:
            count=128
            old=run(args.previous.resolve(),'cr_local',n,sigma,seed,count,3,1)
            new=run(args.current.resolve(),0,n,sigma,seed,count,0)
            assert [old[i] for i in (1,2,3,4,20,21)]==[new[i] for i in (4,14,16,6,11,13)],(n,sigma,seed)
            rows.append([n,sigma,seed,count,old[2],old[3],old[4],old[20],old[21]])
with args.file.open('w',newline='') as f:
    w=csv.writer(f)
    w.writerow(['n','sigma','seed','parents','outputs','mask_digest','changed','full','patches'])
    w.writerows(rows)
print('Original binary matches reconstructed baseline:',len(rows),'streams,',sum(r[3] for r in rows),'representatives')
