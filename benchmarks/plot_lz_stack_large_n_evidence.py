#!/usr/bin/env python3
"""Concrete linked/stack timing bars at the measured large-n points."""
import argparse
import csv
import hashlib
import json
import math
import statistics
from pathlib import Path


def save_csv(path, rows):
    with path.open("w",encoding="utf-8",newline="") as target:
        writer=csv.DictWriter(target,fieldnames=list(rows[0]))
        writer.writeheader()
        writer.writerows(rows)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--input",type=Path,
        default=Path("benchmarks/results/lz_factorial_generated_2026-10-07/raw.csv"))
    parser.add_argument("--output",type=Path,
        default=Path("benchmarks/results/lz_phase_breakdown_2026-10-15/stack_evidence"))
    args=parser.parse_args()
    with args.input.open(encoding="utf-8",newline="") as source:
        rows=list(csv.DictReader(source))
    lookup={(int(r["sigma"]),int(r["n"]),int(r["seed"]),r["method"]):r for r in rows}
    if len(lookup)!=len(rows):
        raise RuntimeError("duplicate source measurements")
    sigmas=sorted({int(r["sigma"]) for r in rows})
    lengths=sorted({int(r["n"]) for r in rows})
    seeds=sorted({int(r["seed"]) for r in rows})
    if any(n<=0 or n&(n-1) for n in lengths):
        raise RuntimeError("plot expects powers-of-two lengths")
    paired,summary=[],[]
    for sigma in sigmas:
        for n in lengths:
            for crossing in ["separate","shared"]:
                linked,stack=("A0-linked","A0-stack") if crossing=="separate" else ("AB-linked","AB-stack")
                group=[]
                for seed in seeds:
                    a,b=lookup[sigma,n,seed,linked],lookup[sigma,n,seed,stack]
                    if (a["outputs"],a["input_hash"],a["checksum"])!=(b["outputs"],b["input_hash"],b["checksum"]):
                        raise RuntimeError("linked/stack inputs or outputs differ")
                    if int(a["outputs"])<=0:
                        raise RuntimeError("no outputs in paired measurement")
                    item=dict(sigma=sigma,n=n,seed=seed,crossing=crossing,linked=linked,stack=stack,
                              outputs=int(a["outputs"]),input_hash=a["input_hash"],checksum=a["checksum"])
                    for metric,column in [("post_sa","factor_postprocess_ns"),("total","total_ns")]:
                        before,after=(int(r[column])/int(r["outputs"])/1000 for r in [a,b])
                        if min(before,after)<=0:
                            raise RuntimeError("invalid timing")
                        item.update({metric+"_linked_us":before,metric+"_stack_us":after,
                                     metric+"_ratio":after/before})
                    paired.append(item)
                    group.append(item)
                agg=dict(sigma=sigma,n=n,crossing=crossing,seeds=len(group))
                for metric in ["post_sa","total"]:
                    before=statistics.mean(r[metric+"_linked_us"] for r in group)
                    after=statistics.mean(r[metric+"_stack_us"] for r in group)
                    ratios=[r[metric+"_ratio"] for r in group]
                    ratio=after/before
                    assert min(ratios)-1e-12<=ratio<=max(ratios)+1e-12
                    agg.update({metric+"_linked_us":before,metric+"_stack_us":after,
                        metric+"_linked_min_seed_us":min(r[metric+"_linked_us"] for r in group),
                        metric+"_linked_max_seed_us":max(r[metric+"_linked_us"] for r in group),
                        metric+"_stack_min_seed_us":min(r[metric+"_stack_us"] for r in group),
                        metric+"_stack_max_seed_us":max(r[metric+"_stack_us"] for r in group),
                        metric+"_ratio":ratio,metric+"_min_seed_ratio":min(ratios),
                        metric+"_max_seed_ratio":max(ratios),metric+"_saved_pct":100*(1-ratio)})
                summary.append(agg)
    large=[r for r in paired if r["n"]>=2**18]
    if not large:
        raise RuntimeError("no large-n measurements")
    wins={m:sum(r[m+"_ratio"]<1 for r in large) for m in ["post_sa","total"]}
    if not all(value==len(large) for value in wins.values()):
        raise RuntimeError("data does not support the proposed all-large-n-pairs claim")
    args.output.mkdir(parents=True,exist_ok=True)
    save_csv(args.output/"paired_observations.csv",paired)
    save_csv(args.output/"summary.csv",summary)
    evidence=dict(source=str(args.input.resolve()),source_sha256=hashlib.sha256(args.input.read_bytes()).hexdigest(),
        measurement_date="2026-10-07",analysis_date="2026-10-15",sigmas=sigmas,
        lengths=lengths,seeds=seeds,large_n_lengths=sorted({r["n"] for r in large}),
        crossing_modes=["separate","shared"],large_n_pairs=len(large),large_n_stack_wins=wins,
        aggregation="mean microseconds per implicit output; normalize each seed by exact outputs first",
        uncertainty="per-method seed time min/max, not confidence intervals",
        scope="sampled random Lyndon workload on this machine; not all strings or all large lengths")
    (args.output/"evidence.json").write_text(json.dumps(evidence,indent=2),encoding="utf-8")
    plot(args.output,summary,sigmas,lengths,len(seeds),len(large))
    note=["# 大 n 測點：stack 對 linked 的直接證據", "",
          "固定 crossing 模式後，只替換 linked／stack parser。同 seed 的輸入 hash、實際輸出個數與輸出 checksum 全部一致。", "",
          "圖的縱軸是 μs / implicit output word，並列 linked 與 stack 的實際時間，每根柱頂直接列出時間數字；沒有時間比值折線。"
          "每個 seed 以實際輸出數正規化後，取三個 seeds 的算術平均。誤差線是各方法逐 seed 時間的 min/max，不是信賴區間。"
          "左欄 post-SA 不含 SA；右欄總時間是另外的非 profiling 測量，包含生成。", "",
          f"已測大 n 為 {[f'2^{n.bit_length()-1}' for n in evidence['large_n_lengths']]}。"
          f"四個 σ、兩種 crossing、四個長度、三個 seeds 共 {len(large)} 組配對；"
          "post-SA 分解與總時間都在每一組配對中由 stack 勝出。", "",
          "這張圖只呈現已測的四個大 n；不表示 stack 在所有 n 都勝出，也不表示優勢隨 n 單調增加。"
          "只對本機與這組取樣工作負載下已測的點成立，不是任意字串／任意大 n 的保證。", "",
          "![linked vs stack actual time](stack_large_n_times.png)", "",
          "原始測量日期 2026-10-07；本次僅重新整理、製圖，沒有重測。", ""]
    (args.output/"report.md").write_text("\n".join(note),encoding="utf-8")
    print(f"VERIFIED: {len(paired)} matched observations; large-n {wins} of {len(large)}")
    print(args.output/"stack_large_n_times.png")


def plot(output,summary,sigmas,lengths,seed_count,large_pairs):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    from matplotlib.patches import Patch

    blue,orange="#3478ad","#e58b31"
    large_lengths=[n for n in lengths if n>=2**18]
    keyed={(r["sigma"],r["n"],r["crossing"]):r for r in summary}
    variants=[("separate","linked","A0-linked",blue,None),
              ("separate","stack","A0-stack",orange,None),
              ("shared","linked","AB-linked",blue,"///"),
              ("shared","stack","AB-stack",orange,"///")]
    fig,axes=plt.subplots(len(sigmas),2,figsize=(15.5,3.25*len(sigmas)+1.3),squeeze=False)
    for row,sigma in enumerate(sigmas):
        for col,metric in enumerate(["post_sa","total"]):
            ax=axes[row,col]
            upper_bounds=[]
            for i,(crossing,method,label,color,hatch) in enumerate(variants):
                selected=[keyed[sigma,n,crossing] for n in large_lengths]
                values=[r[metric+"_"+method+"_us"] for r in selected]
                lower=[r[metric+"_"+method+"_min_seed_us"] for r in selected]
                upper=[r[metric+"_"+method+"_max_seed_us"] for r in selected]
                positions=[j+(i-1.5)*.19 for j in range(len(large_lengths))]
                upper_bounds.extend(upper)
                ax.bar(positions,values,width=.18,color=color,hatch=hatch,
                       edgecolor="#333333" if hatch else color,linewidth=.35,
                       yerr=[[v-lo for v,lo in zip(values,lower)],[hi-v for v,hi in zip(values,upper)]],
                       error_kw=dict(elinewidth=.8,capsize=2,alpha=.65),label=label)
                for x,value,hi in zip(positions,values,upper):
                    ax.annotate(f"{value:.4f}",(x,max(value,hi)),xytext=(0,4),textcoords="offset points",
                                ha="center",va="bottom",rotation=90,fontsize=9)
            ax.set_ylim(0,max(upper_bounds)*1.48)
            ax.set_xticks(range(len(large_lengths)),[f"$2^{{{n.bit_length()-1}}}$" for n in large_lengths])
            ax.set_xlabel("word length n")
            ax.set_ylabel("microseconds / implicit output word")
            title="Post-SA factorization (SA excluded)" if metric=="post_sa" else "Whole pipeline (generation included)"
            ax.set_title(f"sigma = {sigma}: {title}",fontsize=12)
            ax.grid(axis="y",alpha=.2)
            ax.set_axisbelow(True)
    handles=[Patch(facecolor=color,hatch=hatch,edgecolor="#333333" if hatch else color,
                   linewidth=.35,label=label+" (B off)" if crossing=="separate" else label+" (B on)")
             for crossing,method,label,color,hatch in variants]
    fig.suptitle("Linked list vs stack: actual times at the measured large-n points",fontsize=17,y=.997)
    fig.legend(handles=handles,loc="upper center",bbox_to_anchor=(.5,.975),ncol=4,frameon=False,fontsize=10)
    fig.text(.5,.025,f"Each bar: mean of {seed_count} seeds, normalized by exact implicit outputs. "
             "Whiskers: seed min/max, not confidence intervals. Data: 2026-10-07.",ha="center",fontsize=9)
    fig.text(.5,.008,f"Fixed crossing mode: stack is faster in all {large_pairs}/{large_pairs} large-n seed pairs for both metrics. "
             "Only the tested lengths/workload are claimed.",ha="center",fontsize=9)
    fig.tight_layout(rect=(0,.045,1,.945),h_pad=2.0,w_pad=2.5)
    fig.savefig(output/"stack_large_n_times.png",dpi=180)
    fig.savefig(output/"stack_large_n_times.svg")
    plt.close(fig)


if __name__=="__main__":
    main()
