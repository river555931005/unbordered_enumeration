"""Draw the measured seed aggregates. Values are always on real numeric axes."""
import argparse
from pathlib import Path
import os
import warnings

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib import font_manager as fm
from matplotlib.lines import Line2D
from matplotlib.ticker import NullLocator
import numpy as np
import pandas as pd

ap=argparse.ArgumentParser(description=__doc__)
ap.add_argument('results',type=Path)
os.chdir(ap.parse_args().results)
out=Path('figures')
out.mkdir(exist_ok=True)
zh=next(x for x in ['Microsoft JhengHei','Noto Sans CJK TC','Noto Sans TC','PingFang TC','Microsoft YaHei']
        if x in {f.name for f in fm.fontManager.ttflist})
plt.rcParams.update({'font.family':['DejaVu Sans',zh],'axes.unicode_minus':False,'axes.spines.top':False,
    'axes.spines.right':False,'axes.spines.left':False,'axes.spines.bottom':False,'font.size':12,
    'axes.axisbelow':True,'path.simplify':False,'svg.fonttype':'path','svg.hashsalt':'intervals-20261217'})
warnings.filterwarnings('error',message='Glyph .* missing from font')
df=pd.read_csv('summary.csv')
phase=pd.read_csv('phases.csv')
data=df[df.experiment=='paired']
long=df[df.experiment=='long']
sl=pd.read_csv('slopes.csv')
sigmas=sorted(data.sigma.unique())
ink='#112A43';secondary='#465D72';grid='#DBE4EC';blue='#25568B';orange='#BE5B11'
green='#007E70';violet='#7855AC';rose='#BB3658';grey='#7D90A4'

def draw(f,x,y,t,sz=12,c=ink,bold=False,ha='left'):
    f.text(x,y,t,color=c,weight='bold' if bold else 'normal',ha=ha,va='center',fontsize=sz)

def template(title,subtitle,foot,tag,legend,cols=3,rows=2,unit='ns / unbordered word output'):
    f,ax=plt.subplots(rows,cols,figsize=(18.8,10.7))
    f.subplots_adjust(left=.081,right=.972,top=.731,bottom=.153,wspace=.208,hspace=.42)
    draw(f,.044,.952,'OCI ARM     /     CR LOCAL     /     IMPLICIT OUTPUT',11.7,green,True)
    draw(f,.962,.952,tag,11.7,secondary,True,'right')
    draw(f,.043,.88,title,24,ink,True)
    draw(f,.044,.822,subtitle,12.4,secondary)
    h=[Line2D([0],[0],color=c,marker=m,ms=7,mew=.7,mec='white',lw=2.35,ls=ls,label=lab)
       for lab,c,m,ls in legend]
    f.legend(handles=h,loc='center right',bbox_to_anchor=(.973,.877),frameon=False,
             ncol=min(len(h),4),fontsize=12.1,labelcolor=ink,handlelength=2,handletextpad=.48,columnspacing=1.35)
    f.text(.016,.442,unit,rotation=90,va='center',ha='center',fontsize=13.8,color=ink)
    draw(f,.53,.081,'字串長度  n',13,ink,False,'center')
    f.add_artist(Line2D([.044,.96],[.055,.055],color=grid,lw=.9,transform=f.transFigure))
    draw(f,.044,.027,foot,11.4,secondary)
    return f,ax.ravel()

def axes(a,title,limits,major,powers,span=(8,18)):
    a.set_title(title,loc='left',color=ink,fontsize=15.2,pad=8,weight='bold')
    a.set_xscale('log',base=2)
    a.set_yscale('log',base=2)
    a.set_xticks([2**k for k in powers],[rf'$2^{{{k}}}$' for k in powers])
    a.set_yticks(major,[f'{x:.4g}' for x in major])
    a.set_xlim(2**(span[0]-.32),2**(span[1]+.32))
    a.set_ylim(*limits)
    a.xaxis.set_minor_locator(NullLocator());a.yaxis.set_minor_locator(NullLocator())
    a.tick_params(axis='both',length=0,labelsize=11.1,colors=secondary,pad=5.5)
    a.grid(axis='y',color=grid,lw=.88)
    a.grid(axis='x',color=grid,lw=.52,alpha=.64)

def save(f,file):
    for ext in ('png','svg'):
        f.savefig(out/(file+'.'+ext),dpi=162,facecolor='white')
    plt.close(f)

def plot(a,g,style,ci=False):
    g=g.sort_values('n')
    lab,color,mk,ls=style
    x,y=g.n.to_numpy(),g.ns_per_output.to_numpy()
    if ci:
        a.vlines(x,g.lo95,g.hi95,color=color,lw=1.2,alpha=.6,zorder=3)
    a.plot(x,y,lw=2.06,ls=ls,marker=mk,c=color,mec='white',mew=.68,ms=9.1 if color==rose else 6.5,zorder=4)

def bounds(y):
    assert y.min()>0
    lo=int(np.floor(np.log2(y.min())-.15))
    hi=int(np.ceil(np.log2(y.max())+.15))
    step=max(1,int(np.ceil((hi-lo)/6)))
    return (2**lo,2**hi), [2.**k for k in range(lo,hi+1) if k%step==0]


def points(a,q,field,style,ci=False):
    u=q.copy()
    u['ns_per_output']=q[field]
    if ci:
        u['lo95'],u['hi95']=q[field+'_lo'],q[field+'_hi']
    plot(a,u,style,ci)


styles=[('暴力 patch',orange,'^','-'),('EF patch',blue,'s','-'),
        ('原分層版',rose,'o','--'),('開頭區間版',green,'D','-')]

def paired(warm):
    field='warm' if warm else 'ns'
    f,p=template('首字之後的每筆更新時間' if warm else '四種方法的每筆隱式輸出時間',
        ('第一個代表字處理完畢後開始計時，分母同步扣除第一字的輸出。保留後續生成、修補、退回和增量計數。' if warm else
         '同一批起點及相同代表字數，計入首次建表、Lyndon 遍歷、認證、修補和增量計數。圓點與菱形重疊時兩版時間相近。'),
        '每批 max(256, n/64) 個代表字，8 個種子各 5 輪。每種子取耗時中位數，合計後除以實際輸出總數。所有符號均為實測點，兩軸皆為對數刻度。',
        '6 種字母表    /    11 個長度    /    配對批次',styles)
    lim,ticks=bounds(data[field])
    for a,s in zip(p,sigmas):
        axes(a,f'σ = {s}',lim,ticks,range(8,19,2))
        for i,sty in zip([5,7,8,9],styles):
            points(a,data[(data.sigma==s)&(data.policy==i)],field,sty)
    save(f,'02_warm' if warm else '01_paired')

def trend(field):
    scaled=field=='scaled'
    warm=field=='warm'
    legend=styles[2:]+([] if scaled else [('1/n 參考線',ink,None,'--')])
    title={'ns':'更換開頭檢查後，尖峰有沒有消失？','warm':'扣除首字後的兩種分層方法','scaled':'每筆成本乘回 n 的變化'}[field]
    f,p=template(title,
        ('若 T(n) 與 1/n 成正比，n × T(n) 應接近水平。保留全部起點，包含退回 EF 的批次。' if scaled else
        '虛線以開頭區間版在 n = 16,384 的時間為基準，按 1/n 延伸。各圖列出新版最後五個點的雙對數回歸斜率，1/n 對應 −1。'),
        '每批 n 個代表字，8 個種子各 3 輪。'+('扣除首字及其輸出。' if warm else '包含首次完整建表。')+
        '所有符號均為實測點，兩軸皆為對數刻度。各字母表使用獨立縱軸。有限測點無法證明漸近界。','分層版比較    /    長批次',legend,
        unit='n × T(n)    (ns)' if scaled else 'ns / unbordered word output')
    for a,s in zip(p,sigmas):
        q=long[long.sigma==s].sort_values('n')
        z=q[q.policy==9]
        y=z[field].to_numpy()
        x=z.n.to_numpy()
        ref=y[2]*x[2]/x
        lim,ticks=bounds(q[field] if scaled else np.r_[q[field].to_numpy(),ref])
        h=np.polyfit(np.log2(x[2:]),np.log2(y[2:]),1)[0]
        axes(a,f'σ = {s}'+('' if scaled else f'      新版斜率 {h:.3f}'),lim,ticks,range(12,19),(12,18))
        for i,sty in zip([8,9],legend):
            points(a,q[q.policy==i],field,sty)
        if not scaled:
            a.plot(x,ref,color=ink,ls=(0,(4,4)),lw=1.3,zorder=6)
    save(f,{'ns':'03_long','warm':'04_long_warm','scaled':'05_scaled'}[field])

from matplotlib.patches import Patch
from matplotlib.ticker import MaxNLocator, FuncFormatter
colors=[grey,blue,'#DF9336','#7C58AF',green,rose]
stage_names=['生成及其餘','完整 CR','認證與選層','開頭區間更新','局部修補','退回 EF']
methods={5:'暴力',7:'EF',8:'原分層',9:'區間版'}

def bars(tag,pairs,name,title,cols=3,detail=False):
    rows=(len(pairs)+cols-1)//cols
    f,pan=plt.subplots(rows,cols,figsize=(18.8,10.6 if rows==2 else 14.4))
    f.subplots_adjust(left=.074,right=.973,top=.757 if rows==2 else .800,bottom=.132 if rows==2 else .104,wspace=.31,hspace=.58)
    label='三種對照與新版    /    每批 max(256, n/64) 個代表字' if tag=='paired' else '分層版比較    /    每批 n 個代表字'
    if tag=='active':
        label='候選非空的 18 個指定起點    /    新版分段    /    每批 8,192 個代表字'
    draw(f,.044,.954,'OCI ARM    /    CR LOCAL    /    PHASES',11.7,green,True)
    draw(f,.964,.954,label,11.7,secondary,True,'right')
    draw(f,.043,.892 if rows==2 else .906,title,24,ink,True)
    f.legend(handles=[Patch(facecolor=c,label=t) for c,t in zip(colors,stage_names)],
             loc='center',bbox_to_anchor=(.5,.826 if rows==2 else .86),frameon=False,
             ncol=6,fontsize=12.4,labelcolor=ink,handlelength=1.55,columnspacing=1.85)
    f.text(.013,.445,'ns / unbordered word output',rotation=90,va='center',ha='center',fontsize=14,color=ink)
    for a,(s,n) in zip(pan.flat,pairs):
        z=phase[(phase.experiment==tag)&(phase.sigma==s)&(phase.n==n)].sort_values('policy')
        components=[z.generation+z.residual,z['first']+z.rebuild,z['head']+z.certify+z.navigate,z.interval,
                    z.plain+z.parent+z.leaf,z.head_ef+z.root_ef]
        assert np.allclose(sum(components),z.elapsed)
        h=np.zeros(len(z))
        for value,color in zip(components,colors):
            a.bar(np.arange(len(z)),value,0.52 if len(z)==2 else .65,bottom=h,color=color)
            h+=value.to_numpy()
        a.set_title(f'σ = {s}     n = {n:,}',loc='left',fontsize=14.7,color=ink,weight='bold',pad=7)
        a.set_xticks(np.arange(len(z)),[methods[i] for i in z.policy])
        a.tick_params(axis='both',length=0,pad=6,labelsize=11.2,colors=secondary)
        a.yaxis.set_major_locator(MaxNLocator(4))
        a.yaxis.set_major_formatter(FuncFormatter(lambda v,pos:f'{v:.3g}'))
        a.grid(axis='y',color=grid)
        a.set_ylim(0,h.max()*1.22)
        for j,v in enumerate(h):
            a.text(j,v+h.max()*.025,f'{v:.4g}',ha='center',color=ink,weight='bold',fontsize=11.2)
    for a in list(pan.flat)[len(pairs):]: a.axis('off')
    draw(f,.044,.06,'每個種子另跑一輪分段，標籤為各階段加總。小圖縱軸各自從零開始。各階段皆以整批實際輸出總數攤分，讀取時鐘會增加開銷。',11.7,secondary)
    draw(f,.044,.028,'完整 CR 含外層錨點認證。局部修補含計數。退回 EF 僅計入分層方法的退回路徑，EF 對照組的正常修補列入綠色。',11.4,secondary)
    if detail:
        f.savefig(out/(name+'.png'),dpi=130,facecolor='white')
        plt.close(f)
    else:
        save(f,name)

if __name__=='__main__':
    paired(False)
    paired(True)
    for field in ['ns','warm','scaled']:
        trend(field)
    bars('long',[(26,8192),(26,16384),(26,32768),(8,131072),(16,131072),(2,65536)],
         '06_spikes','原版退回 EF 的六個測點')
    bars('paired',[(s,262144) for s in sigmas],'07_phases','最大長度的四版分段計時')
    if Path('active/raw.csv').exists():
        extra=pd.read_csv('active/raw.csv').query('repeat==0 and policy==9')
        names=['generation','first','plain','rebuild','head','navigate','certify','head_ef','root_ef','parent','leaf','interval']
        tmp=extra.groupby(['experiment','sigma','n','policy'])[['outputs','elapsed_ns']+[c+'_ns' for c in names]].sum().reset_index()
        for c in names+['elapsed']:
            tmp[c]=tmp[c+'_ns']/tmp.outputs
        tmp['residual']=tmp.elapsed-tmp[names].sum(axis=1)
        phase=pd.concat([phase,tmp],ignore_index=True)
        bars('active',[(s,8192) for s in sigmas],'08_active','需要重判開頭時的分段成本')
    (out/'stages').mkdir(exist_ok=True)
    for s in sigmas:
        for tag in ['paired','long']:
            pairs=[(s,n) for n in sorted(phase[phase.experiment==tag].n.unique())]
            bars(tag,pairs,f'stages/{tag}_sigma{s}',f'σ = {s}    /    各長度分段計時',4,True)
