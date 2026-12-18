#!/usr/bin/env python3
"""Analyze disjoint phases and complete six-way LZ ablations; no Nielsen data."""
import argparse
import csv
import hashlib
import json
import math
import statistics
from pathlib import Path

METHODS = ["00", "0B", "A0-linked", "AB-linked", "A0-stack", "AB-stack"]
STAGES = ["generation", "reset", "doubled", "coverage", "sa", "factor",
          "bucket", "crossing", "propagation", "finish", "scan"]
SUBSTAGES = ["plcp", "lcp", "lpf_greedy", "psv_nsv", "lazy_phrase", "parser_bookkeeping"]
GROUPS = {
    "Generation": ["generation"],
    "Buffer setup": ["reset", "doubled", "coverage", "bucket"],
    "SA": ["sa"],
    "Post-SA factorization": ["factor"],
    "Crossing": ["crossing"],
    "Propagation": ["propagation"],
    "Indicator + scan": ["finish", "scan"],
}
# Keep B fixed when measuring A, and A fixed when measuring B.
PAIRS = [
    ("A-linked / B0", "00", "A0-linked", "factor"),
    ("A-linked / B1", "0B", "AB-linked", "factor"),
    ("A-stack / B0", "00", "A0-stack", "factor"),
    ("A-stack / B1", "0B", "AB-stack", "factor"),
    ("B / original", "00", "0B", "crossing"),
    ("B / linked", "A0-linked", "AB-linked", "crossing"),
    ("B / stack", "A0-stack", "AB-stack", "crossing"),
    ("stack / B0", "A0-linked", "A0-stack", "psv_nsv"),
    ("stack / B1", "AB-linked", "AB-stack", "psv_nsv"),
    ("AB-linked", "00", "AB-linked", "factor"),
    ("AB-stack", "00", "AB-stack", "factor"),
]


def read_csv(path):
    with path.open(encoding="utf-8", newline="") as source:
        return list(csv.DictReader(source))


def save_csv(path, rows):
    with path.open("w", encoding="utf-8", newline="") as target:
        writer = csv.DictWriter(target, fieldnames=list(rows[0]))
        writer.writeheader()
        writer.writerows(rows)


def phases_ns(row):
    phases = {name: int(row[name + "_ns"]) for name in STAGES if name != "factor"}
    phases["factor"] = sum(int(row[name]) for name in
                           ["plcp_ns", "lcp_ns", "factor_postprocess_ns"])
    sub = dict.fromkeys(SUBSTAGES, 0)
    if row["method"] in ("00", "0B"):
        assert int(row["candidate_ns"]) == int(row["phrase_ns"]) == 0
        sub.update(plcp=int(row["plcp_ns"]), lcp=int(row["lcp_ns"]),
                   lpf_greedy=int(row["factor_postprocess_ns"]))
    else:
        assert int(row["plcp_ns"]) == int(row["lcp_ns"]) == 0
        sub.update(psv_nsv=int(row["candidate_ns"]), lazy_phrase=int(row["phrase_ns"]),
                   parser_bookkeeping=int(row["factor_postprocess_ns"]) -
                   int(row["candidate_ns"]) - int(row["phrase_ns"]))
    assert all(x >= 0 for x in list(phases.values()) + list(sub.values()))
    assert sum(sub.values()) == phases["factor"]
    return phases, sub


def pct_saved(before, after):
    return 100 * (before - after) / before if before > 0 else None


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--input", type=Path,
                        default=Path("benchmarks/results/lz_factorial_generated_2026-10-07"))
    parser.add_argument("--output", type=Path,
                        default=Path("benchmarks/results/lz_phase_breakdown_2026-10-15"))
    parser.add_argument("--per-point-only",action="store_true",
                        help="Generate per-point figures without rewriting existing overview PNGs")
    parser.add_argument("--factor-only",action="store_true",
                        help="Generate only the post-SA subphase panel for every (n, sigma)")
    parser.add_argument("--stages-only",action="store_true",
                        help="Generate only disjoint stage times for every (n, sigma)")
    args = parser.parse_args()
    if sum([args.factor_only, args.per_point_only, args.stages_only]) > 1:
        parser.error("choose only one of --factor-only, --per-point-only, --stages-only")
    raw_path = args.input / "raw.csv"
    rows = read_csv(raw_path)
    manifest = json.loads((args.input / "completion.json").read_text(encoding="utf-8"))
    sigmas, powers, seeds = (manifest[x] for x in ("sigmas", "powers", "seeds"))
    expected = {(s, 2**p, z, m) for s in sigmas for p in powers for z in seeds for m in METHODS}
    lookup = {(int(r["sigma"]), int(r["n"]), int(r["seed"]), r["method"]): r for r in rows}
    if len(lookup) != len(rows) or set(lookup) != expected:
        raise RuntimeError("incomplete or duplicate six-way phase data")
    normalized = {}
    for sigma in sigmas:
        for power in powers:
            n = 2**power
            for seed in seeds:
                group = [lookup[sigma, n, seed, m] for m in METHODS]
                if len({(r["outputs"], r["checksum"], r["input_hash"]) for r in group}) != 1:
                    raise RuntimeError("same-seed LZ inputs or outputs disagree")
                for row in group:
                    phase, sub = phases_ns(row)
                    divisor = int(row["outputs"]) * 1000
                    if divisor <= 0:
                        raise RuntimeError("empty output denominator")
                    normalized[sigma, n, seed, row["method"]] = {
                        **{p: value/divisor for p, value in phase.items()},
                        **{p: value/divisor for p, value in sub.items()},
                        "profile_sum": sum(phase.values())/divisor,
                        "parsing": (phase["sa"]+phase["factor"])/divisor,
                        "total": int(row["total_ns"])/divisor,
                    }

    # Arithmetic means preserve the additive relationship of disjoint phases.
    # Normalize each seed by its own exact output count before averaging.
    means = {}
    phase_rows, sub_rows, totals = [], [], []
    for sigma in sigmas:
        for power in powers:
            n = 2**power
            for method in METHODS:
                group = [normalized[sigma, n, z, method] for z in seeds]
                values = {key: statistics.mean(r[key] for r in group) for key in group[0]}
                assert math.isclose(sum(values[p] for p in STAGES), values["profile_sum"], rel_tol=1e-12)
                means[sigma,n,method] = values
                common = dict(sigma=sigma,n=n,power=power,method=method,seeds=len(seeds))
                totals.append(dict(**common, total_us=values["total"],
                    parsing_including_sa_us=values["parsing"],
                    profiled_phase_sum_us=values["profile_sum"],
                    min_seed_total_us=min(r["total"] for r in group),
                    max_seed_total_us=max(r["total"] for r in group)))
                for phase in STAGES:
                    phase_rows.append(dict(**common,phase=phase,mean_us=values[phase],
                        min_seed_us=min(r[phase] for r in group),
                        max_seed_us=max(r[phase] for r in group),
                        share_of_profiled_phases_pct=100*values[phase]/values["profile_sum"]))
                for phase in SUBSTAGES:
                    sub_rows.append(dict(**common,phase=phase,mean_us=values[phase],
                        share_of_factor_pct=100*values[phase]/values["factor"]))

    if args.factor_only:
        factor_only_plots(args.output,means,sigmas,powers)
        return
    if args.stages_only:
        disjoint_stage_plots(args.output,means,sigmas,powers,raw_path)
        return

    effects, full_effects, highlights = [], [], []
    for sigma in sigmas:
        for power in powers:
            n = 2**power
            for label, before, after, target in PAIRS:
                a,b = means[sigma,n,before],means[sigma,n,after]
                item = dict(sigma=sigma,n=n,power=power,comparison=label,before=before,after=after,
                    target_phase=target,phase_before_us=a[target],phase_after_us=b[target],
                    phase_saved_us=a[target]-b[target],phase_saved_pct=pct_saved(a[target],b[target]),
                    phase_contribution_pp=100*(a[target]-b[target])/a["profile_sum"],
                    parsing_with_sa_before_us=a["parsing"],parsing_with_sa_after_us=b["parsing"],
                    parsing_with_sa_saved_pct=pct_saved(a["parsing"],b["parsing"]),
                    total_before_us=a["total"],total_after_us=b["total"],
                    total_saved_us=a["total"]-b["total"],total_saved_pct=pct_saved(a["total"],b["total"]),
                    profiled_sum_saved_pct=pct_saved(a["profile_sum"],b["profile_sum"]))
                effects.append(item)
                if power == max(powers):
                    highlights.append(item)
                for phase in STAGES:
                    # All stage deltas are paired on the same seeds and outputs.
                    deltas = [normalized[sigma,n,z,before][phase] -
                              normalized[sigma,n,z,after][phase] for z in seeds]
                    full_effects.append(dict(sigma=sigma,n=n,power=power,comparison=label,
                        before=before,after=after,phase=phase,before_us=a[phase],after_us=b[phase],
                        saved_us=statistics.mean(deltas),saved_phase_pct=pct_saved(a[phase],b[phase]),
                        contribution_pp=100*statistics.mean(deltas)/a["profile_sum"],
                        min_seed_saved_us=min(deltas),max_seed_saved_us=max(deltas)))
                contribution_sum = sum(100*(a[p]-b[p])/a["profile_sum"] for p in STAGES)
                assert math.isclose(contribution_sum,item["profiled_sum_saved_pct"],abs_tol=1e-9)

    args.output.mkdir(parents=True,exist_ok=True)
    for filename, table in [("phase_times.csv",phase_rows),("factor_subphases.csv",sub_rows),
                            ("totals.csv",totals),("optimization_effects.csv",effects),
                            ("all_stage_effects.csv",full_effects)]:
        save_csv(args.output/filename,table)
    write_report(args.output, means, highlights, full_effects, sigmas, powers, len(rows))
    if not args.per_point_only:
        plots(args.output, means, effects, sigmas, powers)
    per_point_plots(args.output, means, effects, sigmas, powers)
    metadata = dict(analyzed_on="2026-10-15",measurement_date="2026-10-07",
        source_raw=str(raw_path.resolve()),source_sha256=hashlib.sha256(raw_path.read_bytes()).hexdigest(),
        rows=len(rows),sigmas=sigmas,powers=powers,seeds=seeds,
        per_point_figures=len(sigmas)*len(powers),
        aggregation="mean of per-seed microseconds per exact implicit output; not the old seed median",
        phase_denominator="same-stage before time",contribution_denominator="before sum of disjoint profiled phases",
        total_denominator="separately unprofiled before total",includes_nielsen=False,
        checks="exact grid; same-seed input/count/checksum; nonnegative nested residuals; additive phase/subphase shares")
    (args.output/"analysis_manifest.json").write_text(json.dumps(metadata,indent=2),encoding="utf-8")
    print(f"VERIFIED {len(rows)} raw measurements, {len(phase_rows)} phase rows, {len(full_effects)} phase effects")
    for sigma in sigmas:
        chosen = {r["comparison"]:r for r in highlights if r["sigma"]==sigma}
        print(f"sigma={sigma}: factor linked {chosen['A-linked / B0']['phase_saved_pct']:.2f}%; "
              f"factor stack {chosen['A-stack / B0']['phase_saved_pct']:.2f}%; "
              f"crossing B {chosen['B / original']['phase_saved_pct']:.2f}%; "
              f"AB-stack total {chosen['AB-stack']['total_saved_pct']:.2f}%")
    print(args.output/"report.md")


def write_report(output, means, highlights, full_effects, sigmas, powers, count):
    text = ["# 六種 LZ 組合：分段實測與優化比例", "",
        "分析日期：2026-10-15；原始測量日期：2026-10-07。這次重新分析既有分段實測，不是新一輪計時，沒有 Nielsen。", "",
        f"資料包含 {count} 筆：σ={sigmas}，n=" + ", ".join(f"2^{p}" for p in powers) +
        "，每點三個 seeds、每 seed 三次非 profiling 總時間測量及一次獨立 profiling pass。", "",
        "## 分母與彙整方式", "",
        "所有時間都是 μs / implicit output word。每個 seed 先以其實際 accepted output 數正規化，再取三個 seeds 的算術平均。"
        "舊報告採 seed 中位數；這裡為了讓階段加總與比例可精確核對，使用平均數，因此不能直接混用舊報告的中位數。", "",
        "- 階段減時％ = (同一階段 before − after) / 該階段 before × 100。",
        "- 階段占比％ = 該方法該階段 / 該方法所有互斥分段之和 × 100。",
        "- 階段貢獻 pp = (該階段 before − after) / before 的所有互斥分段之和 × 100。這些 pp 可加總為 profiling 分段和的改善率。",
        "- 實際總減時％ = (非 profiling 總時間 before − after) / 非 profiling 總時間 before × 100。",
        "- 正值表示減時；負值保留，表示該測點變慢或有測量波動。range 是三個 seeds 的範圍，不是信賴區間。", "",
        "總時間與分段時間來自不同 passes；分段和不是完整 wall-clock 總時間，也不包含每個未插樁的區間／釋放成本。"
        "不能把階段貢獻硬加成實際總減時％，也不把兩輪時間差當作某個未量測階段。", "",
        "## 六種組合及階段", "",
        "| 組合 | LZ parsing | Crossing |", "|---|---|---|",
        "| 00 | 原始 PLCP/LCP/LPF | 分開 |", "| 0B | 原始 PLCP/LCP/LPF | 共享 |",
        "| A0-linked | PSV/NSV，linked list | 分開 |", "| AB-linked | PSV/NSV，linked list | 共享 |",
        "| A0-stack | PSV/NSV，KKP3 stack | 分開 |", "| AB-stack | PSV/NSV，KKP3 stack | 共享 |", "",
        "11 個互斥分類：Lyndon generation、scratch reset、doubled text、coverage init、SA、post-SA factorization、"
        "bucket init、crossing、propagation、indicator finish、output scan。圖上僅合併 setup 與 finish/scan 小段；CSV 保留全部 11 段。", "",
        "原版 post-SA factorization = PLCP + LCP + LPF/greedy。新版 = 外層 factor_postprocess；其內再拆 PSV/NSV、"
        "phrase 比較與 bookkeeping 差額。內外兩層不重複相加。A 的公平比較包含整個 post-SA 替代工作，不只比較 LPF 和 PSV/NSV。", "",
        "Bookkeeping 是外層計時減去兩個子段的差額，也含計時開銷，不是額外實作的演算法步驟。"
        "完整 LZ parsing 則是 SA + post-SA factorization，另外列出；不能把 post-SA 的改善率直接宣稱成含 SA 的 parsing 改善率。", "",
        "固定 B 比 A、固定 A 比 B；另比較 linked→stack。SA、生成、propagation 等未直接改動的階段仍列出，不宣稱觀察到的每個小差異都是優化因果。", "",
        "## n = 2^24：目標階段與實際總時間", "",
        "| σ | 比較 | 目標階段 | before μs | after μs | 減少 μs | 階段減時 % | 階段貢獻 pp | 總 before μs | 總 after μs | 總減時 % |",
        "|---:|---|---|---:|---:|---:|---:|---:|---:|---:|---:|"]
    for row in highlights:
        text.append(f"| {row['sigma']} | {row['comparison']} | {row['target_phase']} | " +
                    " | ".join(f"{row[key]:.6f}" if not key.endswith(("pct","pp")) else f"{row[key]:.2f}"
                               for key in ["phase_before_us","phase_after_us","phase_saved_us","phase_saved_pct",
                                           "phase_contribution_pp","total_before_us","total_after_us","total_saved_pct"]) + " |")
    text += ["", "## n = 2^24：包含 SA 的完整 LZ parsing", "",
             "| σ | 比較 | parsing before μs | parsing after μs | parsing 減時 % |",
             "|---:|---|---:|---:|---:|"]
    for row in highlights:
        if not row["comparison"].startswith("A-"):
            continue
        text.append(f"| {row['sigma']} | {row['comparison']} | {row['parsing_with_sa_before_us']:.6f} | "
                    f"{row['parsing_with_sa_after_us']:.6f} | {row['parsing_with_sa_saved_pct']:.2f} |")
    text += ["", "## n = 2^24：00 → AB-stack 的每一段變化", "",
             "SA、生成等未直接改動階段的差異也保留，但不視為修改帶來的必然加速。正貢獻表示節省原本 profiling 預算，負值表示增加。", "",
             "| σ | 階段 | before μs | after μs | 減少 μs | 階段減時 % | 貢獻 pp |",
             "|---:|---|---:|---:|---:|---:|---:|"]
    for row in full_effects:
        if row["power"] != max(powers) or row["comparison"] != "AB-stack":
            continue
        rate = "n.a." if row["saved_phase_pct"] is None else f"{row['saved_phase_pct']:.2f}"
        text.append(f"| {row['sigma']} | {row['phase']} | {row['before_us']:.6f} | {row['after_us']:.6f} | "
                    f"{row['saved_us']:+.6f} | {rate} | {row['contribution_pp']:+.2f} |")
    text += ["", "## n = 2^24：全部階段的實際時間", "",
             "以下時間單位全部是 μs / implicit output word；Σ 是 profiling 的互斥分段和，不是非 profiling 的總時間。", "",
             "| σ | 方法 | 生成 | setup合計 | SA | post-SA factor | crossing | propagation | finish+scan | Σprofile | 真實總時間 |",
             "|---:|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|"]
    largest = 2**max(powers)
    for sigma in sigmas:
        for method in METHODS:
            row = means[sigma,largest,method]
            text.append(f"| {sigma} | {method} | " + " | ".join(
                f"{sum(row[p] for p in parts):.6f}" for parts in GROUPS.values()) +
                f" | {row['profile_sum']:.6f} | {row['total']:.6f} |")
    text += ["", "## n = 2^24：分解內部的實際時間", "",
             "| σ | 方法 | PLCP | LCP | LPF/greedy | PSV/NSV | lazy phrase | bookkeeping | post-SA 合計 |",
             "|---:|---|---:|---:|---:|---:|---:|---:|---:|"]
    for sigma in sigmas:
        for method in METHODS:
            row = means[sigma,largest,method]
            text.append(f"| {sigma} | {method} | " + " | ".join(f"{row[p]:.6f}" for p in SUBSTAGES) +
                        f" | {row['factor']:.6f} |")
    text += ["", "## 檔案", "",
             "- [每個 n、σ 的獨立比較圖](per_point/index.md)：全部 24 張；每張含六種組合的分段時間、分解內部時間、目標階段減時率、實際總時間。",
             "- optimization_ratios.png：四種 σ 的目標階段減時率，完整 n 範圍。",
             "- sigma*_phase_effects.png：A 在 B0/B1、B 在三種 A、stack candidate 與五種組合總改善的完整比較。",
             "- phase_breakdown_n2p24.png：六種方法的階段實際耗時。",
             "- phase_shares_n2p24.png：各方法內部的階段占比，分母為 Σprofile。",
             "- factor_subphases_n2p24.png：原版 PLCP/LCP/LPF 與新版 PSV/NSV/phrase。",
             "- phase_contributions_n2p24.png：AB-linked、AB-stack 各階段對原本 profiling 預算的減時貢獻。",
             "- phase_times.csv：全部 σ、n、方法的 11 段時間與占比。",
             "- all_stage_effects.csv：完整 11 組 before/after 下每一段的變化；優化貢獻保留正負值。",
             "- optimization_effects.csv：目標階段與真實總時間的改善。",
             "- factor_subphases.csv、totals.csv：內部分解與分開量測的總時間。", ""]
    (output/"report.md").write_text("\n".join(text),encoding="utf-8")


def plots(output, means, effects, sigmas, powers):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    from matplotlib.ticker import PercentFormatter

    index = {(r["sigma"],r["power"],r["comparison"]):r for r in effects}
    colors = plt.rcParams["axes.prop_cycle"].by_key()["color"]
    largest = 2**max(powers)
    nrows = math.ceil(len(sigmas)/2)

    def format_trend(ax, title, ylabel):
        ax.set_title(title)
        ax.set_xscale("log",base=2)
        ax.set_xticks([2**p for p in powers],[f"$2^{{{p}}}$" for p in powers])
        ax.set_xlabel("word length n")
        ax.set_ylabel(ylabel)
        ax.axhline(0,color=".5",linewidth=.7)
        ax.grid(alpha=.22)

    def trend(ax,sigma,comparisons,key="phase_saved_pct"):
        for label, title, style in comparisons:
            ax.plot([2**p for p in powers],[index[sigma,p,label][key] for p in powers],
                    marker="o",markersize=4,linestyle=style,label=title)

    overview = [("A-linked / B0","A-linked: post-SA factor","-"),
                ("A-stack / B0","A-stack: post-SA factor","-"),
                ("B / original","B: crossing (original parser)","-"),
                ("stack / B0","linked to stack: candidates","--")]
    fig,axes=plt.subplots(nrows,2,figsize=(13,nrows*4.3),squeeze=False)
    for ax,sigma in zip(axes.flat,sigmas):
        trend(ax,sigma,overview)
        format_trend(ax,f"sigma = {sigma}","time saved within named stage (%)")
    for ax in list(axes.flat)[len(sigmas):]:
        ax.set_visible(False)
    handles,labels=axes.flat[0].get_legend_handles_labels()
    fig.suptitle("LZ stage-specific optimization ratios",y=.995,fontsize=15)
    fig.legend(handles,labels,loc="upper center",bbox_to_anchor=(.5,.96),ncol=2,frameon=False)
    fig.text(.5,.015,"Denominator: the same stage before optimization. Arithmetic means over three seeds. "
             "Measured 2026-10-07; no Nielsen.",ha="center",fontsize=9)
    fig.tight_layout(rect=(0,.04,1,.88))
    fig.savefig(output/"optimization_ratios.png",dpi=180)
    plt.close(fig)

    for sigma in sigmas:
        fig,axes=plt.subplots(2,2,figsize=(14,9.5))
        panels = [
            ("Post-SA factorization: A",[("A-linked / B0","linked / B off","-"),
              ("A-linked / B1","linked / B on","--"),("A-stack / B0","stack / B off","-"),
              ("A-stack / B1","stack / B on","--")],"phase_saved_pct"),
            ("Crossing: B",[("B / original","original parsing","-"),
              ("B / linked","linked parsing","-"),("B / stack","stack parsing","-")],"phase_saved_pct"),
            ("PSV/NSV candidates: linked to stack",[("stack / B0","B off","-"),
              ("stack / B1","B on","--")],"phase_saved_pct"),
            ("Direct unprofiled total: versus 00",[("B / original","0B","-"),
              ("A-linked / B0","A0-linked","-"),("A-stack / B0","A0-stack","-"),
              ("AB-linked","AB-linked","-"),("AB-stack","AB-stack","-")],"total_saved_pct")]
        for ax,(title,comparisons,key) in zip(axes.flat,panels):
            trend(ax,sigma,comparisons,key)
            format_trend(ax,title,"total time saved (%)" if key=="total_saved_pct" else "stage time saved (%)")
            ax.legend(fontsize=9,ncol=2)
        fig.suptitle(f"sigma = {sigma}: complete LZ factorial phase analysis",fontsize=15)
        fig.text(.5,.015,"Positive = faster; negative = slower. Stage and total percentages have explicitly different denominators.",
                 ha="center",fontsize=9)
        fig.tight_layout(rect=(0,.035,1,.96))
        fig.savefig(output/f"sigma{sigma}_phase_effects.png",dpi=170)
        plt.close(fig)

    def bars(filename,share=False,sub=False):
        fig,axes=plt.subplots(nrows,2,figsize=(14,nrows*4.5),squeeze=False)
        cats = {p:[p] for p in SUBSTAGES} if sub else GROUPS
        for ax,sigma in zip(axes.flat,sigmas):
            bottom=[0.0]*len(METHODS)
            for i,(label,parts) in enumerate(cats.items()):
                values=[sum(means[sigma,largest,m][p] for p in parts) for m in METHODS]
                if share:
                    values=[100*v/means[sigma,largest,m]["profile_sum"] for v,m in zip(values,METHODS)]
                ax.bar(range(len(METHODS)),values,bottom=bottom,color=colors[i],label=label.replace("_"," "))
                if share:
                    for x,(height,base) in enumerate(zip(values,bottom)):
                        if height>=8:
                            ax.text(x,base+height/2,f"{height:.0f}%",ha="center",va="center",fontsize=9)
                bottom=[a+b for a,b in zip(bottom,values)]
            if not share:
                for x,height in enumerate(bottom):
                    ax.text(x,height,f"{height:.3f}",ha="center",va="bottom",fontsize=9)
                ax.set_ylim(0,max(bottom)*1.16)
            else:
                ax.set_ylim(0,100)
                ax.yaxis.set_major_formatter(PercentFormatter())
            ax.set_xticks(range(len(METHODS)),METHODS,rotation=25,ha="right")
            ax.set_title(f"sigma = {sigma}")
            ax.set_ylabel("share of measured phase sum" if share else "profiled microseconds / implicit output word")
            ax.grid(axis="y",alpha=.2)
            ax.set_axisbelow(True)
        for ax in list(axes.flat)[len(sigmas):]:
            ax.set_visible(False)
        handles,labels=axes.flat[0].get_legend_handles_labels()
        title = "Post-SA LZ factorization subphases" if sub else (
            "LZ phase budget shares" if share else "LZ disjoint phase timings")
        fig.suptitle(title+f" at n = 2^{max(powers)}",y=.995,fontsize=15)
        fig.legend(handles,labels,loc="upper center",bbox_to_anchor=(.5,.96),ncol=4,frameon=False)
        fig.text(.5,.012,"Arithmetic means over three seeds. Disjoint profiled phases; not the separately timed total. "
                 "All times normalized by actual implicit outputs.",ha="center",fontsize=9)
        fig.tight_layout(rect=(0,.04,1,.87))
        fig.savefig(output/filename,dpi=180)
        plt.close(fig)

    bars("phase_breakdown_n2p24.png")
    bars("phase_shares_n2p24.png",share=True)
    bars("factor_subphases_n2p24.png",sub=True)

    fig,axes=plt.subplots(nrows,2,figsize=(14,nrows*4.8),squeeze=False)
    names = ["generation","reset","doubled","coverage","SA","post-SA factor",
             "bucket init","crossing","propagation","indicator finish","output scan"]
    for ax,sigma in zip(axes.flat,sigmas):
        before = means[sigma,largest,"00"]
        for j,method in enumerate(["AB-linked","AB-stack"]):
            after = means[sigma,largest,method]
            values=[100*(before[p]-after[p])/before["profile_sum"] for p in STAGES]
            positions=[i+(j-.5)*.36 for i in range(len(STAGES))]
            ax.barh(positions,values,height=.33,label=method,color=colors[j])
            for y,value in zip(positions,values):
                if abs(value)>=.5:
                    ax.text(value,y,f" {value:+.1f}",ha="left" if value>0 else "right",va="center",fontsize=9)
        ax.set_yticks(range(len(STAGES)),names)
        ax.invert_yaxis()
        ax.set_title(f"sigma = {sigma}")
        ax.set_xlabel("percentage points of original profiled phase budget saved")
        ax.axvline(0,color=".5",linewidth=.7)
        ax.margins(x=.2)
        ax.grid(axis="x",alpha=.2)
        ax.set_axisbelow(True)
    for ax in list(axes.flat)[len(sigmas):]:
        ax.set_visible(False)
    handles,labels=axes.flat[0].get_legend_handles_labels()
    fig.suptitle(f"Where the profiled time savings occur: 00 to AB at n = 2^{max(powers)}",y=.995,fontsize=15)
    fig.legend(handles,labels,loc="upper center",bbox_to_anchor=(.5,.96),ncol=2,frameon=False)
    fig.text(.5,.012,"Denominator: 00 sum of disjoint profiled phases. Contributions are additive within profiling, "
             "not the separate unprofiled total.",ha="center",fontsize=9)
    fig.tight_layout(rect=(0,.04,1,.91))
    fig.savefig(output/"phase_contributions_n2p24.png",dpi=180)
    plt.close(fig)


def factor_only_plots(output, means, sigmas, powers):
    """Render only the previously upper-right panel, preserving its data."""
    import zipfile
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt

    directory = output/"factor_only"
    directory.mkdir(parents=True,exist_ok=True)
    labels = ["PLCP", "LCP", "LPF + greedy", "PSV/NSV", "Lazy phrase", "Bookkeeping"]
    colors = plt.rcParams["axes.prop_cycle"].by_key()["color"]
    files = []
    for sigma in sigmas:
        for power in powers:
            n = 2**power
            fig,ax = plt.subplots(figsize=(9,6))
            bottom = [0.0]*len(METHODS)
            for i,(phase,label) in enumerate(zip(SUBSTAGES,labels)):
                heights = [means[sigma,n,m][phase] for m in METHODS]
                ax.bar(range(len(METHODS)),heights,bottom=bottom,color=colors[i],label=label)
                bottom = [a+b for a,b in zip(bottom,heights)]
            for x,value in enumerate(bottom):
                assert math.isclose(value,means[sigma,n,METHODS[x]]["factor"],rel_tol=1e-12)
                ax.text(x,value,f"{value:.4f}",ha="center",va="bottom",fontsize=11)
            ax.set_ylim(0,max(bottom)*1.16)
            ax.set_xticks(range(len(METHODS)),METHODS,rotation=20,ha="right")
            ax.set_ylabel("microseconds / implicit output word",fontsize=11)
            ax.grid(axis="y",alpha=.2)
            ax.set_axisbelow(True)
            fig.suptitle(f"Post-SA factorization subphases\nsigma = {sigma}, n = 2^{power} ({n:,})",
                         fontsize=14,y=.98)
            handles,legend_labels = ax.get_legend_handles_labels()
            fig.legend(handles,legend_labels,loc="upper center",bbox_to_anchor=(.5,.88),
                       ncol=3,frameon=False,fontsize=10)
            fig.text(.5,.015,"SA excluded. Three-seed arithmetic means. Measured 2026-10-07.",
                     ha="center",fontsize=9)
            fig.tight_layout(rect=(0,.04,1,.78))
            filename = f"sigma{sigma}_n{n}.png"
            fig.savefig(directory/filename,dpi=180)
            plt.close(fig)
            files.append(dict(sigma=sigma,n=n,power=power,file=filename,
                              factor_us=[means[sigma,n,m]["factor"] for m in METHODS]))
            print(f"FACTOR PLOT sigma={sigma} n=2^{power}",flush=True)
    links = ["# Post-SA 分解內部時間：每個 n、σ 各一張", "",
             "只保留原本四格圖的右上角，不含 SA、crossing、生成或總時間。"
             "每張並列六種 LZ 組合，以 PLCP、LCP、LPF/greedy、PSV/NSV、lazy phrase、bookkeeping 堆疊。", "",
             "單位：μs / implicit output word；三個 seeds 算術平均；沿用 2026-10-07 分段實測。", "",
             "| n | " + " | ".join(f"σ={s}" for s in sigmas) + " |",
             "|---:|" + "---|"*len(sigmas)]
    for power in powers:
        n = 2**power
        links.append(f"| 2^{power} ({n:,}) | " + " | ".join(
            f"[分解圖](sigma{s}_n{n}.png)" for s in sigmas) + " |")
    (directory/"index.md").write_text("\n".join(links)+"\n",encoding="utf-8")
    (directory/"manifest.json").write_text(json.dumps(dict(expected=len(sigmas)*len(powers),
        generated=len(files),methods=METHODS,figures=files),indent=2),encoding="utf-8")
    with zipfile.ZipFile(output/"lz_factor_only_all_points.zip","w",zipfile.ZIP_DEFLATED) as archive:
        for row in files:
            archive.write(directory/row["file"],row["file"])
    print(f"COMPLETE: {len(files)} post-SA-only figures; {directory/'index.md'}")


def disjoint_stage_plots(output, means, sigmas, powers, raw_path):
    """Plot additive, non-overlapping counters, not the independent total."""
    import zipfile
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt

    directory = output / "disjoint_stages"
    directory.mkdir(parents=True, exist_ok=True)
    colors = plt.rcParams["axes.prop_cycle"].by_key()["color"]
    files, table = [], []
    for sigma in sigmas:
        for power in powers:
            n = 2**power
            fig, ax = plt.subplots(figsize=(10, 7))
            bottom = [0.0] * len(METHODS)
            for i, (label, phases) in enumerate(GROUPS.items()):
                heights = [sum(means[sigma,n,m][p] for p in phases) for m in METHODS]
                ax.bar(range(len(METHODS)), heights, bottom=bottom, color=colors[i], label=label)
                bottom = [a+b for a,b in zip(bottom,heights)]
                for method, value in zip(METHODS, heights):
                    table.append(dict(sigma=sigma,n=n,power=power,method=method,
                                      stage=label,mean_us_per_output=value))
            for x, value in enumerate(bottom):
                assert math.isclose(value, means[sigma,n,METHODS[x]]["profile_sum"], rel_tol=1e-12)
                ax.text(x,value,f"{value:.4f}",ha="center",va="bottom",fontsize=11)
            ax.set_ylim(0,max(bottom)*1.15)
            ax.set_xticks(range(len(METHODS)),METHODS,rotation=20,ha="right")
            ax.set_ylabel("microseconds / implicit output word",fontsize=11)
            ax.grid(axis="y",alpha=.2)
            ax.set_axisbelow(True)
            fig.suptitle(f"Disjoint stage times\nsigma = {sigma}, n = 2^{power} ({n:,})",
                         fontsize=15,y=.98)
            handles, labels = ax.get_legend_handles_labels()
            fig.legend(handles,labels,loc="upper center",bbox_to_anchor=(.5,.88),
                       ncol=3,frameon=False,fontsize=10)
            fig.text(.5,.035,"Bar labels: sum of measured disjoint phases, not the separately timed total.",
                     ha="center",fontsize=9)
            fig.text(.5,.013,"Three-seed arithmetic means. Measured 2026-10-07. Generation included.",
                     ha="center",fontsize=9)
            fig.tight_layout(rect=(0,.065,1,.75))
            filename = f"sigma{sigma}_n{n}.png"
            fig.savefig(directory/filename,dpi=180)
            plt.close(fig)
            files.append(dict(sigma=sigma,n=n,power=power,file=filename,profile_sum_us=bottom))
            print(f"STAGE PLOT sigma={sigma} n=2^{power}",flush=True)
    save_csv(directory/"stage_times.csv",table)
    links = ["# Disjoint stage time：每個 n、σ 各一張", "",
             "每張並列 00、0B、A0-linked、AB-linked、A0-stack、AB-stack，包含生成時間。",
             "單位：μs / implicit output word；三個 seeds 算術平均；沿用 2026-10-07 實測，沒有重新跑 benchmark。", "",
             "七個色塊互不重疊：Generation、Buffer setup、SA、Post-SA factorization、Crossing、Propagation、Indicator + scan。",
             "Buffer setup 合併 reset、doubled、coverage、bucket；Post-SA factorization 不重複加計內含子階段。",
             "柱頂數字是已量測分段的加總，不是另外一趟量測的完整 wall-clock total。", "",
             "[所有分段具體時間](stage_times.csv)", "",
             "| n | " + " | ".join(f"σ={s}" for s in sigmas) + " |",
             "|---:|" + "---|"*len(sigmas)]
    for power in powers:
        n = 2**power
        links.append(f"| 2^{power} ({n:,}) | " + " | ".join(
            f"[分段圖](sigma{s}_n{n}.png)" for s in sigmas) + " |")
    (directory/"index.md").write_text("\n".join(links)+"\n",encoding="utf-8")
    (directory/"manifest.json").write_text(json.dumps(dict(
        expected=len(sigmas)*len(powers),generated=len(files),methods=METHODS,
        source=str(raw_path),source_sha256=hashlib.sha256(raw_path.read_bytes()).hexdigest(),
        unit="microseconds / implicit output word",aggregation="arithmetic mean across three seeds",
        groups=GROUPS,figures=files),indent=2),encoding="utf-8")
    with zipfile.ZipFile(output/"lz_disjoint_stages_all_points.zip","w",zipfile.ZIP_DEFLATED) as archive:
        for row in files:
            archive.write(directory/row["file"],row["file"])
    print(f"COMPLETE: {len(files)} disjoint-stage figures; {directory/'index.md'}")


def per_point_plots(output, means, effects, sigmas, powers):
    """One complete comparison figure for every measured (sigma, n) pair."""
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt

    directory = output/"per_point"
    directory.mkdir(parents=True,exist_ok=True)
    colors = plt.rcParams["axes.prop_cycle"].by_key()["color"]
    index = {(r["sigma"],r["power"],r["comparison"]):r for r in effects}
    comparisons = [
        ("A-linked / B0", "A-linked, B off: post-SA"),
        ("A-linked / B1", "A-linked, B on: post-SA"),
        ("A-stack / B0", "A-stack, B off: post-SA"),
        ("A-stack / B1", "A-stack, B on: post-SA"),
        ("B / original", "B, original: crossing"),
        ("B / linked", "B, linked: crossing"),
        ("B / stack", "B, stack: crossing"),
        ("stack / B0", "linked to stack, B off: PSV/NSV"),
        ("stack / B1", "linked to stack, B on: PSV/NSV"),
    ]
    sublabels = ["PLCP", "LCP", "LPF + greedy", "PSV/NSV", "Lazy phrase", "Bookkeeping"]
    files = []
    for sigma in sigmas:
        for power in powers:
            n = 2**power
            data = [means[sigma,n,m] for m in METHODS]
            fig,axes = plt.subplots(2,2,figsize=(18,12.5),layout="constrained")
            fig.suptitle(f"Six LZ variants: sigma = {sigma}, n = 2^{power} ({n:,})\n"
                         "Times in microseconds per implicit output word. Three-seed arithmetic means.",fontsize=16)
            for ax,sub in [(axes[0,0],False),(axes[0,1],True)]:
                categories = {label:[p] for p,label in zip(SUBSTAGES,sublabels)} if sub else GROUPS
                bottom = [0.0]*len(METHODS)
                for i,(label,parts) in enumerate(categories.items()):
                    heights = [sum(row[p] for p in parts) for row in data]
                    ax.bar(range(len(METHODS)),heights,bottom=bottom,color=colors[i],label=label)
                    bottom = [a+b for a,b in zip(bottom,heights)]
                for x,value in enumerate(bottom):
                    ax.text(x,value,f"{value:.4f}",ha="center",va="bottom",fontsize=10)
                ax.set_ylim(0,max(bottom)*1.58)
                ax.set_xticks(range(len(METHODS)),METHODS,rotation=20,ha="right")
                ax.set_ylabel("profiled microseconds / implicit output word")
                ax.set_title("Post-SA factorization subphases" if sub else "Disjoint stage times (sum of measured phases)",fontsize=13)
                ax.legend(loc="upper left",ncol=2,fontsize=9,frameon=False)
                ax.grid(axis="y",alpha=.2)
                ax.set_axisbelow(True)

            ax = axes[1,0]
            values = [index[sigma,power,label]["phase_saved_pct"] for label,_ in comparisons]
            ax.barh(range(len(values)),values,color=[colors[3]]*4+[colors[4]]*3+[colors[0]]*2)
            ax.set_yticks(range(len(values)),[label for _,label in comparisons],fontsize=10)
            ax.invert_yaxis()
            ax.axvline(0,color=".4",linewidth=.8)
            extent = max(max(values),0)-min(min(values),0)
            padding = max(1.0,extent*.012)
            for y,value in enumerate(values):
                ax.text(value+padding if value>=0 else value-padding,y,f"{value:+.1f}%",
                        ha="left" if value>=0 else "right",va="center",fontsize=10)
            ax.set_xlim(min(min(values),0)-max(10,extent*.18),max(max(values),0)+max(10,extent*.20))
            ax.set_title("Target-stage reduction (hold the other change fixed)",fontsize=13)
            ax.set_xlabel("time saved / same-stage BEFORE time (%)")
            ax.grid(axis="x",alpha=.2)
            ax.set_axisbelow(True)

            ax = axes[1,1]
            totals = [row["total"] for row in data]
            ax.barh(range(len(METHODS)),totals,color=colors[:len(METHODS)])
            ax.set_yticks(range(len(METHODS)),METHODS,fontsize=10)
            ax.invert_yaxis()
            for y,total in enumerate(totals):
                saving = pct_saved(totals[0],total)
                label = f"{total:.4f} (baseline)" if y==0 else f"{total:.4f} ({saving:+.1f}% saved)"
                ax.text(total+max(totals)*.015,y,label,ha="left",va="center",fontsize=10)
            ax.set_xlim(0,max(totals)*1.72)
            ax.set_title("Direct total timing (separate, unprofiled pass)",fontsize=13)
            ax.set_xlabel("microseconds / implicit output word; savings versus 00")
            ax.grid(axis="x",alpha=.2)
            ax.set_axisbelow(True)
            fig.supxlabel("Stage percentages are not additive. Profiled phase sums are not the separate total. "
                          "Negative savings = slower. Measured 2026-10-07; no new timing run.",fontsize=10)
            filename = f"sigma{sigma}_n{n}.png"
            fig.savefig(directory/filename,dpi=150)
            plt.close(fig)
            files.append(dict(sigma=sigma,n=n,power=power,file=filename))
            print(f"PLOT sigma={sigma} n=2^{power}: {directory/filename}",flush=True)

    links = ["# 每個 n、σ 的六種 LZ 分段比較圖", "",
             "每個組合各有一張圖。每張的四個區域分別為：分段時間、post-SA 分解內部時間、"
             "固定另一項改動的階段減時率、六種方法的實際總時間。沒有 Nielsen。", "",
             "時間全部使用 μs / implicit output word，延續三個 seeds 的算術平均。"
             "階段比例的分母是該階段修改前的時間；總體改善的分母則是 00 的總時間。"
             "profiling 分段和不能當成另外測量的總時間。這是 10/07 實測資料的重新製圖，不是新一輪計時。", "",
             "| n | " + " | ".join(f"σ={s}" for s in sigmas) + " |",
             "|---:|" + "---|"*len(sigmas)]
    for power in powers:
        n = 2**power
        links.append(f"| 2^{power} ({n:,}) | " + " | ".join(
            f"[比較圖](sigma{s}_n{n}.png)" for s in sigmas) + " |")
    links += ["", "[完整分析與分母說明](../report.md)", ""]
    (directory/"index.md").write_text("\n".join(links),encoding="utf-8")
    (directory/"manifest.json").write_text(json.dumps(dict(expected=len(sigmas)*len(powers),
        generated=len(files),figures=files),indent=2),encoding="utf-8")


if __name__=="__main__":
    main()
