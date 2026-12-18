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
    'axes.axisbelow':True,'path.simplify':False,'svg.fonttype':'path','svg.hashsalt':'cr-log-delta'})
warnings.filterwarnings('error',message='Glyph .* missing from font')
df=pd.read_csv('summary.csv')
phase=pd.read_csv('phases.csv')
data=df[df.experiment=='stream']
short=df[df.experiment=='short']
sigmas=sorted(data.sigma.unique())
ink='#112A43';secondary='#465D72';grid='#DBE4EC';blue='#25568B';orange='#BE5B11'
green='#007E70';violet='#7855AC';rose='#BB3658';grey='#7D90A4'

def draw(f,x,y,t,sz=12,c=ink,bold=False,ha='left'):
    f.text(x,y,t,color=c,weight='bold' if bold else 'normal',ha=ha,va='center',fontsize=sz)

def template(title,subtitle,foot,tag,legend,cols=3,rows=2):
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
    f.text(.016,.442,'ns / unbordered word output',rotation=90,va='center',ha='center',fontsize=13.8,color=ink)
    draw(f,.53,.081,'字串長度  n',13,ink,False,'center')
    f.add_artist(Line2D([.044,.96],[.055,.055],color=grid,lw=.9,transform=f.transFigure))
    draw(f,.044,.027,foot,11.4,secondary)
    return f,ax.ravel()

def axes(a,title,limits,major,powers,span=(8,18)):
    a.set_title(title,loc='left',color=ink,fontsize=15.2,pad=8,weight='bold')
    a.set_xscale('log',base=2)
    a.set_yscale('log',base=2)
    a.set_xticks([2**k for k in powers],[rf'$2^{{{k}}}$' for k in powers])
    a.set_yticks(major,[f'{x:g}' for x in major])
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
    a.plot(x,y,lw=2.06,ls=ls,marker=mk,c=color,mec='white',mew=.68,ms=6.4,zorder=4)

def bounds(y):
    assert y.min()>0
    lo=int(np.floor(np.log2(y.min())-.15))
    hi=int(np.ceil(np.log2(y.max())+.15))
    step=max(1,int(np.ceil((hi-lo)/6)))
    return (2**lo,2**hi), [2.**k for k in range(lo,hi+1) if k%step==0]

def measured():
    styles=[('原 CR local',blue,'o','-'),('對數參數＋暴力',orange,'^','-'),('對數參數＋EF',green,'D','-')]
    f,p=template('三種方法的每筆隱式輸出時間',
        '原版每次掃描完整指示表。兩種新方法只更新受影響的切點與輸出數。每個符號都是實測點，兩軸採對數刻度。',
        '每種子取 5 輪總耗時中位數後，用實際輸出總數攤分。連續代表字數由 128 增至 1,821。包含每批首次建表，未計隨機起點準備。',
        '6 種字母表    /    11 個長度    /    8 個種子',styles)
    lim,ticks=bounds(data[data.policy.isin([0,5,7])].ns_per_output)
    for a,s in zip(p,sigmas):
        axes(a,f'σ = {s}',lim,ticks,range(8,19,2))
        for i,style in zip([0,5,7],styles):
            plot(a,data[(data.sigma==s)&(data.policy==i)],style,True)
    save(f,'01_stream')

def sensitivity():
    styles=[('固定每批 6 個',violet,'s','--'),('連續批次',green,'D','-')]
    f,p=template('首字建表如何影響平均時間？',
        '同一個對數參數 EF 版本。每批均從相同的已備妥起點開始，第一個代表字都要完整建表。',
        '每個長度採相同的 8 個種子，各測 5 輪。紫線只測 3 個長度，虛線連接實測點。綠線每點連續處理 128 至 1,821 個代表字。',
        'EF 局部修補    /    增量計數',styles)
    lim,ticks=bounds(df[df.policy==7].ns_per_output)
    for a,s in zip(p,sigmas):
        axes(a,f'σ = {s}',lim,ticks,range(8,19,2))
        for tbl,style in zip([short,data],styles):
            plot(a,tbl[(tbl.sigma==s)&(tbl.policy==7)],style)
    save(f,'02_batch_control')

def factorial(dynamic):
    styles=[('暴力＋全掃',blue,'o','--'),('EF＋全掃',violet,'s','--'),
            ('暴力＋增量',orange,'^','-'),('EF＋增量',green,'D','-')]
    tag='對數參數' if dynamic else '固定參數'
    form='t = ⌈2 logσ n⌉，k = ⌈3 logσ n⌉，使用 Z 陣列認證錨點。' if dynamic else 't = 8，k = 32，保留原版的錨點比較。'
    f,p=template(tag+'下的四組對照',form+'各小圖使用相同的對數刻度。',
        '全掃包含逐區塊計數和全表校驗。增量版在原表更新位元及總數，完整建表時仍做一次計數。每種子 5 輪，總計 8 個種子。',
        '三變因實驗    /    '+tag,styles)
    lim,ticks=bounds(data.ns_per_output)
    for a,s in zip(p,sigmas):
        axes(a,f'σ = {s}',lim,ticks,range(8,19,2))
        for j,style in enumerate(styles):
            i=(4 if dynamic else 0)+[0,2,1,3][j]
            plot(a,data[(data.sigma==s)&(data.policy==i)],style)
    save(f,'04_log' if dynamic else '03_fixed')

def phases():
    styles=[('首次完整建表',violet,'o','-'),('後續局部更新',green,'D','-')]
    d=phase[phase.policy==7].copy()
    assert (d.rebuild_ns==0).all()
    keys=['first_ns_per_output','patch_ns_per_output']
    f,p=template('對數參數 EF 的兩項主要成本',
           '首次建表包含認證、完整 CR 與計數。局部更新包含視窗 runs、區間標記、切點寫回及增量計數。',
           '另跑 8 個種子，每種子 1 輪。兩階段皆除以整批實際輸出數，不含產生器與額外計時開銷。完整分段請見 phases.csv。',
           '分段計時    /    連續批次',styles)
    lim,ticks=bounds(d[keys].stack())
    for a,s in zip(p,sigmas):
        axes(a,f'σ = {s}',lim,ticks,range(8,19,2))
        for key,style in zip(keys,styles):
            plot(a,d[d.sigma==s].rename(columns={key:'ns_per_output'}),style)
    save(f,'05_phases')

def trend():
    styles=[('對數參數＋暴力',orange,'^','-'),('對數參數＋EF',green,'o','-'),
            ('log n / n 參考線',ink,None,'--')]
    f,p=template('大 n 的下降速度與 log n / n 比較',
        '虛線以各字母表的 EF 首點為基準，按 log n / n 延伸。每張圖的斜率由 EF 的 5 個實測點估計，相同區間的參考斜率為 −0.909。',
        '只比較曲線形狀。每批連續代表字由 147 增至 1,821，也會降低首次建表的攤銷成本。有限樣本無法證明極限。',
        'n = 16,384 至 262,144    /    雙對數座標',styles)
    for a,s in zip(p,sigmas):
        sub=data[(data.sigma==s)&(data.n>=16384)&(data.policy.isin([5,7]))].sort_values('n')
        lim,ticks=bounds(sub.ns_per_output)
        t=sub[sub.policy==7]
        x=t.n.to_numpy()
        y=t.ns_per_output.to_numpy()
        h=np.polyfit(np.log2(x),np.log2(y),1)[0]
        axes(a,f'σ = {s}      EF 斜率 {h:.3f}',lim,ticks,range(14,19),(14,18))
        q=y[0]*(np.log2(x)/np.log2(x[0]))*x[0]/x
        for i,style in zip([5,7],styles[:2]):
            plot(a,sub[sub.policy==i],style)
        a.plot(x,q,color=ink,lw=1.25,ls=(0,(4,4)),zorder=5)
    save(f,'06_trend')

if __name__=='__main__':
    trend()
    measured()
    sensitivity()
    factorial(False)
    factorial(True)
    phases()
