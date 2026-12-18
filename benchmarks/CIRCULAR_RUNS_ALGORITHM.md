# Circular runs（cr）：直接在循環字上計算 unbordered rotation

分支 `claude/runs-structure-research`。實作 `src/run_structure/circular_runs.h`，測試 `tests/test_circular_runs.cpp`，
大型位元比對 `benchmarks/verify_circular_runs_large.cpp`。Auto 預設路由未改動；cr 是 opt-in 的獨立 API。

## 0. 動機

`crossing_batch` 實驗顯示 LZ 管線在 n=2^24 時 SA + LZ parsing 佔 backend 的 60–90%，crossing 本身已不是主瓶頸；
既有的 Ellert–Fischer（EF）runs backend 不需要 SA，但它在 **加倍文字** `0·w·w·0`（2n+2 字元）上計算 **全部** runs，
再把 runs 交給 coverage，峰值記憶體 1.3–1.9 GiB。對 unbordered 判定而言，我們只需要
「循環字 w 上每個中心是否有半長 ≤ n/2 的平方」。cr 把 EF 的 Lyndon/NSS 掃描搬到長度 n 的循環字上，
每個方向只掃 n+2 個符號，並把 run 直接寫進差分陣列，不建立 run 清單。

## 1. 記號

* w 長度 n，下標 mod n；w^ω 為無限週期字。
* 旋轉 r 的中心為 r：旋轉 r 有長度 p 的 border ⇔ w[r−p..r) = w[r..r+p)（循環）。
* 字母序 ≺₀ 為位元組序；≺₁ 為其反序，實作上以補數 c ↦ 256−c 後的位元組序實現（等式不變）。
* 對序 ≺，w′ = w 在 ≺ 下的最小旋轉，w′[k] = w[(k+q) mod n]。
* λ(i)：從 i 開始的最長 Lyndon 前綴長度（Lyndon array）。NSS(i)：i 之後第一個字典序較小的後綴。

## 2. 正確性

**引理 0（化約）**
(a) 有 border 的字，其最短 border 長度 ≤ n/2（最短 border 本身無 border；若長於 n/2，它與自身重疊，會產生更短的 border）。
因此旋轉 r 有 border ⇔ 存在 p ≤ n/2，使循環平方 w[r−p..r)w[r..r+p) 以 r 為中心。
(b) 若 w = v^k（k ≥ 2，n ≥ 2），每個旋轉都有長度 n−|v| 的 border；n = 1 時唯一旋轉 unbordered。

**引理 0′（Booth 雙指標的原始性判定）**
`least_rotation` 在比較 i、j 兩個旋轉時，若前 k 字元相等而第 k+1 字元 i 較大，就丟棄 i..i+k。
這些 i+m 的旋轉嚴格大於對應的 j+m 旋轉，所以被丟棄的下標永遠不是最小旋轉。
不變式：[0, max(i,j)) 中除 i、j 外的下標都已被丟棄。
* 若 w 非原始，最小旋轉至少有兩個位置，且永不被丟棄，所以迴圈不可能因 i ≥ n 或 j ≥ n 結束，只能因 k = n 結束。
* 反之，k = n 表示兩個相異旋轉相等，即 w 非原始。
* 所以回傳 −1 ⇔ w 非原始；否則回傳的 q 是唯一最小旋轉，w′ 是 ≺ 下的 Lyndon 字，因而 unbordered。

**引理 1（ω 字的 Lyndon array）** w 原始。對 0 ≤ i < n，w′^ω 在 i 的 λ 等於 w′ 單獨計算的 λ(i)，且 ≤ n−i。
這對任何以 w′ 開頭、後面接 w′^ω 的前綴（再加最小哨兵）的文字都成立。
* 證明：設 Lyndon 字 u = w′[i..n)·x 越過 n，x 非空且是 w′^ω 的前綴（或其前綴後接哨兵）。
* w′[i..n) 是 Lyndon 字的真後綴，所以它 > w′ 且不是 w′ 的前綴，兩者在某個 k < n−i 第一次不同，且 w′[i+k] > w′[k]。
* 若 |x| > k，則 x[k] = w′[k] < u[k]，得 x < u，與「Lyndon 字小於其真後綴」矛盾。
* 若 |x| ≤ k（或 x 在 k 之前碰到哨兵），x 是 u 的 border 或 x < u，同樣矛盾。
* 因此 λ 不越過 n，並與有限字 w′ 的值一致；以最小哨兵結尾時 λ(i) = NSS(i) − i（Hohlweg–Reutenauer）。
* EF 的 decreasing pass（標準序、哨兵最小）在 `0 w′ 0` 上正是計算 NSS，以及 (i, NSS(i)) 的前向、後向 LCE（含位置 i 自身）。

**引理 2（截斷 LCE 的補全）** EF 的 LCE 碰到哨兵時，在 w′^ω 中的真值如下。令 d = λ(i)，i₀ = i−1（0 起算）。
* 前向在 i₀+d+r = n 停：真值 = r + LCE_ω(n−d, 0)。因 w′ unbordered，LCE(w′[n−d..n), w′) < d，比較不會再繞圈。這等於 Z_{w′}[n−d]。
* 後向在 l = i₀+1 停：接著比 w′[n−1] 與 w′[d−1]，真值 = l + (w′ 與 w′[0..d) 的最長共同後綴)，同理 < d。這等於反轉字的 Z[n−d]。
* i₀+d = n（root 是 w′ 的後綴）：EF 兩個 LCE 都從哨兵開始，結果是 0，需重算。
  - 前向 = LCE(w′[n−d..n), w′)。
  - 後向 = [w′[i₀] = w′[0]]·(1 + w′[0..i₀) 與 w′ 的共同後綴)。後者 < i₀，因為 w′ unbordered，不會再繞圈。
* 實作先用直接比較回答，每次 < d 字元；累計比較超過 n 字元時才一次建好兩個 Z 陣列。兩條路徑都精確，測試會強制走每一條。

**引理 3（Lyndon root；Bannai 等，Runs Theorem）**
* 設 ρ = (s, e, p) 是 w^ω 中週期 p ≤ n/2 的 run。w 原始，所以 ρ 有限：長度 < n + p − gcd(n,p)，否則由 Fine–Wilf，w 有週期 gcd(n,p) < n。
* 取序 ≺ 使 w^ω[e+1] ≺ w^ω[e+1−p]。ρ 在 ≺ 下的每個 Lyndon root T[i..i+p)（s < i）都滿足 λ_≺(i) = p。
* 長度 ≥ 2p 保證這樣的 i 存在，且 i ≤ s+p，i+p−1 ≤ e。

**定理（cr 正確）** cr 標記為 bordered 的旋轉，正好是 w 中有 border 的旋轉。
* 完備性：
  - 若旋轉 r 有 border，取以 r 為中心、半長最小的平方 uu。u 是原始的（否則 u = v^j，vv 也以 r 為中心且更短），所以 uu 落在 w^ω 中週期 p = |u| ≤ n/2 的 run ρ 內。
  - 由引理 3，在對應的序 ≺ 下，ρ 有一個 Lyndon root 起點 i，λ_≺(i) = p。把 i 平移到 [q, q+n)，對應 w′ 的 i₀ = (i − q) mod n。
  - 由引理 1，EF 在 `0 w′ 0` 上得到 d = p；由引理 2，補全後的 (l, r) 等於 ρ 在 w′^ω 中的真實延伸。
  - 因此 cr 標記中心區間 [i₀−l+1+d, i₀+r]（再平移 q，mod n），也就是 ρ 的全部平方中心，其中包含 r。
* 健全性：每個被標記的區間都來自真實的循環重複，週期 d ≤ n/2，長度 l+r+d−1 ≥ 2d，所以每個被標記的中心確實有半長 d 的平方。
* 非原始輸入由引理 0(b) 與引理 0′ 處理。
* 差分陣列累加後計數為 0 ⇔ 未被任何區間覆蓋。區間長度 < n，實作仍保留 ≥ n 的防禦分支。

## 3. 複雜度

每個方向的成本（兩方向依序執行，共用 buffer）：

| 步驟 | 時間 | 空間（bytes） |
|---|---|---|
| Booth 最小旋轉 ×2 | O(n)，≤ 4n 次比較 | 0 |
| 建 `0 w′ 0` | O(n) | n+2 |
| EF NSS/LCE pass | O(n)（EF 定理：NSS 與 LCE 合計線性） | first_edge 4(n+3) + edges 16(n+2)（預留）+ 3×4(n+2) + 兩個 stack 各 ≤ 4(n+2) |
| 補全截斷 LCE | 直接比較；累積比較數超過門檻 n 後改建 Z 表（O(n)） | Z 陣列 8n + 反向字串 n（只有建表時） |
| 差分覆蓋（每個候選 O(1)） | O(n) | 4(n+1) |
| 輸出 indicator | O(n) | n/8 |

合計時間 O(n)。空間 O(n)：同時保留的 buffer 最壞約 54.125n + O(1) bytes（例：w = a^{n−1}b 時兩個 stack 都長到約 n 個元素，且會建 Z 表），n=2^24 約 866 MiB。這是靜態配置估算，不是量到的 RSS；另未計入輸入字串、兩個 stack 的 `vector` 擴容（`pop_back()` 不釋放容量，最壞再多約 8n）與配置器開銷。

截斷 LCE 的預算是「切換門檻」而不是硬上限：程式先完成一次查詢再扣預算，所以最後一次查詢可能超出（例：`aabab` 第一個方向累積 6 次比較才切換，n=5）。超出量最多一次 O(n) 的查詢，之後改用 Z 表，所以總時間仍是 O(n)，也不影響正確性。

原 EF原 EF 在 2n+2 個符號上執行，約 72n bytes，外加 12 bytes × run 數的 run 清單。
在 cr 中，「matching core」（EF pass）與「reporter」（差分寫入）合為一次 O(1)/候選的操作，沒有 propagation 階段。

## 4. 與既有方法的關係（未主張新穎性）

* 以兩個字母序的 Lyndon root 找出所有 runs：Bannai 等（Runs Theorem, SICOMP 2017）；EF 的線性 NSS 演算法：Ellert & Fischer（ICALP 2021）。
* 「從 Lyndon 旋轉開始，w^ω 的 Lyndon 分解是 w′w′w′…」是 Lyndon 分解的古典性質；本文的引理 1、2 只是把它寫成這裡需要的形式。
* 因此 cr 是既有技術的組合與工程化：循環化、截斷 LCE 補全、差分覆蓋。在系統性文獻回顧之前不主張新穎性。

## 5. 驗證

* 窮舉：σ=2 n ≤ 16、σ=3 n ≤ 10、σ=4 n ≤ 8，對直接定義的 brute force。3 種 wrap budget（預設、0 = 先建 Z、1 = 幾乎立刻建 Z），Scratch 跨字重用。
* 極端位元組（1、127、255）測試補數序；Fibonacci、Thue–Morse、a^{n−1}b、a^n、週期 + 1–2 處擾動，n ≤ 200，對 brute force。
* n ≤ 3×10⁵ 的隨機（σ 2–52）與結構化輸入，對 EF 的完整 indicator。
* 兩條 wrap 路徑都被觸發（計數器斷言）；零位元組會被拒絕。Release 完整測試 122/122 通過；libc++ hardened 建置只跑 cr 專屬的 6 個測試（6/6 通過），不是 122 項全部。
* n=2^24：7 個 σ + 6 個結構族，與 legacy sieve4、EF 逐位元比較，含強制 Z 表路徑（`verification_out/large-bitvectors.jsonl`，13/13 零差異）。
  注意：共用產生器 `bench_common.h` 的 `thue_morse_prefix` 實際做的是 T ← T T T̄（`a` → `aab`），不是 Thue–Morse 的 T ← T T̄。標為 `thue_morse` 的大型比對（以及 `run_circular_runs.py --stress` 的同名族）仍是有效的逐位元比對，只是字串不是 Thue–Morse，所以不能算作 n=2^24 的 Thue–Morse 驗證。真正的 Thue–Morse 只在單元測試（n ≤ 200 與 n ≤ 3×10⁵）中驗證過。2026-10-20 量測結束後已修正產生器（T ← T T̄）；真正 Thue–Morse 的 n=2^24 逐位元比對在 `verification_out_thue_morse/`，stress 量測在 `benchmarks/results/circular_runs_thue_morse_2026-10-20/`。修正前的 `circular_runs_stress_2026-10-20/` 與 `crossing_batch_stress_2026-10-19/` 中標為 `thue_morse` 的族仍是 T T T̄ 字串。
