#!/usr/bin/env python3
"""Post-measurement interpretation only; does not alter raw rows or frozen sources."""
import argparse
import csv
import hashlib
import json
import statistics as st
import time
import zipfile
from pathlib import Path

METHODS=['00','01','10','11']
COLORS={'00':'#3274a1','01':'#79b6d2','10':'#9a68b0','11':'#1a9c72'}

def sha(path): return hashlib.sha256(path.read_bytes()).hexdigest()
def read(path): return list(csv.DictReader(path.open(encoding='utf-8')))
def number(r,field): return float(r[field])

def plot_matrix(root,summary,n):
    import matplotlib
    matplotlib.use('Agg')
    import matplotlib.pyplot as plt
    d={(int(r['sigma']),r['method']):r for r in summary if int(r['n'])==n}
    sigmas=sorted({s for s,m in d})
    fig,axes=plt.subplots(1,2,figsize=(19,7.5)); width=.19
    for ax,field,title in [(axes[0],'total_us','Uninstrumented total (generation included)'),
                           (axes[1],'coarse_crossing_us','Crossing only (separate coarse profile)')]:
        for j,method in enumerate(METHODS):
            xs=[i+(j-1.5)*width for i in range(len(sigmas))]
            ys=[number(d[s,method],field) for s in sigmas]
            ax.bar(xs,ys,width,color=COLORS[method],label=method)
            for x,y in zip(xs,ys): ax.text(x,y,f'{y:.3f}',rotation=45,ha='left',va='bottom',fontsize=8)
        ax.set_xticks(range(len(sigmas)),[str(s) for s in sigmas]); ax.set_xlabel('Alphabet size (sigma)')
        ax.set_ylabel('microseconds / implicit output word'); ax.set_title(title,fontsize=12)
        ax.grid(axis='y',alpha=.2); ax.set_axisbelow(True); ax.set_ylim(0,ax.get_ylim()[1]*1.25)
    fig.suptitle(f'Complete 2 x 2 crossing ablation | n=2^{n.bit_length()-1} ({n:,})',fontsize=16)
    fig.legend(*axes[0].get_legend_handles_labels(),loc='upper center',bbox_to_anchor=(.5,.94),ncol=4,frameon=False)
    fig.text(.5,.035,'00 = shared tables | 01 = cap only | 10 = demand only | 11 = demand + cap. Three-seed means; actual K is identical across methods.',ha='center',fontsize=11)
    fig.tight_layout(rect=(0,.07,1,.87)); fig.savefig(root/'full_factorial_largest_n.png',dpi=150); plt.close(fig)

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--root',type=Path,default=Path('benchmarks/results/crossing_demand_verified_2026-10-16'))
    p.add_argument('--stress',type=Path,default=Path('benchmarks/results/crossing_demand_stress_verified_2026-10-16'))
    a=p.parse_args(); root=a.root
    summary=read(root/'summary.csv'); raw=read(root/'raw.csv')
    comparison=read(root/'comparisons.csv'); edges=read(root/'conditional_effects.csv')
    n=max(int(r['n']) for r in summary); sigmas=sorted({int(r['sigma']) for r in summary})
    d={(int(r['sigma']),int(r['n']),r['method']):r for r in summary}
    plot_matrix(root,summary,n)
    lines=['# 按需 crossing：演算法、正確性與完整實驗結論','',
        '分支：`codex/crossing-algorithm-redesign`。全部時間單位為 **μs／實際 implicit output word**。',
        '原 AB-stack 是已採用 lazy stack parsing＋shared crossing 的參考版，不是最早的 00 LZ。',
        '本報告中的 00/01/10/11 是新的 D/C 二因子矩陣，不是歷史上 parsing/crossing 的 A/B 命名。','',
        '這是抽樣 primitive Lyndon parent、掃完其 n 個 rotation 的 implicit enumeration；不是窮舉全部 σⁿ 字串。',
        '分母是實際 unbordered rotation 數 K，不是 parent 數，也不是直接以 n 代替。','',
        '## 方法改了什麼','',
        '舊 shared crossing：先完整建立四組 LP/LS → 掃描候選 → 回報 witness。',
        '新 demand crossing：以可證明的上界選出需要的 period → 僅做必要的字元比較 → 回報完全相同的 witness；難例退回舊表。','',
        '關鍵不是增加更複雜的索引，而是移除不必存在的中間陣列與相依掃描。',
        '若 LP_text[1] ≤ a−1，則 i≥2 時 LP_text[i] = min(LCP(right,T[i:]),a−i)。',
        '因此可直接跳到需要的位置，不必從 i=0 掃到它。b<a 時條件自動成立；其餘先驗證，失敗就回舊表。',
        '另外，2p>a+b 的候選不可能形成 crossing；獨立的 cap 因子再排除 p>n/2。','',
        '| 方法 | D: demand | C: period cap |',
        '|---|---|---|','| 00 | off | off |','| 01 | off | on |','| 10 | on | off |','| 11 | on | on |','',
        '## 最大 n 的實際時間','',
        f'n = 2^{n.bit_length()-1} = {n:,}；三個 uniform seed 的平均。百分比各自使用同一欄的 before 作分母。','',
        '| σ | 原 AB-stack total | 00 total | 01 total | 10 total | 11 total | 原 AB-stack→11 省時 |',
        '|---:|---:|---:|---:|---:|---:|---:|']
    for sigma in sigmas:
        row={m:d[sigma,n,m] for m in ['base']+METHODS}
        vals=[number(row[m],'total_us') for m in ['base']+METHODS]
        lines.append('| '+str(sigma)+' | '+' | '.join(f'{v:.6f}' for v in vals)+f' | {100*(vals[0]-vals[-1])/vals[0]:.2f}% |')
    lines+=['','### Crossing 分段，使用獨立 coarse pass','',
        '| σ | 00 crossing | 01 crossing | 10 crossing | 11 crossing | 00→11 省時 |',
        '|---:|---:|---:|---:|---:|---:|']
    for sigma in sigmas:
        vals=[number(d[sigma,n,m],'coarse_crossing_us') for m in METHODS]
        lines.append('| '+str(sigma)+' | '+' | '.join(f'{v:.6f}' for v in vals)+f' | {100*(vals[0]-vals[-1])/vals[0]:.2f}% |')
    if (root/'selection_provenance.csv').exists():
        assembly=json.loads((root/'manifest.json').read_text(encoding='utf-8'))['assembly']
        diagnostic=json.loads((root/'timing_diagnostics.json').read_text(encoding='utf-8'))
        lines+=['','## 負載波動與整組補測','',
            '主量測在第 476 筆起出現共用生成/SA 階段變慢，系統總 CPU 當時約 42–60%，因此暫停。',
            '第一步先保留前 475 筆，整組重測 σ=8、n=2²⁴、seed=20470474 的五種設定，',
            '再補齊 σ=16/26/52、n=2²⁴ 的三個 seed。',
            f"第二步依使用者要求，對任一方法三次重複 max/min > {assembly['quality_threshold']:.2f} 的整組輸入再測一次，共 {assembly['quality_rerun_groups']} 組，所有方法一律取新一批，不挑較快一批。",
            f"正式資料共 525 筆，其中 {assembly['accepted_primary_rows']} 筆沿用主量測，其餘來源逐筆可查；{assembly['excluded_records']} 筆被替代紀錄完整保留。",
            '不是逐方法挑最快，也不是從多次重測挑最低值；每一個被替換的輸入區塊五種設定一起取新一批。',
            '原始 481 筆完整保留在 measurement_sources/primary_interrupted/raw.csv；負載事件替換的六筆含未完成下一組的第一筆。',
            '[每筆來源](selection_provenance.csv) · [所有被替代紀錄](superseded_rows.csv) · [重測前後時間](remeasurement_comparison.csv)。',
            'σ=8 單獨補測的循環執行順序與原批次不同；quality rerun 使用原來的 seed-index 次序。各批次原始順序及 manifest 都有保留。',
            f"一次性補測後仍有 {diagnostic['rows_above_1p25']} 筆 max/min > 1.25，保留並揭露，不持續重測到取得較快的結果；整體 repeat max/min 中位數為 {diagnostic['median_repeat_max_min']:.3f}。",'']
    lines+=['',
        '總時間與分段是不同趟量測，不能把分段差值直接加成未插樁的總時間差。',
        '分段圖含 generation/backend/scan 與 backend residual；輸入析構、外層迴圈等未單獨細分，直接總時間仍包含它們。','',
        'uniform 的 coarse_* 欄位是三個 seed 平均；detail_* 僅來自預先指定的第一個 seed，不能當成三-seed 平均或與 coarse 混加。',
        'summary.csv 的 seeds 欄描述整組輸入設定；detail 的實際 seed 清單以 manifest.json 為準。','',
        '## 為什麼需要完整四組','',
        '01 仍建立完整四表，cap 只縮短候選迴圈；11 在查詢前就知道哪些 period 不需要，因此連匹配工作也一併移除。',
        '這是必須保留 00、01、10、11，而不能只比較 00 與 11 的原因。',
        '[條件式效果](conditional_effects.csv) 分別保留 D|C=0、D|C=1、C|D=0、C|D=1；',
        '[主效應及交互作用](factorial_effects.csv) 使用絕對時間差，不將不同分母的百分比直接相加。','',
        '## 工作量證據','',
        '以下固定 σ=2、最大 n、第一個 seed，確保工作量比較是同一個 parent。',
        'direct comparisons 只計受預算限制的直接比較；不包含 KMP fallback、SA 或 parsing 的比較。',
        'table entries 是 LP/LS 邏輯輸出項目數，不等於硬體寫入次數。','',
        '本實驗全部 parent 為 primitive，必有 unbordered rotation，coverage 不會提前 complete，因此建表計數會完整執行。',
        '若另測非 primitive 並提前停止，預先登記的 table-entry counter 應視為上界，而非每個項目都已寫完。','',
        '| method | boundaries | direct comparisons | table entries | fallback boundaries | crossing witnesses stored | propagated witnesses |',
        '|---|---:|---:|---:|---:|---:|---:|']
    first_seed=min(int(r['seed']) for r in raw)
    for r in sorted(raw,key=lambda r:METHODS.index(r['method']) if r['method'] in METHODS else -1):
        if int(r['sigma'])==2 and int(r['n'])==n and int(r['seed'])==first_seed and r['method'] in METHODS:
            values=[int(r[f]) for f in ['count_boundaries','count_character_comparisons','count_table_entries']]
            values += [int(r['count_left_fallbacks'])+int(r['count_right_fallbacks'])]
            values += [int(r[f]) for f in ['count_cross_stored','count_prop_stored']]
            lines.append('| '+r['method']+' | '+' | '.join(f'{v:,}' for v in values)+' |')
    lines+=['','## 正確性與最壞情況','',
        'Release 與啟用 libc++ 邊界檢查的版本各 104 項測試成功。',
        '測試不只檢查輸出數：直接比較每個 crossing witness 的順序、start/end/period；',
        '包含 exhaustive binary/ternary 切分、所有相關 cap、不同預算、部分回報後 fallback、週期與擾動字串，以及大型多 σ 輸入。',
        '小輸入另用獨立 KMP 逐 rotation 核對。正式量測也要求所有方法 K、input hash、output checksum 一致，且四組的 stored/propagated witness 數一致。','',
        '每個邊界的直接比較最多 8(a+b)，最多一次 fallback；比較、建表、候選枚舉的核心工作為 O(a+b)，不是無界暴力的 O((a+b)²)。',
        '所有 LZ 視窗滿足 Σ(a+b)≤4N，N=2n+1，因此直接嘗試比較總數≤32N；fallback 的線性工作另計。',
        '這個線性界限只針對 crossing 計算核心，不把 Reporter 的 coverage/DSU 成本或 LZ propagation 偷算成常數。',
        '新法不改那兩部分，且保留同順序 witness，所以也保留 source-phrase containment 與後續平移的正確性。','',
        '一個特別核對的例子：left=`aaa`、right=`aaaaa`。舊 LP_text[2] 是 3，',
        '既不是完整 LCP 的 5，也不是直接截到 a−i 後的 1。若不檢查初始 Z-box 就換公式，端點會改變。',
        '新法在此發現 LP_text[1]≥a，直接退回舊表，保留原本 period=1 的 witness `(0,5,1)`。','',
        '## 難例與適用範圍','']
    stress=[]
    if (a.stress/'summary.csv').exists():
        stress=read(a.stress/'summary.csv')
        by={}
        for r in stress:
            if int(r['n'])==n: by.setdefault((r['family'],int(r['sigma'])),{})[r['method']]=r
        lines+=['以下是獨立 stress 量測，不與 uniform 平均混合。固定族的單一 seed 是一個固定 instance，不宣稱三個獨立樣本。',
            '採用 Fibonacci、1% 擾動的近週期字串、almost-unary；不使用命名不精確的舊 thue_morse generator。',
            'almost-unary 的 K 實測是 2，不是 n；每 output 數值很大是因為分母很小。','',
            '| family | σ | AB-stack total | 00 total | 11 total | 11/00 | 00 crossing | 11 crossing | actual K |',
            '|---|---:|---:|---:|---:|---:|---:|---:|---:|']
        for (family,sigma),g in sorted(by.items()):
            b,c,t=g['base'],g['00'],g['11']; bt,ct,tt=number(b,'total_us'),number(c,'total_us'),number(t,'total_us')
            lines.append(f"| {family} | {sigma} | {bt:.6f} | {ct:.6f} | {tt:.6f} | {tt/ct:.3f}× | {number(c,'coarse_crossing_us'):.6f} | {number(t,'coarse_crossing_us'):.6f} | {int(t['outputs_min']):,} |")
        lines+=['',
            '00 與 base 的差別不是本次 D/C 因子的效果；若 11 只勝過 base、卻沒有勝過 00，就不能把那個差距當成 demand crossing 的收益。']
        stress_manifest=json.loads((a.stress/'manifest.json').read_text(encoding='utf-8'))
        if 'assembly' in stress_manifest:
            info=stress_manifest['assembly']
            lines.append(f"Stress 也套用一次性的 max/min > {info['quality_threshold']:.2f} 整組補測：{info['quality_rerun_groups']} 組輸入、{info['superseded_rows']} 筆替換；原資料保留在該資料集的 measurement_sources。")
    lines+=['',
        '有界 fallback 保證不出現未受控的平方比較，但不保證每種字串都比原法快；失敗前已做的比較仍有成本。',
        '本版本維持 opt-in，不改 Auto，也不以 random 測點推論所有輸入都更快。','',
        '## 證據與重現','',
        '[全部原始資料](raw.csv) · [每個 n/σ/方法的所有分段](summary.csv) · [完整表格與逐點圖](report.md)',
        '· [四組大 n 圖](full_factorial_largest_n.png) · [總時間趨勢](trend.png) · [全部圖 ZIP](figures.zip)',
        '· [驗證紀錄](validation.json) · [完整 source snapshot](source_snapshot.zip)。','',
        '所有原始 raw rows、seed、repeat spread 都保留；負載波動的整組替換規則與排除紀錄另列，沒有只挑選對新法有利的方法數據。',
        '這是本地設計的精確 hybrid 實作，未宣稱文獻新穎性。初版 streaming prototype 的未完成測量已另存，未混入本資料。','']
    (root/'findings.md').write_text('\n'.join(lines),encoding='utf-8')
    with zipfile.ZipFile(root/'figures.zip','w',zipfile.ZIP_DEFLATED) as z:
        for f in sorted(root.rglob('*.png')): z.write(f,f.relative_to(root))
    meta=dict(generated=time.strftime('%Y-%m-%d %H:%M:%S'),script_sha256=sha(Path(__file__)),
              raw_sha256=sha(root/'raw.csv'),stress_raw_sha256=sha(a.stress/'raw.csv') if stress else None,
              findings_sha256=sha(root/'findings.md'),figure_sha256=sha(root/'full_factorial_largest_n.png'))
    (root/'interpretation_provenance.json').write_text(json.dumps(meta,indent=2),encoding='utf-8')
    print(root/'findings.md')

if __name__=='__main__': main()
