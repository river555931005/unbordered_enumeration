"""Aggregate whole-seed timings; separate paired batches, long batches and diagnostic passes."""
import argparse
import hashlib
import json
import os
from pathlib import Path
os.environ['OPENBLAS_NUM_THREADS']='1'
import numpy as np
import pandas as pd

arg=argparse.ArgumentParser(description=__doc__)
arg.add_argument("results",type=Path)
os.chdir(arg.parse_args().results)
m=json.loads(Path('manifest.json').read_text())
assert not m['smoke'] and m['completed'] and 'PASS 4 variants' in Path('checks.txt').read_text()
assert hashlib.sha256(Path('raw.csv').read_bytes()).hexdigest()==m['raw_sha256']
r=pd.read_csv('raw.csv',dtype={'start_hash':'string','count_hash':'string'})
assert len(r)==m['rows']==m['expected']==15360
assert set(r.seed)==set(m['seeds']) and set(r.sigma)==set(m['sigmas'])
case=['experiment','sigma','n','policy']
key=case+['seed']
stable=['start_hash','count_hash','first_count','parents','changed','t','k','outputs','patches','full','fallback','fresh']
assert r.groupby('case')[stable].nunique().eq(1).all().all()
assert r.groupby(key)[stable].nunique().eq(1).all().all()
assert r.groupby(['sigma','n','seed'])[['start_hash','first_count']].nunique().eq(1).all().all()
assert (r.patches+r.full==r.parents).all() and (r.fresh+r.fallback==r.full).all()
for tag,methods,powers,reps in [('paired',[5,7,8,9],range(8,19),5),('long',[8,9],range(12,19),3)]:
    a=r[r.experiment==tag]
    assert set(a.policy)==set(methods) and set(a.n)=={2**k for k in powers}
    assert a.groupby('case').policy.nunique().eq(len(methods)).all()
    assert a.groupby(key).repeat.nunique().eq(reps+1).all()
    assert a.groupby(case).seed.nunique().eq(8).all()
    assert (a.parents==(a.n if tag=='long' else np.maximum(256,a.n//64))).all()
    assert set(a.repeat)==set(range(reps+1))

def save(df,name):
    df.to_csv(name+'.csv',index=False,float_format='%.12g',lineterminator='\n')

s=r[r.repeat>0].groupby(key)
seed=s[stable].first().join(s[['elapsed_ns','warm_ns']].median()).reset_index()
seed['warm_outputs']=seed.outputs-seed.first_count
seed['ns']=seed.elapsed_ns/seed.outputs
seed['warm']=seed.warm_ns/seed.warm_outputs
save(seed,'seeds')
w=np.random.default_rng(170612).multinomial(8,np.full(8,1/8),size=10000)
def interval(x):
    return np.quantile(x,[.025,.975])
tables=[]
samples={}
for label,z in seed.groupby(case):
    z=z.sort_values('seed')
    tag,sigma,n,i=label
    row=dict(zip(case,label))
    row.update(batch=int(z.parents.iloc[0]),seeds=len(z))
    for col in ['outputs','warm_outputs','parents','full','patches','elapsed_ns','warm_ns','fallback']:
        row[col]=z[col].sum()
    for field,num,den in [('ns',z.elapsed_ns,z.outputs),('warm',z.warm_ns,z.warm_outputs),
                          ('warm_parent',z.warm_ns,z.parents-1)]:
        v=(w@num.to_numpy())/(w@den.to_numpy())
        samples[label+(field,)]=v
        row[field]=num.sum()/den.sum()
        row[field+'_lo'],row[field+'_hi']=interval(v)
    row['scaled']=n*row['ns']
    row['warm_scaled']=n*row['warm']
    row['initial_share']=1-row['warm_ns']/row['elapsed_ns']
    row['density']=row['outputs']/row['parents']/n
    tables.append(row)
t=pd.DataFrame(tables)
save(t,'summary')
slopes=[]
for (tag,sigma,i),a in t[t.n>=16384].groupby(['experiment','sigma','policy']):
    a=a.sort_values('n')
    assert len(a)==5
    x=np.log2(a.n.to_numpy())
    v=(x-x.mean())/((x-x.mean())**2).sum()
    for field in ['ns','warm','warm_parent']:
        q=a[field].to_numpy()
        draws=np.column_stack([samples[tag,sigma,n,i,field] for n in a.n])
        lo,hi=interval(np.log2(draws)@v)
        slopes.append(dict(experiment=tag,sigma=sigma,policy=i,metric=field,
            first=q[0],last=q[-1],ratio=q[0]/q[-1],slope=np.log2(q)@v,lo=lo,hi=hi,
            declines=int((np.diff(q)<0).sum())))
sl=pd.DataFrame(slopes)
save(sl,'slopes')
diff=[]
for (tag,sigma,n),a in t.groupby(['experiment','sigma','n']):
    for i in ([5,7,8] if tag=='paired' else [8]):
        for field in ['ns','warm']:
            q=a.set_index('policy')[field]
            x,y=[samples[tag,sigma,n,j,field] for j in [i,9]]
            lo,hi=interval(x-y)
            diff.append(dict(experiment=tag,sigma=sigma,n=n,baseline=i,metric=field,saved=q[i]-q[9],
                lo=lo,hi=hi,speedup=q[i]/q[9]))
save(pd.DataFrame(diff),'comparisons')
# A disjoint instrumented run, not part of any median.
p=r[r.repeat==0].copy()
stages=['generation','first','plain','rebuild','head','navigate','certify','head_ef','root_ef','parent','leaf','interval']
p['residual_ns']=p.elapsed_ns-p[[c+'_ns' for c in stages]].sum(axis=1)
stages+=['residual']
assert p.residual_ns.ge(0).all()
h=p[p.policy>=8]
assert (h.head_ef+h.root_ef+h.parent+h.leaf==h.patches).all()
assert (h.cuts==(h.head_ef+h.root_ef)*(3*h.t+4*h.k-1)+3*h.width-h.parent-h.leaf+h.head_cuts).all()
counts=['parents','outputs','elapsed_ns','full','fallback','patches','head_groups','head_failed',
        'checks','failed','head_ef','root_ef','parent','leaf','cuts','width','intervals','head_cuts','nonzero']
ph=p.groupby(case)[counts+[c+'_ns' for c in stages]].sum().reset_index()
for c in ['parent','leaf','root_ef','head_ef']:
    ph[c+'_count']=ph[c]
for c in stages+['elapsed']:
    ph[c]=ph[c+'_ns']/ph.outputs
ph['ef_share']=(ph.head_ef_ns+ph.root_ef_ns)/ph.elapsed_ns
ph['mean_cuts']=ph.cuts/ph.patches
ph['leaf_share']=ph.leaf_ns/ph.elapsed_ns
ph['leaf_fraction']=ph.leaf_count/ph.patches
ph['patch_fraction']=ph.patches/ph.parents
save(ph,'phases')
print('Validated',len(r),'rows;',r['case'].nunique(),'groups.')
print(sl.query('policy==9 and metric=="ns"').round(5).to_string(index=False))


# Diagnose actual fallback events and changes of direction, keeping all observations.
assert p.query('policy!=9').intervals.eq(0).all()
assert p.query('policy==9').head_ef.eq(0).all()
diag=[]
for (tag,sigma,i),a in t[t.policy>=8].groupby(['experiment','sigma','policy']):
    a=a.sort_values('n')
    v=a.ns.to_numpy()
    for j,row in enumerate(a.itertuples()):
        diag.append(dict(experiment=tag,sigma=sigma,policy=i,n=row.n,ns=row.ns,
            factor=v[j]/v[j-1] if j else np.nan,
            rise=int(j>0 and v[j]>v[j-1]),
            peak=int(0<j<len(a)-1 and v[j-1]<v[j]>v[j+1]),
            warm_factor=row.warm/a.warm.iloc[j-1] if j else np.nan))
diag=pd.DataFrame(diag).merge(ph[case+['head_ef_count','root_ef_count','head_failed','ef_share',
    'intervals','head_cuts','mean_cuts','nonzero','patches']],on=case,validate='one_to_one')
save(diag,'diagnostics')
if Path('head_probe.csv').exists():
    pr=pd.read_csv('head_probe.csv')
    old=ph.query("experiment=='long' and policy==8").sort_values(['sigma','n'])
    assert len(pr)==len(old)==42
    assert np.array_equal(pr.original_eight_fail,old.head_failed)
    assert (pr.extra_active<=pr.short_run+pr.repeat_run).all()
# Separate, intentionally selected nonempty candidate lists, excluded from primary plots.
if Path('active/raw.csv').exists():
    act=pd.read_csv('active/raw.csv',dtype={'start_hash':'string','count_hash':'string'})
    meta=json.loads(Path('active/manifest.json').read_text())
    assert hashlib.sha256(Path('active/raw.csv').read_bytes()).hexdigest()==meta['raw_sha256']
    assert len(act)==meta['rows']==144 and act.groupby('case').size().eq(2).all()
    assert act.groupby(['sigma','n','seed'])[stable].nunique().eq(1).all().all()
    assert act.groupby(key).repeat.nunique().eq(4).all()
    v=act[act.repeat>0].groupby(key)
    agg=v[['outputs','first_count']].first().join(v[['elapsed_ns','warm_ns']].median()).reset_index()
    tmp=agg.groupby(case)[['outputs','first_count','elapsed_ns','warm_ns']].sum().reset_index()
    tmp['ns']=tmp.elapsed_ns/tmp.outputs
    tmp['warm']=tmp.warm_ns/(tmp.outputs-tmp.first_count)
    ap=act[act.repeat==0]
    assert ap.query('policy==9').intervals.gt(0).all()
    tmp=tmp.merge(ap.groupby(case)[['intervals','head_cuts','nonzero','head_ef','root_ef','interval_ns','head_ef_ns']].sum().reset_index(),on=case)
    tmp['head_interval_time']=tmp.interval_ns/tmp.outputs
    tmp['head_ef_time']=tmp.head_ef_ns/tmp.outputs
    save(tmp,'active/summary')
