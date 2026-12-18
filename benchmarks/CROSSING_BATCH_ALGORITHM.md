# Crossing / run-structure：P、T、B 三因子的演算法、正確性與複雜度

分支 `claude/crossing-batch-research`（worktree `.worktrees/batch`）。新程式全部是 opt-in：
`src/run_structure/crossing_batch.h`、`crossing_batch_impl.h`；Auto 與既有列舉值的路徑未改。
既有的 `codex/crossing-certificate-sieve` 未提交工作已先原樣快照為本分支第一個 commit（74a8211），
另有 tar 備份 `D:/SII/unbordered_backup_2026-10-19_dirty_tree.tgz`。

## 0. 記號與既有流程

對長度 n 的 primitive Lyndon parent w，T = w·w·$（N = 2n+1）。旋轉 r 有 border ⇔ T 中存在以
c = r（取代表 c ∈ [⌊n/2⌋, ⌊n/2⌋+n)）為中心、半長 p ≤ ⌊n/2⌋ 的平方 T[c−p..c) = T[c..c+p)。
稱 (c,p) 為 **atom**；witness (s,e,p) 代表 atoms {(c,p) : s+p ≤ c ≤ e−p+1}。

流程：SA → stack PSV/NSV 貪婪 LZ77（`SA_parsing_no_lcp_stack`）→ 每個相鄰 phrase 邊界做 crossing
（視窗 L = 前 2|f_{i−1}|+|f_i| 字元、R = f_i）→ witness 放入 bucket，並以 union-find coverage 標記中心 →
propagation：每個 copy phrase 把來源區間 [src, src+len−1] 內**整筆被包含**的 witness 平移 → indicator。

三個必要基準都在同一條共同管線中呼叫**未修改**的邊界函式：shared（`find_both_repetitions_shared_impl`）、
demand（`cd_boundary`，cap=n/2，預算 8(a+b)）、sieve4（`cc_boundary<4>`）。

## 1. 因子 P：中心最小值表示（witness 壓縮與 propagation）

**來源聲明**：以「每個中心只傳最短平方」取代 witness 平移的想法，已見於本專案未合併的 commit
`2bfb669`（branch `codex/run-indicator-propagation`，2026-07-30，舊版管線、全域 heap sweep，
無評估紀錄）。本次是重新設計並整合到目前 stack 管線、加上證明與完整消融，不宣稱是新想法。

資料：M[0..N)，M[c] = 目前已知以 c 為中心的平方之最小半長（INT_MAX = 無）。

1. crossing 報告 (s,e,p)（p ≤ ⌊n/2⌋ 才保留，與原 store 相同）。中心區間 [lo,hi] = [s+p, e−p+1]。
   若 hi−lo < 32：直接 M[c] = min(M[c],p)。否則放入 long list；加入時以單調堆疊丟棄被支配者
   （x 支配 y ⇔ x.p ≤ y.p 且 [y.lo,y.hi] ⊆ [x.lo,x.hi]）。
2. paint：若 long list 的總格數 ≤ 2·覆蓋寬度，直接取 min；否則以 period 做 LSD radix 排序
   （穩定、2×16 bit），依 period 遞增用「下一個未完成格」union-find 塗色——每格至多被 long
   witness 降低一次。
3. propagation：phrase 由左到右、每個 phrase 內中心由左到右：
   對 copy phrase（來源 src、長 len、平移 off），c ∈ [src+1, src+len−1]，
   m = M[c]；若 m ≤ c−src 且 m ≤ src+len−c（以 c 為中心、半長 m 的平方落在來源內），
   則 M[c+off] = min(M[c+off], m)。
4. indicator：代表中心 c 未被標記 ⇔ M[c] = INT_MAX。

**引理 P1（最短平方足以代表）**：同中心的平方中半長最小者，其區間被所有同中心平方的區間包含。
故 (i) c 有 border ⇔ M[c] ≤ ⌊n/2⌋；(ii)「c 有某個平方落在來源區間 I 內」⇔「最短者落在 I 內」。

**引理 P2（讀取時已是最終值）**：off ≥ 1，故來源中心 c < c+off。對 M[c] 有貢獻的只有 crossing
（已全部完成）與包含 c 的 phrase（為目前 phrase 或更早的 phrase；目前 phrase 內 c 已先處理）。

**定理 P**：P 的 indicator 與原流程相同。
(⊇) 對原流程產生的任一 witness 之任一 atom (c,p)，以產生順序歸納證 M_final[c] ≤ p：crossing atom
直接寫入或 paint；被丟棄的 long witness 被另一個已保留者支配（同中心、period 不大）。平移 atom
(c,p) 來自原 witness W ⊆ 來源 I，故 (c−off,p) ∈ W 落在 I 內；由歸納 M[c−off] ≤ p，由 P1 最短者也在 I 內，
由 P2 讀到的是最終值，所以 M[c] ≤ p。
(⊆) P 的每個值都是真平方：crossing atom 是真平方；把來源內的真平方平移到逐字複製的 phrase 仍是真平方。
於是 cover_P ⊆ 真正有 border 的集合 = cover_orig（原演算法正確性）⊆ cover_P。∎

**更強的實測性質**：窮舉（二元 n ≤ 12、三元 n ≤ 7、結構字串 n ≤ 255，route 0 與 256 兩種）中，
M 在**每個中心**都等於暴力求得的「半長 ≤ ⌊n/2⌋ 最短平方」。這是測試，不另作一般性證明。

注意：P 不是「沒增加 coverage 就刪除」。M[c] 保留的最短平方同時決定 coverage 與 containment（P1），
被丟掉的只有被支配者。原流程「先完成 coverage 就提前停止」在 P 中不用：Lyndon parent 必有
K ≥ 1，該停止條件在本實驗輸入上本來就不會觸發。

## 2. 因子 T：兩端證書（only exact necessary conditions）

沿用 sieve4：p ≥ 3 時 q = 2（p<7）或 4（p≥7）；LP、LS 是原規則下的精確（含截斷）值；
近端區塊：LP ≥ q ⇒ R[0..q) 與對應文字相等；LS ≥ q ⇒ L 末 q 字元與對應文字相等。
sieve4：兩個近端區塊都不等 ⇒ LP+LS ≤ 2q−2 < p，排除。

T 只在「恰一個近端區塊相等」時加工：例如 LS 區塊不等，則 LS < q；以至多 q−1 次逐字比較求得精確 LS = x，
見證需要 LP ≥ m = p−x（m ≥ p−q+1 ≥ q），因此要求 LP 的上限 ≥ m 且「結尾於 m 的 q 字元區塊」相等，
否則排除。對稱情形相同。兩個測試都由 LP+LS ≥ p 推得，所以只排除非 witness；通過者仍做完整精確比較。
實作順序與 sieve4 相同（LP 區塊先、早接受），額外分支放在 cold function。

## 3. 因子 B：primitive-run 批次排除（一次跳過整段 period）

在左 pass 之前先執行右 pass 直到第一個 witness（probe），把它保留到左 pass 之後才報告——輸出順序不變。
設其為 (s,e,r)，[s,e] = [t−LS(r), t+r+LP(r)−1]。

**引理 B0**：r 是 T[s..e] 的最小週期。若有更小週期 ρ，Fine–Wilf（|[s,e]| ≥ 2r）⇒ ρ | r，且
LS(ρ)+LP(ρ) ≥ (e−s+1)−ρ ≥ ρ，故 ρ 也是較早的右側 witness，矛盾。因此根 u = T[s..s+r) primitive，
不同偏移 mod r 的旋轉互不相等：對 p ≢ 0 (mod r)，[s,e] 內任意連續 r 個比較 T[x] vs T[x+p] 必有不等。

**B1（右，需 LS(r) ≥ r）**：2r−1 ≤ p ≤ LP(r)、r∤p ⇒ LP(p) < r 且 LS(p) < r ⇒ LP+LS ≤ 2r−2 < p：無 witness。
**B2（右）**：p = kr ≤ r+LP(r) ⇒ LS(p) = LS(r)、LP(p) = r+LP(r)−p（run 兩端的不等或視窗截斷對 r、p 相同），
witness 恰為 (s,e,p) 當且僅當 e−s+1 ≥ 2p。
**B3（左，i ≥ 2）**：2r−1 ≤ p ≤ LS(r)−r、r∤p ⇒ 無 witness。
**B4（左，i ≥ 2）**：p = kr ≤ LS(r) ⇒ ls = LS(r)−p、lp = min(r+LP(r), p)（LP_text 的 a−i 截斷照原規則），
witness (s, min(e,t+p−1), p) 當且僅當 ls+lp ≥ p。

因此 [2r−1, 上界] 整段的非倍數**不逐一造訪**，倍數用 O(1) 閉式。
- 沒有 P 時：閉式 witness 依原順序報告——witness 串流與原版**逐筆、同順序相同**（已測）。
- 有 P 時：B2/B4 的 witness period ≥ r 且中心 ⊆ [s+r, e−r+1]（(s,e,r) 的中心），被支配，直接整段略過。
- 只對長度 ≥ 4r 的 run 啟動（較短的 run 至多一個倍數、B1/B3 範圍為空）。

## 4. 路徑選擇（#4 高重複輸入）

T、B 只有在可能出現長匹配時有用，而長匹配需要長視窗＝長 LZ phrase。LZ 本身就是免費的重複度訊號：
視窗 a+b ≥ 256 的邊界走 T/B 程式；較短視窗直接呼叫**未修改的 sieve4 `cc_boundary`**。
c000 與 c100 全部邊界也呼叫 `cc_boundary`，所以 c000 與 sieve4 的 crossing 指令相同；
因子效應是對真正的 sieve4 基準量測，不含重寫造成的偶發差異。路徑只影響速度，不影響正確性
（測試以 route = 0 強制所有視窗走 T/B，並以 256 測一般路徑）。

B 與 T 讓 almost-unary 一類輸入不再「先燒完 8(a+b) 直接比較預算才 fallback」：T 以 O(1) 排除一側長匹配、
B 以閉式處理整段倍數。

## 5. fallback、提前停止與 buffer

- 預算耗盡或 LP_text 初始 Z-box 溢出：左側從第一個未完成候選、右側從 p=1（此時右側尚未報告任何
  witness，probe 的結果尚未輸出）用原 KMP 表接續；右 pass 中途耗盡則從該 p 接續。不漏、不重複。
- stop：每次報告後檢查，與原版在同一筆 witness 停止（測試以 limit 0/1/2/5 檢查前綴相等）。
- buffer reuse：所有測試共用同一個 `RotationScratch` 跨長度、跨方法。

## 6. 複雜度（每個邊界視窗 a+b；Σ(a+b) ≤ 4N）

| 部分 | sieve4 | 加 T | 加 B | 加 P |
|---|---|---|---|---|
| 候選數 | ≤ a+b | 同 | ≤ a+b，run 段落 O(1)+倍數數 | 同左 |
| 每候選固定工作 | ≤2 次 q-byte 比較 | 另 ≤ q−1 字元＋2 次區塊 | 段落外同 | 同 |
| 直接比較 | ≤ 8(a+b) | 同 | 同 | 同 |
| fallback | ≤ 1 次 O(a+b) 建表 | 同 | 同 | 同 |
| 額外空間 | O(a+b) | 同 | O(1) | — |

crossing 匹配核心仍 O(N) 時間、O(max 視窗) scratch。

Reporter / coverage / propagation（W_c = crossing witness 數 ≤ Σ(a+b)，W_p = 原流程平移的 witness 數）：
- 原流程：bucket 插入 O(1)、coverage union-find（只有 path compression，攤銷 O(log N)）；propagation
  O(N + W_p)，W_p 無一般性的 O(N) 保證（Fibonacci n=2^21 實測 W_p ≈ 9.0M，N ≈ 4.2M）。
  空間 head/tail 8N bytes ＋ 每筆 16 bytes 節點（預留 2N 筆）。
- P：short witness ≤ 32 次寫入；long witness 支配堆疊攤銷 O(1)；paint 為 O(格數)（直接路徑）或
  O(W_long) radix ＋ path-halving union-find O((span+W_long) log N) 最壞（實測近線性）；propagation
  恰 Σ len ≤ N 次順序讀寫，與 W_p 無關；finish O(n)。空間 M 為 4N bytes，另 long list 與（必要時）
  span 長的 union-find 陣列。
本文件不宣稱整體嚴格線性；未插樁時間與分段量測另見結果報告。

## 7. 驗證

`tests/test_crossing_batch.cpp`（亦納入 `test_all` 與 libc++ hardened 版本）：
- 邊界層：二元 n ≤ 10 全部字串×全部切點×cap 0..n、三元 n=8 窮舉，budget 0/1/8/1024，
  T,B ∈ {0,1}：與**原始** `find_left/right_repetition` 串流逐筆同序相等；limit 早停前綴相等；
  skip 模式為原串流的子序列，且每筆刪除者被保留者支配。
- 週期、擾動（0/1/3 處）、隨機 σ ∈ {2,4,52,256} 邊界。
- 全字：二元 n ≤ 12、三元 n ≤ 7 窮舉，11 方法 × 3 計時模式 × budget 0/1/8 的 indicator 與獨立 KMP 相同；
  非 P 組合的 crossing 與 propagated witness 串流與 sieve4 逐筆同序相同；M 與暴力最短平方逐格相同。
- 結構字串（a^{n−1}b、Fibonacci、Thue–Morse、週期 2/3/7/n/8 及其 1 處／1% 擾動、7 種 σ 隨機，至 n=1500）對 KMP。
- 大輸入 n 至 2^18 各方法一致；n = 2^24、7 種 σ（獨立 seed 171300）完整 indicator 逐 bit 對 legacy sieve4
  與獨立的 Ellert–Fischer runs 後端（`verify_crossing_batch_large`）。
- 路徑覆蓋測試確保 B1–B4、T 遠端排除與 fallback 實際被執行。
