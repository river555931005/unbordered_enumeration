# 完整分層 CR 實驗

[五法比較與交點](report.md) · [逐點結果](all_points.md) · [演算法與證明](../../CR_SMALL_N_CERTIFICATES.md) · [C++ 實作](../../../src/run_structure/cr_full_hierarchy.h)

## 呼叫方式

以下示例假設字串長度 n 大於 0，alphabet 是按無號位元組嚴格遞增的非零字母表。

~~~cpp
#include "run_structure/cr_full_hierarchy.h"

void enumerate(int n, std::string_view alphabet) {
    cr_delta::FullHierarchy engine(n);
    circular_runs::detail::visit_lyndon_words(
        n, alphabet, alphabet.substr(0, 1),
        [&](std::string_view w, unsigned same) {
            const int count = engine.update(w, same);
            const auto &mask = engine.bits();
            // Consume (w, mask, count) before the next update.
            return false;
        });
}
~~~

每一個實例處理一個固定長度的 Lyndon 串流。呼叫端保證輸入為 Lyndon word。same 是與上一字共同前綴長度的下界，首筆傳 0。高估可能使證書失效，低估只會增加重算。固定字母表、完整字典序和準確的生成器資訊是均攤分析的條件。mask 的第 c 位若為 1，即從 c 開始的旋轉是無邊界字。保留引用到下次更新後會讀到新結果。

實作依照 [理論稿](../../CR_SMALL_N_CERTIFICATES.md) 第 8 節延後建立證書。每個 b 組第一次發生組內轉移時才認證，不會先使用剛跨入的新組。通過的層寬是連續的二次冪，故只需要 passed 和 blocked 兩個值。對固定半長 d，用滑動計數維護連續 d 對字元中有幾對在固定前綴內且不同，移動中心只需移除及新增一對。對任意半長的檢查仍覆蓋所有可能跨界中心。這使單層認證上界由逐對重比的 O(b³) 降成 O(b²)，短平方修補仍是 O(b³)。

## 正確性與重現

- check.cpp 是獨立檢查，從專案根目錄以 C++17 和 `-I src` 編譯，無計時。包含直接 border 定義、完整 CR、跨組和反向變動、64 位元分塊及高位元組等檢查。
- bench.cpp 在同一組輸入先進行五法集合驗證，再做無分段計時、最後做分段計時。輸入每行為 `sigma n repeats`，每個長度都完整遍歷。使用 cases.txt 保存的順序。每一個集合位元代表一種長度 n 的字，僅驗證輪使用。五法完整枚舉驅動程式為了沿用 Nielsen 的小寫英文字母表限制 σ 在 2 到 26，且要求 σⁿ 不超過 2³¹。FullHierarchy 本身不依賴這兩項限制。
- run.py 與 stages/repeat.py 是這次 OCI ARM 資料夾用的原始驅動程式。其相鄰 single-host 目錄提供原有專案基準來源、libsais 標頭及已編譯的 libsais.o。原始量測檔案保持唯讀使用。重跑須另用空白結果目錄。補測程式從同一份 bench.cpp 取出計時模板，重編譯後只跑第二、三輪分段計時。兩次執行的起訖時間和摘要存於各自的 manifest.json。
- 在包含兩批已回收資料的目錄中執行 `python -B analyze.py` 只讀取量測資料，核對 SHA-256、輸出數與事件守恆並重建報表和圖片。需要 Python、pandas 2 以上、numpy、matplotlib 與繁體中文字型。
- raw.csv 的 full、patch、attempts、successes、trivial、blocked_parent、blocked_full 由集合驗證輪記錄，在各輪重複顯示。僅以各組一筆彙總。levels.csv 是新版逐層事件數。原始 phases.csv 及 stages/repeats.csv 存整輪奈秒總數，stages_ns.csv 則已除以該輪實際輸出總數。

