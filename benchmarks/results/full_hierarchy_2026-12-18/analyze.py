"""Summarize the ARM files. Python 3, numpy, pandas, matplotlib. No new measurements."""
from pathlib import Path
import os,hashlib,json
import pandas as pd
import numpy as np
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
from matplotlib.ticker import FixedLocator, FuncFormatter, NullLocator, MaxNLocator
from matplotlib.font_manager import FontProperties
from matplotlib.lines import Line2D
from matplotlib.patches import Patch

root=Path(__file__).resolve().parent
os.chdir(root)
out=Path('figures')
out.mkdir(exist_ok=True)
methods=['Nielsen','LZ','CR','Interval','Full']
labels=['Nielsen','優化 LZ','EF + CR','原分層 CR','完整分層 CR']
keys=['sigma','n']
raw=pd.read_csv('raw.csv')
prof=pd.read_csv('phases.csv')
level=pd.read_csv('levels.csv')
meta=json.loads(Path('manifest.json').read_bytes())
assert meta['arch']=='aarch64' and meta['rows']==len(raw)
for k,h in meta['sha256'].items():
    if k!='full':
        assert hashlib.sha256(Path(k).read_bytes()).hexdigest()==h, k
expected=[tuple(map(int,line.split())) for line in Path('cases.txt').read_text().splitlines()]
assert all(z[2]==5 for z in expected) and len(expected)==raw.groupby(keys).ngroups
assert {(s,n) for s,n,_ in expected}==set(raw.groupby(keys).groups)
assert raw.verified.eq(1).all() and raw.elapsed_ns.min()>0
raw['ns']=raw.elapsed_ns/(raw.loops*raw.outputs)
def count(s,n):
    u=[0,s]
    p=[0,s]
    for i in range(2,n+1):
        u.append(s*u[-1]-(0 if i%2 else u[i//2]))
        p.append(s**i-sum(p[j] for j in range(1,i) if i%j==0))
    return u[n],p[n]//n

records=[]
for (s,n),g in raw.groupby(keys):
    s,n=int(s),int(n)
    u,l=count(s,n)
    assert len(g)==25 and g.outputs.eq(u).all()
    rec=dict(sigma=s,n=n,outputs=u,lyndon=l)
    for m in methods:
        z=g[g.method==m]
        assert sorted(z['repeat'])==list(range(1,6)) and sorted(z.order)==list(range(5))
        assert z.parents.eq(0 if m=='Nielsen' else l).all()
        rec[m]=z.ns.median()
        rec[m+'_ms']=rec[m]*u/1e6
        rec[m+'_min']=z.ns.min()
        rec[m+'_max']=z.ns.max()
    assert g[g.method=='Interval'].full.eq(l).all() and g[g.method=='Interval'].patch.eq(0).all()
    new=g[g.method=='Full']
    for col in ['full','patch','attempts','successes','trivial','blocked_parent','blocked_full']:
        assert new[col].nunique()==1
        rec[col]=int(new.iloc[0][col])
    assert rec['full']+rec['patch']==l and rec['blocked_full']<=rec['full'] and rec['blocked_parent']<=rec['patch']
    widths=level[(level.sigma==s)&(level.n==n)]
    assert widths.b.tolist()==[2**j for j in range(32) if 2**j<=n//4]
    assert (widths.successes<=widths.attempts).all()
    assert widths.attempts.sum()==rec['attempts'] and widths.successes.sum()==rec['successes']
    assert widths.patches.sum()==rec['patch']
    assert widths[2*widths.b>(n-1)//2].attempts.sum()==rec['trivial']
    rec['nonempty_success']=rec['successes']-rec['trivial']
    rec['patch_pct']=rec['patch']*100/l
    rec['success_pct']=rec['successes']*100/rec['attempts'] if rec['attempts'] else np.nan
    rec['first_or_changed']=rec['full']-rec['blocked_full']
    rec['nielsen_minus_full']=rec['Nielsen']-rec['Full']
    rec['separated']=bool(rec['Full_max']<rec['Nielsen_min'] or rec['Nielsen_max']<rec['Full_min'])
    rec['fastest']=min(methods,key=lambda m:rec[m])
    records.append(rec)
df=pd.DataFrame(records)
df.to_csv('summary.csv',index=False,float_format='%.8f')
parts=['generation','navigate','certify','rebuild','patch','lz','terminal','output']
assert len(prof)==5*len(df) and not prof.duplicated(keys+['method']).any()
assert prof.merge(df[keys+['outputs']],on=keys+['outputs']).shape[0]==len(prof)
assert set(prof.method)==set(methods)
fields=list(prof.columns[5:])
prof[fields]=prof[fields].div(prof.loops*prof.outputs,axis=0)
prof.insert(0,'round',1)
reps=pd.read_csv('stages/repeats.csv')
extra=json.loads(Path('stages/manifest.json').read_bytes())
assert extra['rows']==len(reps)==2*len(prof) and meta['completed']<=extra['start']
for k,h in extra['sha256'].items():
    assert hashlib.sha256((Path('stages')/k).read_bytes()).hexdigest()==h
assert list(reps.columns)==list(prof.columns)
assert reps.merge(prof[keys+['method','loops','outputs']],on=keys+['method','loops','outputs']).shape[0]==len(reps)
reps[fields]=reps[fields].div(reps.loops*reps.outputs,axis=0)
prof=pd.concat([prof,reps],ignore_index=True)
assert prof.groupby(keys+['method'])['round'].apply(lambda x:sorted(x)==[1,2,3]).all()
prof['profile_total']=prof[parts].sum(axis=1)
prof=prof.sort_values(keys+['method','profile_total','round']).groupby(keys+['method']).nth(1).reset_index(drop=True)
assert len(prof)==len(df)*5
prof['lz_other']=prof.lz-prof[['sa','factor','crossing','propagation']].sum(axis=1)
prof['cr_other']=prof.rebuild-prof[['init','rotation','order0','order1','finish']].sum(axis=1)
assert prof.lz_other.min()>-1e-5 and prof.cr_other.min()>-1e-5
prof.sort_values(keys+['method']).to_csv('stages_ns.csv',index=False,float_format='%.8f')
groups=list(df.groupby('sigma'))
for s,g in groups:
    assert list(g.n)==list(range(2,g.n.max()+1))
    print(s,g.n.max(),'faster',list(g[g.Full<g.Nielsen].n),'overlap',list(g[~g.separated].n))
print(df.groupby('sigma').tail(1)[keys+['outputs']+methods+['attempts','successes','trivial','patch','patch_pct']].round(2).to_string(index=False))
print('Totals',df[['outputs','lyndon','full','patch','attempts','successes','trivial','blocked_parent','blocked_full']].sum().to_dict())
print('faster than baseline:',[(x,int(sum(df.Full<df[x]))) for x in methods[:4]])
print('wins by old methods',df[(df[['Interval','CR','LZ']].min(axis=1)<df.Nielsen)][keys].values)

def zh(size,bold=False):
    font=Path('C:/Windows/Fonts')/('msjhbd.ttc' if bold else 'msjh.ttc')
    return (FontProperties(fname=str(font),size=size) if font.exists() else
            FontProperties(family='Noto Sans CJK TC',size=size,weight='bold' if bold else 'normal'))
ink='#102B45'
gray='#475F76'
plt.rcParams.update({'axes.unicode_minus':False,'xtick.color':gray,'ytick.color':gray,
                     'text.color':ink,'axes.labelcolor':ink,'font.size':10.7,'pdf.fonttype':42})
colors=['#2256B0','#996623','#6F5AB2','#8297AB','#007963']
marks=['o','^','o','D','s']
def style(i):
    return dict(color=colors[i],marker=marks[i],linestyle=['-','-','-','--','-'][i],
                markersize=[5.6,5.6,7.6,4.2,5.5][i],mew=1.25 if i==2 else 0.55,
                mfc='white' if i==2 else colors[i],mec=colors[i] if i==2 else 'white',
                lw=[2.1,1.8,1.85,1.5,2.2][i])
def clean(ax):
    ax.set_axisbelow(True)
    ax.grid(axis='y',color='#DAE4EC',lw=.85)
    for k,v in ax.spines.items():
        v.set_visible(k=='bottom')
        v.set_color('#B7C9D9')
    ax.tick_params(length=0,pad=5)
def save(fig,name):
    fig.savefig(out/(name+'.png'),dpi=150)
    fig.savefig(out/(name+'.pdf'))
    plt.close(fig)
def layout(title,subtitle,foot,banner,handles,names):
    fig,axes=plt.subplots(3,3,figsize=(16,11.6))
    fig.subplots_adjust(left=.078,right=.981,top=.788,bottom=.124,hspace=.52,wspace=.25)
    fig.text(.04,.958,'OCI ARM     /     FULL ENUMERATION     /     '+banner,fontsize=11,weight='bold',color='#007963')
    fig.text(.04,.906,title,fontproperties=zh(23,True))
    fig.text(.04,.871,subtitle,fontproperties=zh(12.5),color=gray)
    fig.legend(handles,names,loc='center',ncol=len(handles),bbox_to_anchor=(.519,.834),frameon=False,
               prop=zh(12.5,True),handlelength=2.35,columnspacing=1.95,markerscale=1.23)
    fig.text(.015,.46,'ns / unbordered word output',rotation=90,va='center',fontsize=14)
    fig.text(.528,.064,'字串長度  n',ha='center',fontproperties=zh(13,True))
    fig.text(.04,.024,foot,color=gray,fontproperties=zh(11.5))
    for ax,(s,g) in zip(axes.flat,groups):
        clean(ax)
        ax.set_title(f'σ = {s}',loc='left',fontweight='bold',fontsize=14,pad=9)
        x=g.n.to_numpy()
        ax.set_xlim(x.min()-.62,x.max()+.62)
        xt=list(x[::max(1,int(np.ceil(len(x)/10)))])
        if xt[-1]!=x[-1]:
            if x[-1]-xt[-1]==1: xt.pop()
            xt.append(x[-1])
        ax.set_xticks(xt)
    return fig,axes
def chart(all_methods):
    ids=list(range(5)) if all_methods else [0,4]
    main='完整枚舉的每字耗時' if all_methods else '完整分層 CR 何時比 Nielsen 快？'
    sub=('縱軸採對數刻度。原分層 CR 在此範圍皆執行完整重算，與 EF + CR 幾乎重疊。' if all_methods else
         '縱軸採線性刻度，各圖從 0 起算。綠色方點低於藍色圓點時，新版較快。細線為五輪最小至最大值。')
    fig,axes=layout(main,sub+'每一點皆為五輪中位數，越低越快。',
                    'Nielsen 產生完整字串，其餘方法以代表字和旋轉位元表輸出。各點包含生成與計數，連線只用於顯示相鄰整數的變化。',
                    'MEDIAN OF 5 RUNS',[Line2D([],[],**style(i)) for i in ids],[labels[i] for i in ids])
    for ax,(s,g) in zip(axes.flat,groups):
        if all_methods:
            ax.set_yscale('log')
            lo=min(4,df[methods].min().min()*.84)
            ax.set_ylim(lo,max(2650,df[methods].max().max()*1.1))
            ax.yaxis.set_major_locator(FixedLocator([5,10,30,100,300,1000,2000]))
            ax.yaxis.set_major_formatter(FuncFormatter(lambda x,p:f'{int(x):,}'))
            ax.yaxis.set_minor_locator(NullLocator())
        else:
            ax.set_ylim(0,g[['Nielsen_max','Full_max']].max().max()*1.07)
            ax.yaxis.set_major_locator(MaxNLocator(5))
            for m in ['Nielsen','Full']:
                ax.vlines(g.n,g[m+'_min'],g[m+'_max'],color=colors[methods.index(m)],alpha=.5,linewidth=1.25)
        for i in ids: ax.plot(g.n,g[methods[i]],**style(i))
    save(fig,'five_methods' if all_methods else 'vs_nielsen')
chart(True)
chart(False)
pc=['#91ABC4','#7154A6','#DC912D','#C45457','#068273','#445A70']
part_names=['生成及初始化','定位層級','認證','完整重算','局部修補','輸出及控制']
fig,axes=layout('完整分層 CR 的分段時間','每根長條代表一個長度。各段使用同一輪實際輸出數作分母，各圖縱軸範圍不同。',
                '分段計時另外跑三輪，取總耗時居中的整輪。長條包含讀取時鐘的成本，與五輪中位數分開判讀。',
                'INSTRUMENTED PASS',[Patch(color=c) for c in pc],part_names)
for ax,(s,g) in zip(axes.flat,groups):
    z=prof[(prof.method=='Full')&(prof.sigma==s)].sort_values('n')
    bottom=np.zeros(len(g))
    for j,k in enumerate(['generation','navigate','certify','rebuild','patch','output']):
        ax.bar(z.n,z[k],bottom=bottom,color=pc[j],width=.73)
        bottom+=z[k].to_numpy()
    ax.yaxis.set_major_locator(MaxNLocator(5))
save(fig,'full_phases')
# Breakdown for every method and every measured integer n in each alphabet.
details=[
    (['generation','terminal'],['父字與初始化','最終擴展及輸出']),
    (['generation','sa','factor','crossing','propagation','lz_other','output'],
     ['生成','SA','分解','跨界','傳播','其他 LZ','計數']),
    (['generation','init','rotation','order0','order1','finish','cr_other','output'],
     ['生成','初始化','旋轉','順序 0','順序 1','結算','其他','計數']),
    (['generation','navigate','certify','rebuild','patch','output'],part_names),
    (['generation','navigate','certify','rebuild','patch','output'],part_names)]
for s,g in groups:
    fig,axes=plt.subplots(5,1,figsize=(13.4,15.5))
    fig.subplots_adjust(left=.083,right=.975,top=.904,bottom=.077,hspace=.69)
    fig.text(.04,.967,f'σ = {s}    /    OCI ARM    /    INSTRUMENTED PASS',fontsize=13,weight='bold',color=colors[4])
    fig.text(.04,.937,'分段時間  ·  ns / unbordered word output',fontproperties=zh(18,True))
    for i,ax in enumerate(axes):
        clean(ax)
        z=prof[(prof.method==methods[i])&(prof.sigma==s)].sort_values('n')
        keys1,leg=details[i]
        bottom=np.zeros(len(g))
        for j,k in enumerate(keys1):
            ax.bar(z.n,z[k],bottom=bottom,color=(pc+['#B994B6','#56BBD2'])[j],width=.73,label=leg[j])
            bottom+=z[k].to_numpy()
        ax.set_title(labels[i],loc='left',fontproperties=zh(13,True),pad=10)
        ax.legend(ncol=len(leg),loc='lower right',bbox_to_anchor=(1,1),frameon=False,
                  prop=zh(10),columnspacing=1.2,handlelength=1.4)
        ax.set_xticks(z.n)
        ax.yaxis.set_major_locator(MaxNLocator(4))
        ax.set_xlim(g.n.min()-.65,g.n.max()+.65)
    fig.text(.515,.043,'字串長度  n',ha='center',fontproperties=zh(12,True))
    fig.text(.04,.012,'每列縱軸獨立，取三輪中總耗時居中的整輪，含計時開銷。方法排名採用另外量測的五輪中位數。',fontproperties=zh(10.5),color=gray)
    save(fig,f'stages_sigma{s}')
# Crossover at sigma 3. Linear scale for the close-up, no invented points.
g3=df[df.sigma==3].copy()
fig,(a,b)=plt.subplots(1,2,figsize=(15.4,6.9),gridspec_kw={'width_ratios':[1.12,1]})
fig.subplots_adjust(left=.074,right=.973,bottom=.18,top=.704,wspace=.205)
fig.text(.039,.932,'OCI ARM     /     σ = 3     /     COMPLETE ENUMERATION',color=colors[4],fontsize=12,weight='bold')
fig.text(.039,.85,'三元完整枚舉在 n = 16 首次換序',fontproperties=zh(23,True))
fig.legend([Line2D([],[],**style(i)) for i in range(5)],labels,loc='center',bbox_to_anchor=(.52,.788),
           ncol=5,frameon=False,prop=zh(12,True),columnspacing=2.35,handlelength=2.4)
clean(a)
clean(b)
a.set_yscale('log')
a.set_ylim(g3[methods].min().min()*.79,1900)
a.yaxis.set_major_locator(FixedLocator([10,20,40,80,150,300,600,1200]))
a.yaxis.set_major_formatter(FuncFormatter(lambda x,p:f'{int(x):,}'))
a.yaxis.set_minor_locator(NullLocator())
a.set_xlim(1.5,17.5)
a.set_xticks([2,4,6,8,10,12,14,16,17])
a.set_title('五種方法  /  對數刻度',fontproperties=zh(13,True),loc='left',pad=12)
a.set_ylabel('ns / unbordered word output',fontsize=12,labelpad=10)
b.set_title('交點附近  /  線性刻度',fontproperties=zh(13,True),loc='left',pad=12)
b.axvspan(15.5,17.55,color='#E4F5F0',zorder=0)
b.set_xlim(12.65,17.55)
b.set_ylim(0,106)
b.set_xticks([13,14,15,16,17])
for ax in [a,b]:
    ax.set_xlabel('字串長度  n',fontproperties=zh(12,True),labelpad=7)
for i in range(5): a.plot(g3.n,g3[methods[i]],**style(i))
for i in [0,4]:
    z=g3[g3.n>=13]
    b.plot(z.n,z[methods[i]],**style(i))
    for n,y in zip(z.n,z[methods[i]]):
        delta=11 if (n>=16)==(i==0) else -19
        b.annotate(f'{y:.2f}',(n,y),xytext=(0,delta),textcoords='offset points',ha='center',fontsize=11.5,weight='bold',color=colors[i])
fig.text(.04,.035,'五輪中位數，越低越快。新版在 n = 16 可用尾長從 2 增為 4，Nielsen 的每字時間也在此處上升。',fontproperties=zh(11.5),color=gray)
save(fig,'sigma3')

def ranges(values):
    spans=[]
    for x in values:
        if not spans or spans[-1][-1]+1!=x: spans.append([x])
        else: spans[-1].append(x)
    return '、'.join(str(r[0]) if len(r)==1 else f'{r[0]}–{r[-1]}' for r in spans) or '無'

def table(head,rows):
    return '\n'.join(['| '+' | '.join(head)+' |','|'+'---:|'*len(head)]+
                     ['| '+' | '.join(map(str,row))+' |' for row in rows])
def times(g):
    return table(['σ','n','每輪輸出數']+labels,
       [[z.sigma,z.n,f'{z.outputs:,}']+[f'{getattr(z,m):.2f}' for m in methods] for z in g.itertuples()])
def certificates(g):
    return table(['σ','n','代表字','嘗試','成功','其中免比對','實際修補','其中退父層','完整重算','修補率'],
        [[z.sigma,z.n]+[f'{v:,}' for v in [z.lyndon,z.attempts,z.successes,z.trivial,z.patch,z.blocked_parent,z.full]]+
        [f'{z.patch_pct:.2f}%'] for z in g.itertuples()])
def phases(g):
    return table(['σ','n','生成及初始化','定位','認證','完整重算','局部修補','輸出及控制','計時輪合計'],
        [[z.sigma,z.n]+[f'{getattr(z,x):.2f}' for x in ['generation','navigate','certify','rebuild','patch','output','profile_total']]
         for z in g.itertuples()])
fp=prof[prof.method=='Full'].sort_values(keys)
last=df.groupby('sigma').tail(1)
detail=['# 五種演算法逐點結果','',
        '時間單位為 ns／unbordered word output。每個點都完整枚舉到結束。分段表選取額外三輪中總耗時居中的一輪，不能和無分段計時的中位數直接相減。','']
for s,g in groups:
    detail.extend([f'## σ = {s}','','### 五輪中位數','',times(g),'','### 完整分層 CR 的認證與重用','',certificates(g),'',
                   '### 完整分層 CR 各階段時間','',phases(fp[fp.sigma==s]),'',
                   f'![五法分段時間 σ={s}](figures/stages_sigma{s}.png)',''])
Path('all_points.md').write_text('\n'.join(detail),encoding='utf8')
wins=df[df.Full<df.Nielsen]
speed=df.Nielsen/df.Full
best=df.loc[speed.idxmax()]
single=df[df.sigma==3].iloc[-1]
cross=table(['σ','已測 n','新版比 Nielsen 快的 n','五輪範圍重疊的 n','首次實際修補 n'],
    [[s,f'2–{g.n.max()}',ranges(g[g.Full<g.Nielsen].n),ranges(g[~g.separated].n),int(g[g.patch>0].n.min())] for s,g in groups])
summary=(f'新版在 {len(df)} 組中有 **{len(wins)} 組快過 Nielsen**，涵蓋 {wins.sigma.nunique()} 種字母表。'
         f'其中 {int(wins.separated.sum())} 組在五輪內的新版最慢時間也低於 Nielsen 最快時間。'
         f'相較原分層 CR，新版有 {sum(df.Full<df.Interval)} 組較快。相較 EF + CR，則有 {sum(df.Full<df.CR)} 組較快。')
text=f"""# 完整分層 CR 與 Nielsen 的完整枚舉比較

2026-12-18 · OCI ARM A1 · 單一核心 · GCC 13.3.0 · C++17 · -O3 -DNDEBUG

{summary}

最大倍數出現在 σ＝{int(best.sigma)}、n＝{int(best.n)}。Nielsen 花 {best.Nielsen:.2f}，完整分層 CR 花 {best.Full:.2f} ns／字，前者耗時是後者的 {speed.max():.2f} 倍。三元 n＝{int(single.n)} 共 {int(single.outputs):,} 個答案，Nielsen 為 {single.Nielsen:.2f}，新版為 {single.Full:.2f} ns／字。

## 哪些長度發生換序？

{cross}

「較快」比較五輪中位數，「重疊」比較各方法五輪最小到最大值。範圍不是信賴區間。每種 σ 都從 n＝2 逐一測到表列上限。短字串可能在下一個 n 就再度換序，不能推論從第一次勝出後就一直領先。

![新版與 Nielsen](figures/vs_nielsen.png)

## 三元的交點

![三元交點](figures/sigma3.png)

{times(df[(df.sigma==3)&(df.n>=14)])}

{certificates(df[(df.sigma==3)&(df.n>=14)])}

{phases(fp[(fp.sigma==3)&(fp.n>=14)])}

在 n＝16，根層 b 從 2 增至 4，能重用結果的轉移變多。根層要排除的半長從 8 開始，大於當下所需上限 7。n＝17 時則要檢查半長 8。Nielsen 在 n＝16 也出現耗時跳升，兩種方法的成本都發生變化。這次沒有單獨隔離字串配置成本。

由 n＝15 增至 16，新版的完整重算從每字 61.41 降到 3.44 ns，局部修補從 5.61 增到 24.59 ns。省下的完整重算時間大於增加的修補時間。這是分段輪內的比較。分段計時需多次讀取時鐘，不能直接把各段加到五輪中位數。

## 五種方法

各字母表最長測點，單位為 ns／unbordered word output。越低越快。

{times(last)}

![五法全圖](figures/five_methods.png)

[全部測點及各 σ 的五法分段長條圖](all_points.md) · [逐點中位數、最小值、最大值、每輪毫秒數](summary.csv)

## 為什麼 n＝8 會突然變快，到了 9 又可能變慢？

以 σ＝4 為例，先看無分段計時的結果。

{times(df[(df.sigma==4)&df.n.between(7,10)])}

{certificates(df[(df.sigma==4)&df.n.between(7,10)])}

- n＝7 時能使用的最大尾長只有 1。n＝8 時最大尾長升到 2，四個字元才構成半長 2 的平方。此時半長上限是 3，根層要排除的半長從 4 開始，候選範圍為空。所以末兩字以外前綴相同的轉移都能修補，子層失敗時也能使用根層。
- n＝9 時半長上限變為 4，根層必須檢查半長 4，認證可能失敗。加上生成器每個前綴組的第一個代表字仍需重算，完整重算的比例就會改變。
- n＝4、8、16 都有類似的尺度切換。二元 Lyndon 字的最後一位固定為 1，因此最後一位能變動的同組轉移不存在，二元最早在尾長 2 時有機會重用。
- Nielsen 偶數長度一次插入兩個字元，奇數長度最後插入一個。建立完整字串的成本也會隨長度改變。圖中的每一點都實際測過。

對照同一批字的新版分段耗時，數字包含計時開銷。

{phases(fp[(fp.sigma==4)&fp.n.between(7,10)])}

## 認證成功不等於修補一次

以下把每個測點各算一次。每種演算法共表示 {df.outputs.sum():,} 個答案。新版在 {df.lyndon.sum():,} 個代表字上共嘗試 {df.attempts.sum():,} 次認證，其中 {df.successes.sum():,} 次成功（含 {df.trivial.sum():,} 次半長範圍為空），另有 {df.attempts.sum()-df.successes.sum():,} 次失敗。排除空範圍後，通過率為 {100*(df.successes.sum()-df.trivial.sum())/(df.attempts.sum()-df.trivial.sum()):.2f}%。

實際修補 {df.patch.sum():,} 次，佔代表字的 {100*df.patch.sum()/df.lyndon.sum():.2f}%，其中 {df.blocked_parent.sum():,} 次在子層失敗後使用父層。完整重算 {df.full.sum():,} 次，其中 {df.blocked_full.sum():,} 次因根認證失敗，其餘 {df.first_or_changed.sum():,} 次為首字、沒有合用的共同層或長度不足。原分層 CR 在所有測點都無法放下對數視窗，因此修補 0 次。

{certificates(last)}

一組證書能被多個代表字使用。一次轉移也可能連續通過好幾層，但只修補一次。修補次數計算實際呼叫，包含修補後位元恰巧沒變的情況。免比對只指半長區間為空，沒有把其他候選提前排除的情況算進去。整體修補率按代表字數加權，與把每個測點的百分比平均不同。

[按 σ、n 和層寬 b 查詢認證與修補次數](levels.csv)

## 分段時間

{phases(fp.groupby('sigma').tail(1))}

![完整分層 CR 分段](figures/full_phases.png)

五種方法各自另跑三次完整計時，依總時間選中間的整輪，保留該輪互斥的分段時間。各階段包含讀取時鐘的成本，尤其短操作會受影響。上方排名只用另外五輪無分段計時的結果。圖表四捨五入可能使各段之和略有誤差。

- 新版將初始化、Duval 生成及收尾算入生成。定位包含退出已變更的層，認證包含嘗試後失敗的檢查。完整 CR 或局部修補都包含其內部位元計數，輸出及控制含回呼中的統計及交付。原分層的完整重算也包含其尺寸檢查。
- LZ 額外拆分 SA、分解、跨界、傳播及其他時間。EF + CR 拆分初始化、旋轉、兩種字母順序與位元結算。Nielsen 在最終父字的整批擴展前後讀取時鐘，完整子字串的建構與逐筆交付合計在最終擴展內。
- [分段資料](stages_ns.csv) 的前八項時間從 generation 到 output 互斥。sa 等四欄細分 lz，init 到 finish 細分 CR 的 rebuild。lz_other 和 cr_other 是各自的大段扣掉子段後的餘額，不能再加到大段之上。round 為該測點採用的分段輪次。

## 方法、檢查與解讀限制

1. 完整分層 CR 使用 [FullHierarchy](../../../src/run_structure/cr_full_hierarchy.h)。從不超過 n/4 的最大二次冪往下，每層負責半長從 2b 到 min(4b−1, ⌊(n−1)/2⌋)。每個半長以滑動視窗維護固定位置的不相等對數。對每個 b 組，第一次出現兩字共享前綴的轉移才做認證，離組前快取成功與失敗。不需要從字母表大小估計門檻。最壞單層認證 O(b²)，暴力修補 O(b³)。[理論說明](../../CR_SMALL_N_CERTIFICATES.md)
2. 原分層 CR 使用 IntervalHierarchy 及對數參數。EF + CR 使用已知 Lyndon 的完整 CR。優化 LZ 使用 no-LCP、PSV/NSV stack 與 shared crossing。Nielsen 沿用前次完整枚舉的深度優先中心插入，逐一建立完整字串，避免儲存所有歷史答案。比較的是該 Nielsen 實作，沒有把其他緩衝區重用版本計入。
3. 每次從頭生成至最後的記憶體輸出與計數。四種隱式方法交付代表字和旋轉位元表。Nielsen 逐一交付長度 n 的完整字。編譯器屏障保留這些結果。無磁碟輸出、無隨機起點或 K 筆截斷。演算法輸出介面不同。完整枚舉不表示把隱式輸出全部展開計時。
4. [獨立檢查](check.cpp) 比對直接 border 定義與 CR，另測至 255 個非零位元組的結構化輸入。VM 在計時前重跑檢查。各組另做集合驗證，將結果以固定長度 σ 進位一對一編碼，逐位核對五種方法的集合、重複、每個代表字的輸出數，以及遞迴得到的總答案數和代表字數。驗證輪另記錄認證和重用統計，不在排名計時中讀取逐段時鐘。
5. 固定單一核心，每組五輪依序輪替五法，令每種方法於每個位置各執行一次。短測點在一輪內重複完整遍歷。每輪耗時除以 loops × outputs 再取中位數。驗證輪的次數欄位在原始資料五輪重複，統計只取一次。
6. 短 n 的換序只能說明本次範圍的常數效應。這批測量無法單獨驗證漸近 O(1/n)，也不保證沒有量測的長度會持續領先。

[主程式](bench.cpp) · [量測設定](run.py) · [原始時間](raw.csv) · [第一輪分段](phases.csv) · [補測兩輪](stages/repeats.csv) · [繪圖與核對](analyze.py)
"""
Path('report.md').write_text(text,encoding='utf8')

