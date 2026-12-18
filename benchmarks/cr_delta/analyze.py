"""Recompute seed medians and trend diagnostics from an archived run."""
import argparse
import hashlib
import json
import os
from pathlib import Path
os.environ['OPENBLAS_NUM_THREADS']='1'
import pandas as pd
import numpy as np

parser=argparse.ArgumentParser()
parser.add_argument('results',type=Path)
opt=parser.parse_args()
os.chdir(opt.results)
meta=json.loads(Path('manifest.json').read_text())
assert meta['completed'] and not meta['smoke']
payload=Path('raw.csv').read_bytes()
# The CSV writer uses CRLF. Git stores CSV files with LF in this repository.
if b'\r' not in payload:
    payload=payload.replace(b'\n',b'\r\n')
assert hashlib.sha256(payload).hexdigest()==meta['raw_sha256']
assert 'PASS 8 policies' in Path('checks.txt').read_text()
raw=pd.read_csv('raw.csv',dtype={c:'string' for c in ('start_hash','count_hash','scan_hash')})
assert len(raw)==meta['rows']==meta['expected']
assert raw.groupby(['case']).size().eq(8).all()
assert raw.groupby(['case']).policy.nunique().eq(8).all()
assert raw.groupby('case')[['start_hash','changed','parents','outputs','count_hash']].nunique().eq(1).all().all()
assert raw[raw.policy%2==0].groupby('case').scan_hash.nunique().eq(1).all()
case=['n','sigma','seed','policy','parents']
stable=['start_hash','changed','t','k','cuts','fresh','full','fallback','patches','outputs','count_hash','scan_hash']
assert raw.groupby(case)[stable].nunique().eq(1).all().all()
assert raw.groupby(['experiment','n','sigma','policy','repeat','position']).size().eq(1).all()
assert (raw.elapsed_ns>0).all() and (raw.full==raw.fresh+raw.fallback).all()
assert (raw.full+raw.patches==raw.parents).all()
assert (raw.outputs>0).all() and (raw.outputs<=raw.parents*raw.n).all()
assert set(raw.experiment)=={'stream','short','profile'}
assert set(raw.seed)==set(meta['seeds']) and set(raw.sigma)==set(meta['sigmas'])
for tag,expected in [('stream',meta['powers']),('short',[10,14,18]),('profile',meta['powers'])]:
    tmp=raw[raw.experiment==tag]
    assert set(tmp.n)=={1<<v for v in expected}
    assert len(tmp)==len(expected)*len(meta['sigmas'])*8*len(meta['seeds'])*(1 if tag=='profile' else meta['rounds'])
    for r in tmp[['n','sigma','policy','parents','t','k','cuts']].drop_duplicates().itertuples():
        power=int(r.n).bit_length()-1
        assert r.parents==(6 if tag=='short' else max(128,(r.n+8*power-1)//(8*power)))
        if r.policy>=4:
            for e,q in ((2,r.t),(3,r.k)):
                assert int(r.sigma)**(q-1)<int(r.n)**e<=int(r.sigma)**q
        else:
            assert (r.t,r.k)==(8,32)
        assert r.cuts==3*r.t+4*r.k-1
print('Checked',len(raw),'rows,',raw['case'].nunique(),'matched groups')
measured=raw[raw.experiment!='profile']
g=measured.groupby(['experiment']+case)
assert g.repeat.nunique().eq(5).all() and g.size().eq(5).all()
seed=g[stable].first().join(g.elapsed_ns.agg(['min','median','max'])).reset_index()
seed['ns_per_output']=seed['median']/seed.outputs
seed['max_to_median']=seed['max']/seed['median']
seed.to_csv('seeds.csv',index=False)
names=['original','fixed_brute_delta','fixed_ef_scan','fixed_ef_delta','log_brute_scan',
       'log_brute_delta','log_ef_scan','log_ef_delta']
rng=np.random.default_rng(20261216)
W=rng.multinomial(8,np.full(8,1/8),size=10000).astype(float)
def interval(z):
    return np.quantile(z,[.025,.975],axis=0)
tables=[]
deltas=[]
boot={}
for (tag,s,n),q in seed.groupby(['experiment','sigma','n']):
    times=q.pivot(index='seed',columns='policy',values='median')
    denom=q.pivot(index='seed',columns='policy',values='outputs')
    assert times.shape==(8,8) and (denom.nunique(axis=1)==1).all()
    rates=times.sum()/denom.sum()
    draws=(W@times.values)/(W@denom.values)
    boot[tag,s,n]=draws
    lower,upper=interval(draws)
    for i,a in q.groupby('policy'):
        bits=3*a.t.iat[0]+4*a.k.iat[0]-1
        tables.append(dict(experiment=tag,sigma=s,n=n,policy=i,name=names[i],parents_per_seed=a.parents.iat[0],
             seeds=len(a),t=a.t.iat[0],k=a.k.iat[0],cuts=bits,outputs=a.outputs.sum(),ns_per_output=rates[i],
             elapsed_ns=int(times[i].sum()),lo95=lower[i],hi95=upper[i],full=a.full.sum(),fresh=a.fresh.sum(),
             fallback=a.fallback.sum(),patches=a.patches.sum(),ns_per_parent=times[i].sum()/a.parents.sum(),
             output_density=denom[i].sum()/(a.parents.sum()*n),speed_vs_original=rates[0]/rates[i],
             n_scaled=rates[i]*n/(np.log(n)/np.log(s))))
    for i,j in [(0,1),(0,2),(0,4),(0,5),(0,7),(1,3),(1,5),(3,7),(4,5),(4,6),(5,7),(6,7),(2,3),(2,6)]:
        lo,hi=interval(draws[:,i]-draws[:,j])
        deltas.append(dict(experiment=tag,sigma=s,n=n,baseline=names[i],method=names[j],
           saved_ns=rates[i]-rates[j],lo95=lo,hi95=hi,speedup=rates[i]/rates[j],win_seeds=int((times[i]>times[j]).sum())))
t=pd.DataFrame(tables)
t.to_csv('summary.csv',index=False,float_format='%.10f')
pd.DataFrame(deltas).to_csv('comparisons.csv',index=False,float_format='%.10f')
# Preserve the primary metric while separating timing windows of extra profiled passes.
ph=raw[raw.experiment=='profile']
stagecols=['generation_ns','first_ns','rebuild_ns','patch_ns']
assert ((ph.elapsed_ns-ph[stagecols].sum(axis=1))>=0).all()
a=ph.groupby(['sigma','n','policy'])[stagecols+['parents','outputs','elapsed_ns','patches','full']].sum()
a['residual_ns']=a.elapsed_ns-a[stagecols].sum(axis=1)
for c in stagecols+['residual_ns','elapsed_ns']:
    a[c+'_per_output']=a[c]/a.outputs
a['ns_per_patch']=a.patch_ns/a.patches.replace(0,np.nan)
a['ns_per_full']=(a.first_ns+a.rebuild_ns)/a.full
a.reset_index().to_csv('phases.csv',index=False,float_format='%.10f')
# Fit only the last five lengths; report the slope on log2 n and a paired-seed interval.
slopes=[]
for (s,i),v in t[t.experiment=='stream'].groupby(['sigma','policy']):
    v=v.sort_values('n').tail(5)
    x=np.log2(v.n.to_numpy())
    h=(x-x.mean())/((x-x.mean())**2).sum()
    y=v.ns_per_output.to_numpy()
    draws=np.stack([boot['stream',s,n][:,i] for n in v.n],axis=1)
    lo,hi=interval(np.log2(draws)@h)
    slopes.append(dict(sigma=s,policy=i,name=names[i],n_min=v.n.min(),n_max=v.n.max(),
        start=y[0],last=y[-1],slope=np.log2(y)@h,lo95=lo,hi95=hi,drop_factor=y[0]/y[-1],
        decreases=int((np.diff(y)<0).sum())))
sl=pd.DataFrame(slopes)
sl.to_csv('slopes.csv',index=False,float_format='%.9f')
print(sl[sl.policy.isin([0,5,7])].round(4).to_string(index=False))
print('Number of new full rebuilds besides the first')
print(t.query("experiment=='stream' and policy in (0,5,7)").groupby(['policy','sigma'])[['full','fallback','patches']].sum())
