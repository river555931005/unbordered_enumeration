# LZ Master 完整優化消融：理論、正確性與實測

## 1. 實驗問題與符號

令原始 word 長度為 `n`，LZ parser 實際處理的字串為 `ww$`，長度

```text
m = 2n + 1.
```

令 `z` 為 `ww$` 的 greedy LZ phrase 數，`u` 為這個 word 的 unbordered
rotations 數，`p_sigma = u/n`。本實驗的主要指標是

```text
ns per implicit output =
    (完整 indicator 建構時間 + indicator 掃描時間) / u.
```

一個 implicit output 是 indicator 中一個為真的 rotation；不建立長度 `n` 的
rotation string。測試輸入的生成不在計時區內，因為六個方法使用完全相同的輸入。

## 2. 六個完整 factorial variants

| 代號 | LZ factorization | boundary crossing |
|:---|:---|:---|
| `00` | SA → PLCP/LCP → 全位置 LPF → greedy phrases | left/right 分開 |
| `0B` | 同 `00` | shared LP/LS preprocessing |
| `A0-linked` | SA → reverse deletion linked list → PSV/NSV → phrase-start LCE | left/right 分開 |
| `AB-linked` | linked-list A | shared B |
| `A0-stack` | SA → KKP3 in-place monotone stack → PSV/NSV → phrase-start LCE | left/right 分開 |
| `AB-stack` | stack A | shared B |

過去只測 `00 → A0 → AB`，缺少 `0B`，所以不能分離 A、B 與 interaction；也缺少
`A0-stack`，所以 stack 的收益會和 shared crossing 混在一起。這次六條路徑都存在。

## 3. 為什麼 A 是正確的

### 3.1 只需 suffix-array 中的兩個鄰居

在文字位置 `i`，合法 source 必須滿足 `j < i`。把所有 `j < i` 的 suffix 依
lexicographic order 排序後，suffix `i` 與任何非相鄰 suffix 的 LCP，不可能大於它
與該方向最近鄰居的 LCP。原因是 suffix array 上兩 suffix 的 LCP 等於兩者之間
LCP interval 的最小值；往更遠處走只會加入更多限制，不會得到更大的 LCP。

因此 LPF 只需比較：

```text
PSV_text[i]：i 在合法 suffix 集合中的 lexicographic predecessor
NSV_text[i]：i 在合法 suffix 集合中的 lexicographic successor
LPF[i] = max(LCE(i, PSV_text[i]), LCE(i, NSV_text[i])).
```

### 3.2 為什麼只在 phrase start 比較

Greedy LZ 在 phrase start `s_k` 得到最長 previous factor 後，下一次查詢直接跳到
`s_{k+1}=s_k+LPF[s_k]`。phrase 內部位置的 LPF 從未被讀取，所以 `00` 先算所有
`m` 個 LPF 是額外工作。

A 只做每個 phrase start 的兩次 LCE。對一個長度 `L_k` 的 phrase，兩個候選各自
最多成功比較 `L_k` 個字元，再各有一次 mismatch；因此所有 phrase 的直接比較可由

```text
successful comparisons <= 2 * sum(L_k) = 2m
mismatches <= 2z
```

界定，仍然是線性時間。

### 3.3 linked-list reverse deletion invariant

一開始 linked list 按 suffix-array rank 串起全部 suffix。按文字位置
`m-1, m-2, ..., 0` 刪除：處理位置 `i` 時，比 `i` 大的位置已刪除，list 中恰好只剩
合法 previous sources `0..i`。`i` 節點的前後鄰居就是所需 PSV/NSV，記錄後再把節點
從 list splice 掉。每個節點只刪一次，總時間 `Theta(m)`。

### 3.4 KKP3 stack invariant

依 SA 順序掃描 text position，維持嚴格遞增的 monotone stack。每個 position push
一次、pop 一次；pop 時目前值是它的 NSV，pop 後的 stack top 是 PSV。已掃過的 SA
prefix 不再需要，所以直接把它覆寫成 stack，不需要額外 stack array。

兩種 A 產生相同的候選定義；ties 時 source 位置可以不同，但 longest length、greedy
phrase boundaries 與最後 indicator 相同。

## 4. linked list 與 stack 快在哪裡

忽略輸出 phrase arrays，以 32-bit index 計算候選建構的主要空間：

| 方法 | 同時保留的長度 `m` arrays | 約略 bytes |
|:---|:---|---:|
| linked reverse deletion | SA, ISA, previous, next, PSV, NSV | `24m` |
| KKP3 in-place stack | SA/stack, PSV, NSV | `12m` |

linked 需要透過 `ISA[position]` 找 rank，再對 `previous/next` 做資料相依且較分散的
splice。stack 主要是 SA 的連續掃描，工作集合減半；因此大 `m`、超過 cache 後通常
更快。小 `m` 時 stack 的 while/pop branch 與量測雜訊可能抵銷收益，所以不是每一點
都保證勝 linked。

在 `n=262,144`，stack 的 PSV/NSV candidate phase 相對 linked 減少：

| sigma | candidate phase reduction |
|---:|---:|
| 2 | 41.8% |
| 3 | 33.5% |
| 4 | 45.1% |
| 26 | 39.0% |

## 5. 為什麼 B 是正確且更快的

對每個 LZ boundary，原本 left-crossing 與 right-crossing 分開呼叫。兩者實際需要
相同的兩個 pattern tables：

```text
LP(right)
LS(left)
```

分開版本會各建兩次：left routine 內一次、right routine 內再一次。shared 版本先各
建一次，left candidate reporting 完成後，重用 workspace buffer 做 right text scan。
候選判斷的不等式、offset 與 report 內容不變，所以結果相同。

若只計主要線性 passes，令 boundary window 長度為 `ell+r`：

```text
separate: LP(right) 兩次 + LS(left) 兩次 + 2 個 text scans + 2 個 candidate scans
shared:   LP(right) 一次 + LS(left) 一次 + 2 個 text scans + 2 個 candidate scans.
```

shared 另外能在 coverage 已完整時，於某個 candidate report 後立即停止；分開版本要到
兩個方向或整個 boundary 結束才檢查。因此實測 crossing phase 的收益可以超過單純
pass-count 所預測的比例。

在 `n=262,144`，B 單獨套用於 `00` 時，crossing phase 減少 24.6%–37.2%；套用於
linked A 後減少 31.3%–39.1%。

## 6. 理論成本比較

所有 variants 都是線性 LZ construction；差別在常數、memory traffic 與 crossing
重複工作：

| variant | factorization 的主要額外工作 | crossing |
|:---|:---|:---|
| `00` | PLCP `m` + LCP `m` + 全位置 LPF reduction `m` | 重複 LP/LS pattern preprocessing |
| `0B` | 同 `00` | pattern preprocessing 共用 |
| linked A | 5 個候選 arrays 的初始化/存取 + phrase-start LCE | 依 0/B 決定 |
| stack A | 2 個候選 arrays + SA 原地 push/pop + phrase-start LCE | 依 0/B 決定 |

對 uniform random words，若 `p_sigma` 不隨 `n` 趨近 0，則 `u=p_sigma n`，所以

```text
T_per_output ~= C_variant(sigma) * n / (p_sigma * n)
             = C_variant(sigma) / p_sigma
             = amortized Theta(1).
```

這也說明 sigma 為何不能忽略：它同時影響 unbordered density、LZ phrase 長度、
boundary 數量與 crossing window。

## 7. 實驗設定

- `sigma = 2, 3, 4, 26`
- `n = 1,024, 4,096, 16,384, 65,536, 262,144`
- 每個 `(sigma,n)` 三個獨立 seed
- process 固定在單一 CPU core
- 六個方法輪換執行順序，取 3 或 5 次的中位數
- 完整 backend、indicator 建構與 indicator scan 在計時區內
- input sampling/canonicalization 與 explicit string materialization 不在計時區內
- 六個 variants 每一個 run 的 output count 與 checksum 均完全相同

## 8. n = 262,144 的完整結果

單位為 microseconds per implicit output：

| sigma | `00` | `0B` | `A0-linked` | `AB-linked` | `A0-stack` | `AB-stack` |
|---:|---:|---:|---:|---:|---:|---:|
| 2 | 1.882 | 1.471 | 1.808 | 1.435 | 1.618 | 1.329 |
| 3 | 0.878 | 0.692 | 0.802 | 0.650 | 0.813 | 0.640 |
| 4 | 0.702 | 0.547 | 0.604 | 0.465 | 0.587 | 0.460 |
| 26 | 0.367 | 0.314 | 0.341 | 0.293 | 0.311 | 0.279 |

對應的 `p_sigma` 中位數：

| sigma | unbordered density `p_sigma` |
|---:|---:|
| 2 | 0.267 |
| 3 | 0.557 |
| 4 | 0.688 |
| 26 | 0.960 |

因此不能只由不同 sigma 的 `us/output` 直接判斷 backend 本身做了多少工作；高 sigma
的分母也更大。factorial 百分比使用相同輸入與相同 output count，相除時沒有這個問題。

## 9. A、B 與 interaction

在 `n=262,144`：

| sigma | A implementation | A saving, B=0 | B saving, A=0 | B saving after A | AB combined |
|---:|:---|---:|---:|---:|---:|
| 2 | linked | 3.9% | 21.8% | 20.7% | 23.8% |
| 2 | stack | 14.0% | 21.8% | 17.8% | 29.4% |
| 3 | linked | 8.7% | 21.2% | 18.9% | 25.9% |
| 3 | stack | 7.4% | 21.2% | 21.2% | 27.0% |
| 4 | linked | 13.8% | 22.0% | 23.1% | 33.7% |
| 4 | stack | 16.3% | 22.0% | 21.6% | 34.4% |
| 26 | linked | 7.0% | 14.3% | 14.2% | 20.2% |
| 26 | stack | 15.3% | 14.3% | 10.1% | 23.8% |

interaction 定義為

```text
I = (T_AB - T_A0 - T_0B + T_00) / T_00.
```

這些資料點的 interaction 多為正值，表示 A、B 的總收益有部分重疊：A 改變 phrase
construction 的成本，但不消除 crossing；B 消除 crossing 中的重複 preprocessing，
但總時間中還有共同的 SA、coverage、propagation 與 scan，所以百分比不能直接相加。

## 10. 結論

1. 最大且最穩定的單項改善是 B：完整時間通常減少約 14%–22%，其 crossing phase
   本身減少約 25%–39%。
2. A 的收益依 implementation、sigma、n/cache regime 而變。linked 仍省掉
   PLCP/LCP/全 LPF；stack 再把候選工作集合由 `24m` bytes 降為 `12m` bytes。
3. 在本次最大 `n`，`AB-stack` 是四個 sigma 都最快的 variant，相對 `00` 快
   23.8%–34.4%。
4. `AB` 的收益不能由舊的 `00 → A0 → AB` 三點實驗正確拆分；`0B` 證明 B 單獨就
   貢獻了大部分穩定收益，完整 factorial 才能看出 A、B 的條件效果與 overlap。
