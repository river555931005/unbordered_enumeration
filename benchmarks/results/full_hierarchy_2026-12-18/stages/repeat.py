from pathlib import Path
import os,sys,subprocess,json,hashlib,time
os.chdir(Path(__file__).resolve().parent)
base=Path('..')
for _ in range(240):
    if (base/'manifest.json').exists(): break
    time.sleep(15)
primary=json.loads((base/'manifest.json').read_bytes())
sha=lambda f:hashlib.sha256(Path(f).read_bytes()).hexdigest()
for name in ['run.py','bench.cpp','cases.txt','raw.csv','phases.csv']:
    assert sha(base/name)==primary['sha256'][name]
os.sched_setaffinity(0,{primary['core']})
stamp=lambda:time.strftime('%Y-%m-%dT%H:%M:%SZ',time.gmtime())
meta={'start':stamp(),'arch':primary['arch'],'core':primary['core']}
Path('core.hpp').write_bytes((base/'bench.cpp').read_bytes().split(b'int main() try {')[0])
root=Path.cwd().parents[3]
old=root.parent/'single-host'
src='string_utils/KMP_LP.cpp string_utils/KMP_unbordered.cpp string_utils/nielsen_unbordered.cpp string_utils/suffix_tree.cpp run_structure/repetition.cpp string_utils/sa_construction.cpp enumeration.cc'.split()
cmd=[os.environ['CXX'],'-std=c++17','-pthread','-O3','-DNDEBUG','-I'+str(root/'src'),'-I'+str(old/'src'),'-I'+str(old/'libsais/include'),'repeat.cpp']+[str(old/'src'/k) for k in src]+[str(old/'bin/libsais.o'),'-o','repeat']
print('building stage replicates',stamp())
subprocess.run(cmd,check=True)
with open(base/'cases.txt','rb') as inp: subprocess.run(['./repeat'],stdin=inp,check=True)
meta['completed']=stamp()
meta['rows']=len(Path('repeats.csv').read_bytes().splitlines())-1
assert meta['rows']==890
meta['sha256']={p:sha(p) for p in ['repeats.csv','repeat.cpp','repeat.py','../bench.cpp','../cases.txt']}
Path('manifest.json').write_text(json.dumps(meta,indent=2))
print('complete',stamp())
