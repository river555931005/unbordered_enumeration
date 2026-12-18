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
    'axes.axisbelow':True,'path.simplify':False,'svg.fonttype':'path','svg.hashsalt':'hierarchical-20261217'})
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
    a.plot(x,y,lw=2.06,ls=ls,marker=mk,c=color,mec='white',mew=.68,ms=6.4,zorder=4)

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

def paired(warm):
    styles=[('暴力 patch',orange,'^','-'),('EF patch',blue,'s','-'),('分層 patch',green,'D','-')]
    field='warm' if warm else 'ns'
    f,p=template('首次建表之後的連續更新' if warm else '三種修補方法的完整時間',
        ('直接從第一個代表字完成後計時，分母也扣除該代表字的輸出。包含後續生成、認證、退回、修補與增量計數。' if warm else
         '從已備妥的起點開始。計入首次完整建表、Lyndon 遍歷、認證、修補及隱式輸出。三種方法使用相同起點與代表字數。'),
        '每批 max(256, n/64) 個代表字。每種子 5 輪取中位數，再以實際輸出總數攤分。點為實測，垂直線為種子重抽的 95% 區間。兩軸採對數刻度。',
        '6 種字母表    /    11 個長度    /    8 個種子',styles)
    lim,ticks=bounds(data[[field+'_lo',field+'_hi']].stack())
    for a,s in zip(p,sigmas):
        axes(a,f'σ = {s}',lim,ticks,range(8,19,2))
        for i,style in zip([5,7,8],styles):
            points(a,data[(data.sigma==s)&(data.policy==i)],field,style,True)
    save(f,'02_warm' if warm else '01_paired')

def trend(scaled):
    styles=[('含首次建表',green,'o','-'),('首字之後',violet,'^','-')]
    if not scaled:
        styles.append(('1/n 參考線',ink,None,'--'))
    f,p=template('分層修補的 n × T(n)' if scaled else '分層修補與 1/n 的下降速度',
        ('若每字成本 T(n) 與 1/n 成正比，乘回 n 後應接近水平。每個符號對應一個實際測點，兩軸均為對數刻度。' if scaled else
         '虛線由各圖 n = 16,384 的含建表耗時按 1/n 延伸。標題斜率採最後 5 個含建表測點估計，1/n 對應 −1。'),
        '每種子走訪 n 個代表字，8 個種子各測 3 輪。首次建表成本也會受批次長度影響。各小圖的縱軸尺度依數據調整。有限樣本無法證明漸近界。',
        '分層版長批次    /    每批 n 個代表字',styles,unit='n × T(n)   (ns)' if scaled else 'ns / unbordered word output')
    for a,s in zip(p,sigmas):
        z=long[long.sigma==s].sort_values('n')
        fs=['scaled','warm_scaled'] if scaled else ['ns','warm']
        q=z[z.n>=16384]
        ref=q.ns.iloc[0]*16384/q.n
        yy=z[fs].stack().to_numpy()
        lim,ticks=bounds(yy if scaled else np.r_[yy,ref])
        h=sl.query("experiment=='long' and sigma==@s and metric=='ns'").slope.iloc[0]
        axes(a,f'σ = {s}'+('' if scaled else f'      斜率 {h:.3f}'),lim,ticks,range(12,19),(12,18))
        for field,style in zip(fs,styles):
            points(a,z,field,style)
        if not scaled:
            a.plot(q.n,ref,color=ink,ls=(0,(4,4)),lw=1.4,zorder=5)
    save(f,'04_scaled' if scaled else '03_trend')

def breakdown():
    labels=['生成及其餘','完整 CR','認證及選層','分層修補','退回 EF']
    colors=[grey,blue,orange,green,rose]
    z=phase.query("experiment=='long' and n==262144").sort_values('sigma')
    parts=[z.generation+z.residual,z['first']+z.rebuild,z['head']+z.navigate+z.certify,
           z.parent+z.leaf,z.head_ef+z.root_ef]
    assert np.allclose(sum(parts),z.elapsed)
    f,a=plt.subplots(figsize=(16,8.4))
    f.subplots_adjust(left=.089,right=.964,top=.732,bottom=.17)
    draw(f,.054,.944,'OCI ARM    /    CR LOCAL    /    PHASES',12,green,True)
    draw(f,.96,.944,'n = 262,144     /     每批 262,144 個代表字',12,ink,True,'right')
    draw(f,.054,.862,'分層版的每筆隱式輸出時間花在哪裡？',23,ink,True)
    base=np.zeros(len(z))
    for lab,part,color in zip(labels,parts,colors):
        a.bar(np.arange(len(z)),part,.59,bottom=base,color=color,label=lab)
        base+=part.to_numpy()
    a.legend(ncol=5,frameon=False,loc='lower center',bbox_to_anchor=(.5,1.01),labelcolor=ink)
    a.set_xticks(np.arange(len(z)),[f'σ = {s}' for s in z.sigma])
    a.tick_params(axis='both',length=0,pad=10,colors=ink)
    a.grid(axis='y',color=grid)
    a.set_ylim(0,base.max()*1.14)
    a.set_ylabel('ns / unbordered word output',color=ink,labelpad=14)
    for j,v in enumerate(base):
        a.text(j,v+base.max()*.02,f'{v:.5f}',ha='center',color=ink,weight='bold')
    draw(f,.054,.073,'各階段時間皆除以整批的實際輸出數。另跑 8 個種子各 1 輪，短階段會受到讀取時鐘及記錄次數的額外成本影響。',12,secondary)
    draw(f,.054,.037,'生成及其餘含初始化與回呼之間的工作。完整 CR 含外層錨點認證。分層修補包含更新指示表和計數。',11.2,secondary)
    save(f,'05_stages')

def stages():
    styles=[('首次建表',blue,'s','-'),('認證及選層',orange,'^','-'),
            ('分層修補',green,'o','-'),('退回 EF',rose,'D',':')]
    f,p=template('分層版的主要階段',
        '各階段都除以整批的實際無邊界字串輸出數。紅色為退回 EF 的成本，沒有發生時略去該點，並中斷連線。',
        '分段另跑每種子 1 輪。圖中不含生成及其餘成本。縱軸為對數刻度，各小圖的範圍依數據調整。細節見 phases.csv。',
        '分層版長批次    /    每批 n 個代表字',styles)
    z=phase[phase.experiment=='long'].copy()
    z['cert']=z['head']+z.certify+z.navigate
    z['local']=z.parent+z.leaf
    z['ef']=z.head_ef+z.root_ef
    keys=['first','cert','local','ef']
    for a,s in zip(p,sigmas):
        q=z[z.sigma==s].copy()
        q[keys]=q[keys].replace(0,np.nan)
        lim,ticks=bounds(q[keys].stack())
        axes(a,f'σ = {s}',lim,ticks,range(12,19),(12,18))
        for field,style in zip(keys,styles):
            points(a,q,field,style)
    save(f,'06_stage_trend')


def conditional():
    cohort=pd.read_csv('conditional.csv')
    styles=[('所有起點',blue,'s','-'),('通過開頭檢查',green,'o','-'),
            ('1/n 參考線',ink,None,'--')]
    f,p=template('開頭檢查如何影響下降趨勢？',
        '數字標出 8 個起點中退回 EF 的個數。綠線只用通過開頭檢查的起點，虛線以綠線在 n = 16,384 的測值按 1/n 延伸。',
        '兩條實測線都包含首次建表。起點全數通過時兩條線重疊。綠線僅供分析退回成本，主要結果採藍線的全部起點。各小圖採獨立縱軸。',
        '長批次    /    每批 n 個代表字',styles)
    for a,s in zip(p,sigmas):
        x=long[long.sigma==s].sort_values('n')
        y=cohort[cohort.sigma==s].sort_values('n')
        slope=np.polyfit(np.log2(y.n.tail(5)),np.log2(y.ns.tail(5)),1)[0]
        ref=y.ns.iloc[2]*16384/y.n
        lim,ticks=bounds(np.r_[x.ns.to_numpy()*1.65,y.ns.to_numpy(),ref])
        axes(a,f'σ = {s}      通過組斜率 {slope:.3f}',lim,ticks,range(12,19),(12,18))
        points(a,x,'ns',styles[0])
        points(a,y,'ns',styles[1])
        a.plot(y.n,ref,color=ink,lw=1.25,ls=(0,(4,4)),zorder=5)
        for n,v,b in zip(x.n,x.ns,8-y.passed):
            if b:
                a.annotate(f'{b}/8',(n,v),xytext=(0,5),textcoords='offset points',ha='center',color=rose,weight='bold',fontsize=10.2)
    save(f,'07_guard')

if __name__=='__main__':
    if Path('conditional.csv').exists():
        conditional()
    paired(False)
    paired(True)
    trend(False)
    trend(True)
    breakdown()
    stages()
