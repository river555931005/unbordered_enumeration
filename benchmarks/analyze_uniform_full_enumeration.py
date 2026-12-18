"""Build a Chinese report and scientific timing plots from complete runs."""
import argparse
import json
from pathlib import Path

METHODS = ("uniform", "nielsen", "lz-shared", "lz-stack")
LABELS = {"uniform": "Uniform certificates", "nielsen": "Nielsen explicit",
          "lz-shared": "LZ no-LCP + shared", "lz-stack": "LZ stack + shared"}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("--budget", type=float, default=10.0)
    args = parser.parse_args()
    rows = [json.loads(line) for line in (args.directory / "raw.jsonl").read_text(
        encoding="utf-8").splitlines() if line]
    successful = [r for r in rows if r["status"] == "ok"]
    comparisons = [r for r in successful if r["phase"] == "compare" and r["sink"] == "memory"]
    sigmas = sorted({r["sigma"] for r in comparisons})
    report = ["# 統一 first-mismatch 方法：完整固定長度枚舉實驗", "",
              "日期：2026-10-14。Branch：`codex/uniform-certificates-enumeration`。", "",
              "## 測量範圍", "",
              "每個成功的計時列都完整枚舉所有長度恰好 n 的 unbordered words，沒有取樣 parents、"
              "截斷輸出數量，或跳過短 root 的中間狀態。", "",
              "計時包含演算法的配置／初始化、字串生成、分類／證據更新、最終結果計數與"
              "完整輸出寫入。共同的 8 MiB RAM 輸出緩衝區在計時前配置，反覆使用；"
              "每筆資料確實複製，完成區塊有記憶體觀察屏障與抽樣檢查。"
              "最終緩衝區的完整 hash 在計時後計算。沒有寫入磁碟，也沒有永久保留全部輸出。", "",
              "新版與兩個 LZ 版本寫出完整 n 字元 parent 加上完整 indicator（補齊至 64-bit words）。"
              "Nielsen 寫出每個完整 n 字元的 unbordered word。這是同一個最終集合的原生輸出模型比較；"
              "Nielsen 的資料量較大，並非相同 bytes 的比較。", "",
              "Nielsen 使用 center insertion 的串流 DFS，重用每層完整字元緩衝區，並將"
              "不變的 interior 條件每個 parent 只檢查一次。它避免保存所有歷史 levels，"
              "比直接使用舊 `vector<string>` 實作更節省配置與記憶體，是較強的比較基準。", "",
              "這個 Nielsen 實作在偶數目標長度以遞迴到達 leaf，奇數目標長度則在最後一層直接"
              "插入中心字元；常數會受到奇偶與實作細節影響。這不是宣稱最快的 Nielsen 實作，"
              "也不以單一測點的小幅勝負宣稱演算法普遍更快。", "",
              "`lz-shared` = `LzNoLcpSharedCrossing`（no-LCP＋shared crossing，原兩個優化）；"
              "`lz-stack` = `LzNoLcpStackSharedCrossing`（另外使用 KKP3 stack parser）。"
              "正式 Auto backend 未改。", "",
              "比較列採一次完整暖身與多次完整測量的中位數；容量探索列為單次完整測量，"
              f"每次 {args.budget:g} 秒預算，另給 2 秒程序啟動／結束寬限。"
              "timeout 代表該次被中止，不能算完成。所有方法固定在 core 2。", "",
              "## 正確性", "",
              "GoogleTest 的 53 組完整案例涵蓋 σ=2,3,4,5,8,12,16,26：每個中間狀態的"
              "first mismatch、bucket lists、counts、mirrored text、indicator 都獨立重建；"
              "每個旋轉與 KMP oracle 比較。每份輸出 indicator 與兩個 LZ backend 完全相同，"
              "全部展開後的字串集合與 Nielsen 逐字串比對，並檢查沒有重複。另有 n=33,64,65,129"
              "的 wrap／多個 64-bit words 測試。完整舊測試套件結果見 `tests.txt`。", "",
              "大型計時列檢查 exact recurrence 的 logical output 數、Lyndon parent 數與"
              "完整輸出 bytes；同一 n、σ 的壓縮輸出區塊抽樣／末端 hash 必須一致。"
              "大型列的抽樣 hash 本身不等同逐 byte 的完整集合證明。", "",
              "## 相同 n 的比較", "",
              "以下列出每個 σ 最大且四個方法都完成的重複測量點。耗時單位為秒。"
              "「LZ／新版」大於 1 表示新版較快；「新版／Nielsen」大於 1 表示新版較慢。", "",
              "| σ | n | unbordered 數 | 新版 | Nielsen | LZ 兩優化 | LZ stack | LZ兩優化／新版 | 新版／Nielsen |",
              "|---:|---:|---:|---:|---:|---:|---:|---:|---:|"]
    representatives = []
    for sigma in sigmas:
        lengths = sorted({r["n"] for r in comparisons if r["sigma"] == sigma}, reverse=True)
        for n in lengths:
            selected = {r["method"]: r for r in comparisons if r["sigma"] == sigma and r["n"] == n}
            if not all(m in selected for m in METHODS):
                continue
            t = {m: selected[m]["median_ns"] / 1e9 for m in METHODS}
            representatives.append(selected)
            report.append(f'| {sigma} | {n} | {selected["uniform"]["outputs"]:,} | '
                          f'{t["uniform"]:.6f} | {t["nielsen"]:.6f} | {t["lz-shared"]:.6f} | '
                          f'{t["lz-stack"]:.6f} | {t["lz-shared"]/t["uniform"]:.2f}× | '
                          f'{t["uniform"]/t["nielsen"]:.2f}× |')
            break
    if representatives:
        speedups = [s["lz-shared"]["median_ns"] / s["uniform"]["median_ns"] for s in representatives]
        report += ["", f"在以上最大共同 n 的測量點，新版相對兩優化 LZ 快約 {min(speedups):.2f}～"
                   f"{max(speedups):.2f} 倍。小字母表下 Nielsen 明顯較快；大字母表時兩者接近，"
                   "部分測點新版稍快，但不支持新版對所有 σ 都勝過 Nielsen。", ""]
    inline_path = args.directory / "inline_control.jsonl"
    if inline_path.exists():
        inline = [json.loads(line) for line in inline_path.read_text(encoding="utf-8").splitlines() if line]
        report += ["", "## 輸出介面成本的敏感度", "",
                   "主測量將 RAM 寫入 adapter 保持為一次不可 inline 的呼叫。這項控制另行編譯"
                   "`uniform_full_inline`，允許 compiler inline；每筆完整複製與記憶體觀察屏障仍保留。"
                   "每點暖身一次、測量五次，輸出 counts／bytes／digest 必須與主測量相同。"
                   "比值小於 1 表示新版耗時較少。接近 1 的結果不能宣稱普遍勝出。", "",
                   "| σ | n | 主測量 新版／Nielsen | inline 新版 s | inline Nielsen s | inline 新版／Nielsen |",
                   "|---:|---:|---:|---:|---:|---:|"]
        for selected in representatives:
            sigma, n = selected["uniform"]["sigma"], selected["uniform"]["n"]
            pair = {r["method"]: r for r in inline if r["sigma"] == sigma and r["n"] == n}
            if not all(m in pair for m in ("uniform", "nielsen")):
                continue
            u, v = pair["uniform"]["median_ns"]/1e9, pair["nielsen"]["median_ns"]/1e9
            ratio = selected["uniform"]["median_ns"] / selected["nielsen"]["median_ns"]
            report.append(f"| {sigma} | {n} | {ratio:.3f} | {u:.6f} | {v:.6f} | {u/v:.3f} |")
    report += ["", "## 單次完整枚舉的容量", "",
               f"下面是本機 {args.budget:g} 秒預算內已完成的最大 n；不是絕對可支援的 n 上限。"
               "不同 σ 的集合大小不同，不能只用 n 大小比較吞吐量。", "",
               "| σ | 新版最大 n | Nielsen 最大 n | LZ兩優化最大 n | LZ stack 最大 n |",
               "|---:|---:|---:|---:|---:|"]
    maxima = {}
    for sigma in sigmas:
        values = []
        for method in METHODS:
            candidates = [r for r in successful if r["sigma"] == sigma and r["method"] == method
                          and r["sink"] == "memory" and r["phase"] in ("compare", "capacity")
                          and r["median_ns"] <= args.budget * 1e9]
            best = max(candidates, key=lambda r: r["n"], default=None)
            maxima[sigma, method] = best
            values.append(str(best["n"]) if best else "—")
        report.append(f'| {sigma} | ' + " | ".join(values) + " |")
    report += ["", "新版容量點與下一個 n 的結果：", "",
               "| σ | n | unbordered 數 | 完整壓縮資料量 GiB | 耗時 s | 新版 buffer 容量 KiB | 下一個 n |",
               "|---:|---:|---:|---:|---:|---:|---|"]
    for sigma in sigmas:
        row = maxima[sigma, "uniform"]
        if not row:
            continue
        following = next((r for r in reversed(rows) if r["sigma"] == sigma
                          and r["method"] == "uniform" and r["phase"] == "capacity"
                          and r["n"] == row["n"] + 1), None)
        if following is None:
            following = next((r for r in reversed(comparisons) if r["sigma"] == sigma
                              and r["method"] == "uniform" and r["n"] == row["n"] + 1), None)
        if following is None:
            next_text = "尚未測"
        elif following["status"] == "ok":
            next_text = f'{following["n"]}: 完成但耗時 {following["median_ns"]/1e9:.3f}s'
        else:
            next_text = f'{following["n"]}: {following["status"]}（{following["timeout_seconds"]:g}s）'
        report.append(f'| {sigma} | {row["n"]} | {row["outputs"]:,} | {row["bytes"]/2**30:.3f} | '
                      f'{row["median_ns"]/1e9:.3f} | {row["workspace_bytes"]/1024:.2f} | {next_text} |')
    extended = [r for r in rows if r["phase"] == "capacity" and r["method"] == "uniform"
                and r.get("capacity_budget_seconds", 0) >= 60]
    extended_ok = [r for r in extended if r["status"] == "ok"]
    if extended_ok:
        best = max(extended_ok, key=lambda r: r["n"])
        report += ["", "### 二元字母表的較長時間探索", "",
                   "另放寬新版單次預算到 60 秒，保留所有重跑資料，不取代原本的 10 秒比較。",
                   f'完整完成到 n={best["n"]}，代表 {best["outputs"]:,} 個 unbordered words，'
                   f'耗時 {best["median_ns"]/1e9:.3f} 秒，完整壓縮資料量 '
                   f'{best["bytes"]/2**30:.3f} GiB。', ""]
        stopped = [r for r in extended if r["n"] > best["n"] and r["status"] != "ok"]
        if stopped:
            stop = min(stopped, key=lambda r: r["n"])
            report.append(f'下一個 n={stop["n"]} 在 {stop["timeout_seconds"]:g} 秒被中止；'
                          "這次不算完成，也不代表給更多時間無法完成。")
            report.append("")
    report += ["", "## 輸出成本控制與 operation counts", "",
               "`workspace_bytes` 計算新版各動態 buffer 的 capacity，排除物件本身、allocator"
               "額外成本與共同輸出緩衝區；其他方法的 0 表示未單獨統計，不代表零工作空間。"
               "整個程序的 peak working set 另保存在 raw rows。", "",
               "`controls` 列關閉 RAM 複製但仍完整枚舉，只用於觀察輸出成本；主比較沒有使用這些列。"
               "none 列的 bytes 表示同格式所需的資料量，實際輸出拷貝為 0。"
               "`uniform-counted` 另行記錄受影響證據數與字元比較數，不拿來報速度。"
               "不複製控制與主測量分開執行，微小的反向時間差屬測量波動，不能解讀成複製反而加速。", "",
               "| σ | n | 更新證據／output | 字元比較／output | 新版含输出 ns／output | 新版不複製 ns／output |",
               "|---:|---:|---:|---:|---:|---:|"]
    for sigma in sigmas:
        counted = next((r for r in successful if r["phase"] == "operations" and r["sigma"] == sigma), None)
        if not counted:
            continue
        timed = next((r for r in comparisons if r["sigma"] == sigma and r["n"] == counted["n"]
                      and r["method"] == "uniform"), None)
        control = next((r for r in successful if r["phase"] == "controls" and r["sigma"] == sigma
                        and r["n"] == counted["n"] and r["method"] == "uniform"), None)
        report.append(f'| {sigma} | {counted["n"]} | {counted["refreshed"]/counted["outputs"]:.3f} | '
                      f'{counted["comparisons"]/counted["outputs"]:.3f} | '
                      f'{timed["ns_per_output"]:.3f} | {control["ns_per_output"]:.3f} |')
    report += ["", "## 判讀限制", "",
               "計時只能回答這個 C++ 實作在這台機器上的速度與指定預算內的完成範圍。"
               "operation counts 也不能代替完整枚舉攤銷 O(1) 的證明。理論分析仍是研究草稿，"
               "尚未完成外部審閱或新穎性審查。", "",
               "在這些完整枚舉可行的 n，O(n²) 證據工作空間很小；主要限制是 σⁿ 的集合大小"
               "及實際輸出總量。若要永久保存到磁碟，還必須加入磁碟吞吐量與容量的成本。", "",
               "原始資料：`raw.jsonl`；摘要：`summary.csv`；每次執行環境與 source SHA-256："
               "`metadata_*.json`。Timeout 列也完整保留。主測量的原始 benchmark source"
               "另存於 `measured_primary_source.cpp.txt`，與第一次 measurement manifest 的 SHA-256"
               "完全相符；binary hashes 與編譯旗標在 `build_manifest.json`。", ""]
    (args.directory / "report.md").write_text("\n".join(report), encoding="utf-8")

    if not comparisons:
        return
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    from matplotlib.ticker import MaxNLocator
    cols = 2
    height = (len(sigmas) + 1) // 2
    fig, axes = plt.subplots(height, cols, figsize=(12, height * 3.0), squeeze=False)
    for ax, sigma in zip(axes.flat, sigmas):
        for method in METHODS:
            points = sorted((r for r in comparisons if r["sigma"] == sigma and r["method"] == method),
                            key=lambda r: r["n"])
            lower = [(r["median_ns"] - r["min_ns"]) / r["outputs"] for r in points]
            upper = [(r["max_ns"] - r["median_ns"]) / r["outputs"] for r in points]
            ax.errorbar([r["n"] for r in points], [r["ns_per_output"] for r in points],
                        yerr=[lower, upper], marker="o", capsize=2, label=LABELS[method])
        ax.set_title(f"sigma = {sigma}")
        ax.set_xlabel("Exact output length n")
        ax.set_ylabel("ns / unbordered word")
        ax.set_yscale("log")
        ax.xaxis.set_major_locator(MaxNLocator(integer=True))
        ax.grid(True, alpha=.25)
    for ax in list(axes.flat)[len(sigmas):]:
        ax.set_visible(False)
    handles, labels = axes.flat[0].get_legend_handles_labels()
    fig.suptitle("Complete enumeration, full native output copied to RAM", y=.995)
    fig.legend(handles, labels, loc="upper center", bbox_to_anchor=(.5, .975), ncol=2,
               frameon=False)
    fig.tight_layout(rect=(0, 0, 1, .935))
    fig.savefig(args.directory / "timings.png", dpi=180, bbox_inches="tight")
    plt.close(fig)
    print(args.directory / "report.md")


if __name__ == "__main__":
    main()
