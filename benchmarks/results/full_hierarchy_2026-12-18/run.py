from pathlib import Path
import os,subprocess,sys,random,time,hashlib,json,platform
stamp=lambda:time.strftime('%Y-%m-%dT%H:%M:%SZ',time.gmtime())
here=Path(__file__).resolve().parent
os.chdir(here)
core=min(os.sched_getaffinity(0))
os.sched_setaffinity(0,{core})
root=here.parents[2]
old=root.parent/'single-host'
cxx=os.environ.get('CXX','g++')
src='string_utils/KMP_LP.cpp string_utils/KMP_unbordered.cpp string_utils/nielsen_unbordered.cpp string_utils/suffix_tree.cpp run_structure/repetition.cpp string_utils/sa_construction.cpp enumeration.cc'.split()
cmd=[cxx,'-std=c++17','-pthread','-O3','-DNDEBUG','-I'+str(root/'src'),'-I'+str(old/'src'),'-I'+str(old/'libsais/include'),'bench.cpp']+[str(old/'src'/k) for k in src]+[str(old/'bin/libsais.o'),'-o','full']
meta=dict(start=stamp(),core=core,arch=platform.machine(),compiler=subprocess.check_output([cxx,'--version'],text=True).splitlines()[0],flags=cmd[1:5],machine=platform.release())
print('building',meta,flush=True)
subprocess.run(cmd,check=True)
subprocess.run([cxx,'-std=c++17','-O2','-D_GLIBCXX_ASSERTIONS',*cmd[5:8],'check.cpp','-o','verify'],check=True)
subprocess.run(['./verify'],check=True)
limits={2:24,3:17,4:12,5:10,6:9,8:8,10:7,16:6,26:5}
work=sorted([(s,n,5) for s,last in limits.items() for n in range(2,last+1)],key=lambda a:a[0]**a[1])
Path('cases.txt').write_text(''.join('%d %d %d\n'%case for case in work))
meta['timing_start']=stamp()
print('starting',meta['timing_start'],len(work),flush=True)
with open('raw.csv','xb') as out,open('cases.txt','rb') as inp:
    subprocess.run(['./full'],stdin=inp,stdout=out,check=True)
meta['completed']=stamp()
meta['rows']=len(Path('raw.csv').read_bytes().splitlines())-1
assert meta['rows']==sum(case[2]*5 for case in work)
meta['sha256']={p:hashlib.sha256(Path(p).read_bytes()).hexdigest() for p in ['raw.csv','cases.txt','bench.cpp','run.py','full','check.cpp','phases.csv','levels.csv','../../../src/run_structure/cr_full_hierarchy.h']}
Path('manifest.json').write_text(json.dumps(meta,indent=2))
print('complete',stamp())



