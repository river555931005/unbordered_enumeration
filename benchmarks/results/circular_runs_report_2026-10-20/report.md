# Circular runs (cr) 量測報告 — 2026-10-20

分支 `claude/runs-structure-research`（HEAD 16227dc + 量測後修正）。演算法與證明見 `benchmarks/CIRCULAR_RUNS_ALGORITHM.md`。
完整數字見 `tables.md`；圖：`us_per_output_uniform.png`、`stress_relative.png`、`phases_2p24.png`。

## 資料來源

| 資料 | 目錄 | 列數 | 備註 |
|---|---|---:|---|
| uniform（7 σ × n=2^6…2^24 × 3 seeds × 7 方法） | `../circular_runs_2026-10-20/` | 882 + 728 重測 | 11:53 中斷，11:59 以 `--resume` 從第 769 列續跑；104 組 spread>1.25 整組重測 |
| stress（6 結構族 × n=2^18,2^21,2^24） | `../circular_runs_stress_2026-10-20/` | 126 + 91 重測 | 其中 `thue_morse` 用的是舊產生器（T T T̄），報告主表不採用 |
| 正確 Thue–Morse | `../circular_runs_thue_morse_2026-10-20/` | 21 + 21 重測 | 修正產生器後重建 binary 再量；3 組全部重測 |
| 主表用的 stress | `stress_corrected/raw.jsonl` | 224 | = 舊 stress 去掉 `thue_morse` + 正確 Thue–Morse |
| 舊 T T T̄ 版分析 | `old_ttt/` | — | 保留供對照 |

協定沿用 `run_circular_runs.py`：凍結 binary/source hash、依序執行、成對比對 outputs/checksum、閒置閘門（<20% busy），不丟任何列。
主表取最新一輪；`tables.md` 的 Robustness 節另列 round0 / latest / 各輪平均三種規則。

正確 Thue–Morse 那組用的是重建後的 binary。與主量測相比，只差 `bench_common.h` 的產生器和 `circular_runs.h` 的一段註解，cr 的程式邏輯沒有改。

## 驗證

* 主量測前：Release 122/122、hardened（只跑 cr 專屬）6/6、n=2^24 大型逐位元比對 13/13 零差異（`verification/`，原檔在 worktree 的 `verification_out/`）。
* 修正後：Release 122/122、cr 6/6；正確 Thue–Morse n=2^18/2^21/2^24 三組與 sieve4、EF 逐位元零差異，強制 Z 表路徑也零差異（`verification_thue_morse/`）。K 正好為 n/2。
* 所有量測列的 outputs、checksum 與 input_hash 跨方法一致（runner 每列都檢查）。

## 主要結果

**1. uniform：所有 σ、所有 n 下 cr 都最快。** 各尺寸都是 3 個 seed 平均，最新一輪：

| n | cr / c100 | cr / c111 | cr / EF | cr / sieve4 |
|---|---|---|---|---|
| 2^6 | 0.55–0.70 | 0.53–0.67 | 0.54–0.70 | 0.50–0.60 |
| 2^18 | 0.69–0.93 | 0.64–0.96 | 0.50–0.53 | 0.66–0.80 |
| 2^24 | 0.55–0.75 | 0.54–0.75 | 0.49–0.53 | 0.53–0.61 |

* 與最強的 LZ 方法（c100/c111）相比，差距在 σ 小、n 中等時最小：n=2^18、σ≤4 時 cr/c100 ≈ 0.89–0.93，而且 σ=2 只有 2/3 seeds 較快。σ 越大、n 越大，cr 的優勢越明顯。
* 與 EF 相比，大 n 時穩定約 0.5×。這是量出來的結果，不是從「掃描長度減半」推論來的。phase 資料顯示，EF 在 2n+2 長的文字上花 4.4–5.4 s，cr 兩個方向合計 1.6–2.0 s，再加上 rotation 0.17–0.31 s。

**2. 結構化輸入**（n=2^24，seed 191200，單一 seed）

| 輸入 | cr / c100 | cr / c111 | cr / EF |
|---|---:|---:|---:|
| almost_unary | 0.63 | **1.14** | 0.49 |
| fibonacci | 0.38 | 0.39 | 0.45 |
| thue_morse（正確） | 0.19 | 0.19 | 0.47 |
| near_periodic σ=2 / 8 / 52 | 0.45 / 0.37 / 0.26 | 0.45 / 0.36 / 0.25 | 0.49 / 0.48 / 0.45 |

* **唯一比較慢的情況：almost_unary 下 c111 比 cr 快**，各尺寸 cr/c111 = 1.07–1.17。這種輸入 K=2，c111 的 crossing 階段極短（584 ms），而 cr 仍要做完整的兩個方向（約 1.5 s，wrap 補算 2500 萬次，會建 Z 表）。
* 正確的 Thue–Morse 讓所有 LZ 方法都很慢（SA + post-SA 約 8 s），cr 的優勢因此特別大（約 5×）。舊的 T T T̄ 字串在 n=2^24 時 cr/c100 = 0.40，兩個字串的行為差很多，修正產生器是必要的。

**3. 記憶體（peak working set，n=2^24）**

| 方法 | uniform | almost_unary | fibonacci | thue_morse |
|---|---:|---:|---:|---:|
| c100 / c111 | 574–616 MiB | 567 | 568 | 568 |
| cr | 679 MiB | **920** | 846 | 712 |
| sieve4 | 544–1075 MiB | 1031 | 1388 | 1160 |
| EF | 1298–1646 MiB | 1672 | 1909 | 1768 |

cr 比 EF 和 sieve4 省，但**比 c100/c111 多約 100–350 MiB**。almost_unary 量到 920 MiB，與文件中修正後的靜態估算（a^{n−1}b 最壞約 54n bytes ≈ 866 MiB，另加輸入字串和行程基本開銷）一致，舊的「40–48n」確實偏低。

## 量測品質

* uniform 有 104 組、stress 有 13 組、正確 Thue–Morse 3 組超過 spread 1.25，都已整組重測，兩輪都保留。
* 大 n 下三種規則的比值通常相差不到 0.05。最敏感的是 uniform σ=2、n=2^18 的 cr/c100：round0 0.68、latest 0.93。這一格的結論應寫成「略快」，不要寫成「快 30%」。
* 結構化輸入每組只有 1 個 seed，n=2^18 的 thue_morse 三種規則差距也較大（cr/EF 0.49–0.60）。

## 尚未處理 / 注意事項

* `crossing_batch_stress_2026-10-19/` 中的 `thue_morse` 仍是舊 T T T̄ 字串，引用時需改標籤，或用新產生器重跑。
* 量測後的修正（產生器、`circular_runs.h` 註解、runner `--families`、演算法文件）都還沒 commit。
* 「有限字串掃描完整代表循環情況」的引理 1、2 是自己寫的證明，尚未經外部審閱。
