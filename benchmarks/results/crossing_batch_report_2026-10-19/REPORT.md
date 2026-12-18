# Crossing / run-structure 改良：P·T·B 2^3 factorial 報告（2026-10-19 量測，2026-10-20 整理）

分支 `claude/crossing-batch-research`（worktree `.worktrees/batch`），量測 commit 見 `../crossing_batch_factorial_2026-10-19/manifest.json`
（binary 與全部 source 的 SHA-256、source snapshot zip 同目錄）。Auto 預設路由未改動；舊結果目錄未觸碰。
演算法、證明與複雜度：`benchmarks/CROSSING_BATCH_ALGORITHM.md`。全部數表：`tables.md`。

## 0. 一句話結論

* **真正的收益幾乎全部來自 P（center-min 表示）**：uniform 端到端 −7%～−14%（幾何平均，各 n），run-structure 階段 −25%～−46%，
  σ≤4 時峰值記憶體 −30%～−47%；結構化輸入端到端 −8%～−34%。P 的想法已存在於未合併 commit `2bfb669`
  （`codex/run-indicator-propagation`），且在文獻上等同於 local period（每個中心最短平方）的計算（Duval 等 2004），**不主張新穎性**。
* **T（兩端證書）與 B（primitive-run 批次排除）只在高重複輸入有用**：almost_unary 端到端 T −13%、B −22%，
  c111 對 sieve4 為 **2.5×**；Thue–Morse 2^24 T 使 run-structure −16%（fallback 從 1.9e7 個表格項降到 20）。
  在 uniform 與 near_periodic 上它們是 **可量測的 regression**：run-structure +2%～+5%（uniform）、+5%～+11%（near_periodic），
  端到端 ≤ +1%。
* 建議：通用預設候選為 **c100**（sieve4 + P）；c111 只在已知高重複時有意義。是否改動 Auto 由你決定，本次未改。

## 1. 實驗設計（固定於量測前）

| 項目 | 設定 |
|---|---|
| 方法 | shared、demand+cap(8(a+b) budget, fallback)、sieve4、c000…c111（P,T,B 全 2^3）、ef（Ellert–Fischer runs，外部參考） |
| uniform | σ∈{2,3,4,8,16,26,52} × n∈{2^6,2^10,2^14,2^18,2^21,2^24} × seeds 191100–191102；每個 parent 樣本數 4096/256/16/2/1/1 |
| structured | almost_unary, fibonacci, thue_morse, near_periodic σ∈{2,8,52} × n∈{2^18,2^21,2^24}，seed 191200（單一 seed） |
| 配對 | 同一 group 全部方法用同一輸入；每列檢查 K、checksum、input_hash 與 LZ 因子數/邊界數/視窗字元數一致（全部通過） |
| 計時 | total = 3 次無儀器量測取中位數（全保留）；phase = 3 次只開 phase timer 的獨立回合；counters = 1 次獨立回合；core = 3 次 null reporter 回合（reporter = crossing − core） |
| 指標 | µs / 實際 implicit 輸出數 K（含 Lyndon parent 生成；分母從不使用 n 或 parent 數） |
| 波動 | 每 group 開始前等待系統 busy <20%；任何方法 spread >1.25 → 整個 group 全方法重測一回合，兩回合都保留；表格採最新回合（預先登記的規則） |
| 環境 | Windows 11, clang 19 (llvm-mingw), Release -O3, libsais 2.8.5, 無 SIMD |

### 波動的誠實說明
你的背景工作讓系統 busy 中位數維持在 ~15%（gate 允許），120/126 uniform group 與 16/18 stress group 至少一個方法超過 1.25 而被整組重測；
重測後仍有相近比例超過 1.25——小 n 的 crossing 只有微秒級，3 次中最大/最小比天生容易 >1.25，所以這是量測底噪而非單次干擾。
因此另做了 **回合選擇敏感度**（`robustness.csv`）：分別只用第 0 回合、只用最新回合、兩回合幾何平均計算 P/T/B 主效應，三者結論一致
（例：uniform 2^24 P 對 total 0.863/0.858/0.861；T 1.005/1.004/1.005；B 1.008/1.009/1.009）。同一 (group,method) 兩回合比值中位數 1.00，
p10–p90 約 0.88–1.15（2^24 為 0.96–1.03）。個別格子（例：uniform σ=2 n=2^21 sieve4 seed 191100 第 1 回合 busy 35%、1.63 µs/K）仍受干擾，
已在 `variability_flags.csv` 標出，未刪除。**單一格子差異 <10% 不應解讀；主效應以跨 σ/seed 的配對幾何平均為準。**

## 2. 主要結果

### 2.1 uniform：端到端 µs / implicit output（3 seeds 平均），n=2^24

| σ | K/parent | shared | demand | sieve4 | c100 | c111 | ef | c100/sieve4 | c111/sieve4 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 2 | 4.49M | 1.634 | 1.217 | 1.066 | 0.824 | 0.814 | 1.183 | 0.773 | 0.763 |
| 3 | 9.34M | 0.802 | 0.591 | 0.517 | 0.416 | 0.424 | 0.598 | 0.806 | 0.820 |
| 4 | 11.5M | 0.594 | 0.440 | 0.398 | 0.326 | 0.324 | 0.457 | 0.821 | 0.814 |
| 8 | 14.4M | 0.426 | 0.318 | 0.302 | 0.262 | 0.264 | 0.334 | 0.868 | 0.872 |
| 16 | 15.7M | 0.361 | 0.283 | 0.275 | 0.248 | 0.248 | 0.287 | 0.902 | 0.902 |
| 26 | 16.1M | 0.355 | 0.274 | 0.262 | 0.248 | 0.255 | 0.286 | 0.949 | 0.975 |
| 52 | 16.4M | 0.355 | 0.279 | 0.270 | 0.260 | 0.263 | 0.276 | 0.961 | 0.974 |

全部 n 見 `tables.md` 與 `us_per_output_uniform.png`。n=2^6、2^10 時 run-structure 只佔微秒級，差異落在雜訊內（c111/sieve4 介於 0.69–1.12，
沒有一致方向的不應解讀）。σ 越大 SA 佔比越高（σ=52：SA 1.96 s / timer 總計 ~4.1 s），crossing 改善在端到端上被稀釋。

### 2.2 structured（seed 191200，單一 seed），n=2^24

| input | K | sieve4 | c100 | c111 | ef | c100/sieve4 | c111/sieve4 |
|---|---:|---:|---:|---:|---:|---:|---:|
| almost_unary σ=2 | 2 | 1.57 s/K | 1.07 s/K | 0.62 s/K | 1.49 s/K | 0.680 | **0.392** |
| fibonacci σ=2 | 32 | 139 ms/K | 113 | 109 | **94** | 0.811 | 0.780 |
| thue_morse σ=2 | 380,752 | 9.79 µs | 8.20 | 7.69 | 7.97 | 0.837 | 0.785 |
| near_periodic σ=2 | 4.49M | 1.577 µs | 1.337 | 1.378 | **1.164** | 0.848 | 0.874 |
| near_periodic σ=8 | 14.4M | 0.479 | 0.468 | 0.470 | **0.319** | 0.976 | 0.980 |
| near_periodic σ=52 | 16.5M | 0.498 | 0.480 | 0.478 | **0.256** | 0.964 | 0.960 |

（K 極小的輸入以每輸出計的數值很大，是正確的分母：只有 2 或 32 個 unbordered rotation。）

### 2.3 Phase 分解（ms/parent，timer 回合），n=2^24 節選

| input | method | gen | SA | post-SA | crossing | (core / reporter) | paint | propagation | peak MiB |
|---|---|---:|---:|---:|---:|---|---:|---:|---:|
| uniform σ=2 | sieve4 | 628 | 1246 | 795 | 625 | 536 / 90 | – | 1331 | 1075 |
| uniform σ=2 | c100 | 618 | 1242 | 780 | 610 | 554 / 56 | 0 | **228** | **574** |
| uniform σ=2 | c111 | 609 | 1210 | 782 | 647 | 580 / 67 | 0 | 223 | 574 |
| uniform σ=52 | sieve4 | 581 | 1956 | 888 | 309 | 307 / 3 | – | 241 | 568 |
| uniform σ=52 | c111 | 568 | 1941 | 887 | 384 | 330 / 54 | 0 | 166 | 616 |
| almost_unary | sieve4 | 71 | 398 | 162 | 1855 | 1295 / **560** | – | 280 | 1031 |
| almost_unary | c100 | 70 | 392 | 162 | 1310 | 1277 / 33 | 30 | 40 | 567 |
| almost_unary | c111 | 68 | 385 | 163 | **441** | 435 / 6 | 30 | 40 | 567 |
| fibonacci | sieve4 | 149 | 1222 | 676 | 1299 | 1134 / 165 | – | 874 | 1388 |
| fibonacci | c111 | 137 | 1273 | 690 | 1116 | – | 140 | 47 | 568 |
| near_periodic σ=52 | sieve4 | 260 | 4103 | 3010 | 167 | 163 / 4 | – | 151 | 523 |
| near_periodic σ=52 | c111 | 256 | 4076 | 2806 | 300 | 243 / 57 | 0 | 84 | 571 |

完整表（含 c011、ef 的 runs/coverage）見 `tables.md`，圖 `phases_2p24.png`。

* **reporter 成本**：crossing − core 的差在 uniform 上與雜訊同級（多格出現負值，是不同回合的抖動），所以 uniform 上 reporter 不是瓶頸；
  只有大量 witness 的輸入才明顯：almost_unary sieve4 輸出 2.5e7 個 witness，reporter 560 ms；c111 只 emit 8.4e6 個、其餘以 closed form 處理並被 P 支配跳過，reporter 6 ms。
* SA 與 post-SA（LZ parsing）不受本研究影響；near_periodic 的 post-SA 高達 2.6–3.4 s，是該族的主瓶頸，也是 EF 在此大勝的原因（EF 不走 LZ）。
* P 的記憶體：σ≤4 時省 30–47%（witness 清單不再存在）；σ≥16 時 **約 +9%**（M 陣列 4N bytes 大於原本稀少的 witness 清單）。
* 不重複計時：`backend_residual = backend − Σ互斥 phase` 每回合皆檢查 ≥0（runner 會拒收重疊）。

### 2.4 2^3 factorial 主效應（paired，跨 σ 與 seed 的幾何平均，`robustness.csv` 最新回合欄）

| input / n | P total | T total | B total | P run-struct | T run-struct | B run-struct |
|---|---:|---:|---:|---:|---:|---:|
| uniform 2^14 | 0.893 | 0.999 | 1.004 | 0.624 | 1.009 | 1.025 |
| uniform 2^18 | 0.879 | 1.007 | 1.005 | 0.630 | 1.030 | 1.021 |
| uniform 2^21 | 0.855 | 0.988 | 1.002 | 0.586 | 1.055 | 1.032 |
| uniform 2^24 | 0.858 | 1.004 | 1.009 | 0.542 | 1.034 | 1.034 |
| almost_unary 2^24 | 0.657 | 0.869 | 0.787 | 0.514 | 0.747 | 0.703 |
| fibonacci 2^24 | 0.828 | 0.993 | 0.955 | 0.616 | 0.956 | 0.979 |
| thue_morse 2^24 | 0.810 | 0.963 | 1.006 | 0.516 | 0.842 | 1.077 |
| near_periodic 2^24（σ 2/8/52 平均） | 0.931 | 1.010 | 1.002 | 0.578 | 1.105 | 1.036 |

比值 <1 = 開啟該因子較快。各 (σ,n) 細格、兩兩與三階交互作用見 `effects.csv` 與 `effects_*.png`；交互作用大致在 ±5% 內，
唯一穩定的是 PB（almost_unary 0.79–0.85：B 的 closed-form 倍數只有在 P 下才能被整段跳過）。

## 3. 收益來源（以 counters 佐證，n=2^24）

| 機制 | 證據 |
|---|---|
| P 消除 propagation 的 witness 複製 | uniform σ=2：sieve4 propagation 儲存 4.15e7 個 witness、1331 ms；c111 改為每個中心 1 個整數，2.13e7 次改善寫入，223 ms。Fibonacci：6.52e7 → 0 個儲存，874 → 47 ms |
| T 消除 fallback 與無效比較 | Thue–Morse：字元比較 6.49e8 → 4.05e8，KMP 表格項 1.92e7 → 20；almost_unary：比較 5.37e8 → 2.01e8（與 B 合併） |
| B 批次排除 + closed form | almost_unary：1.68e7 個倍數 period 以 closed form 處理（無字元比較）；在 P 下被支配者直接跳過，emit 數 2.52e7 → 8.39e6 |
| 路由（#4） | 視窗 a+b<256 直接走原 sieve4 程式碼：uniform σ=52 有 4.67e6 個 short-routed 邊界，T/B 幾乎從不啟動 |

## 4. Regression 與適用範圍

1. **uniform 上 T/B 讓 crossing 慢 3%–14%**，即使 counters 顯示 T 減少比較（σ=2：7.88e7 → 6.11e7）。原因推斷是 combo 路徑多一層 `cb_boundary` 包裝
   與 T 的每候選額外分支（未用 profiler 證實）。端到端影響 ≤1%，但這是真實成本。可能的修補（未做、需重測）：把 256 路由判斷提到 `cb_run` 的呼叫端，
   使短視窗與 c000 完全同一條指令路徑。
2. **near_periodic σ=8/52** 上 T 使 run-structure +10%～+19%：長視窗多但匹配短，far check 幾乎都被拒（far_loads 1.06e7，未換來 fallback 減少）。
3. **σ≥16 時 P 增加峰值記憶體約 9%（σ=8 已轉為 −8%）**。
4. **小 n（2^6、2^10）**：所有差異在雜訊內，P 的初始化成本與收益同量級，無一致方向。
5. **ef 對照**：ef 在 near_periodic（SA+LZ 佔主導）與 fibonacci 2^21/2^24 上明顯較快（near_periodic σ=52 快 1.9×），
   在 uniform σ≤8 較慢（σ=2：ef 1.18 vs c100 0.82 µs/K）；ef 峰值記憶體 1.3–1.9 GiB，約為 c100 的 2.1–2.9 倍。
   因此「何時改走 runs backend」是比 crossing 更大的槓桿，留給你決定是否另做 Auto 路由研究。

適用範圍：P 普遍適用（唯一代價是高 σ 的小幅記憶體）；T/B 適用於 LZ 長 phrase 的高重複輸入（almost_unary、Thue–Morse 類），
不建議在一般隨機/近週期輸入上開啟。

## 5. 正確性（細節見 ALGORITHM.md §1–§7）

* **只換 crossing、保留 propagation（P=0）**：T、B 及其組合輸出的 (start,end,period) 串流與原 crossing **逐項相同且同序**；
  遵守 LP_text 截斷（同 period 不同端點不互換），fallback 從第一個未完成候選續做，early stop 與 buffer 重用都有測試。
* **P 是表示法變更**，不保留串流，另有證明（Theorem P：M[c] = 中心 c 的最短平方半長度；包含、平移與 coverage 等價），
  witness 不因「目前沒新增 coverage」而刪除——P 保留每個中心的最小值，正是後續 source copy 唯一需要的資訊。
* 測試：116/116 release（含 7 個新測試）、新測試在 libc++ hardened 建置下通過；窮舉小字串對獨立 KMP、
  每個中心 M 與暴力最短平方相等（route 0 與 256 兩種，確保 T/B 程式碼本身被窮舉）；週期/擾動 hard case；
  n=2^24 共 13 組輸入（7 個 σ + 6 個結構族）全部 11 個方法與 ef 的完整 indicator **逐位元相同**（`verification/large-bitvectors.jsonl`）。
  正式量測中每一列也都對 K、checksum、input_hash 做配對檢查。

複雜度（每視窗 a+b，Σ(a+b) ≤ 4N）：matching core 為 O(a+b)（budget 8(a+b) 後轉 KMP 表，T/B 只減少工作）；reporter 輸出敏感 O(#witness)；
P 下 paint 為 O(Σ span) 直接寫或 O(W log_{2^16} N + N α(N)) 基數排序 + union-find；propagation O(N)，空間 O(N)。詳表見 ALGORITHM.md §6。

## 6. 文獻與新穎性

未做系統性文獻回顧，只做了快速檢索，結論是 **不主張新穎性**：
* P 計算的是每個中心的最短平方，即 local period；線性時間演算法見 Duval, Kolpakov, Kucherov, Lecroq, Lefebvre,
  *Linear-time computation of local periods*, TCS 326 (2004)。本工作只是把它用於 LZ source-phrase propagation，並沿用 commit `2bfb669` 的構想。
* B 依賴 Fine–Wilf 與 primitive root 的標準論證，類似 Main / Kolpakov–Kucherov 以 LZ 計算 runs 時的延伸技巧。
* T 是 sieve4 證書的工程延伸。

## 7. 檔案

* `../crossing_batch_factorial_2026-10-19/`、`../crossing_batch_stress_2026-10-19/`：raw.jsonl（所有回合）、raw.csv、manifest.json、
  source_snapshot.zip、per_seed.csv、rounds.csv、summary.csv、effects.csv、variability_flags.csv、robustness.csv。
* 本目錄：`tables.md`、`us_per_output_uniform.png`、`phases_2p24.png`、`stress_relative.png`、`effects_{total,run_structure,crossing}.png`、
  `verification/`（gtest XML 與 2^24 位元比對）。
* 重現：`run_crossing_batch.py` → `analyze_crossing_batch.py` → `robustness_crossing_batch.py` → `plot_crossing_batch.py`。
