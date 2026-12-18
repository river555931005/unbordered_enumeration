#pragma once

#include "repetition.h"
#include "../string_utils/KMP_LP.h"
#include <algorithm>
#include <cassert>

// Experimental only. Logical lengths deliberately do not come from vector.size().
// The recurrences and clipping match KMP_LP.cpp, including its special first two
// cells. Emit in increasing index order so left-crossing report order is unchanged.
namespace crossing_experimental {
template <typename Emit>
void lp_text(std::vector<int> &lp, int n, std::string_view pattern,
             std::string_view text, const std::vector<int> &z, Emit &&emit) {
    const int m = static_cast<int>(pattern.size()), l = static_cast<int>(text.size());
    int j = 0;
    while (j < m && j < l && pattern[j] == text[j])
        ++j;
    lp[0] = j;
    if (emit(0, j)) return;
    if (n <= 1) return;
    j = 0;
    while (j < m && j + 1 < l && pattern[j] == text[j + 1])
        ++j;
    lp[1] = j;
    if (emit(1, j)) return;
    int k = 1;
    for (int i = 2; i < n; ++i) {
        const int len = k + lp[k] - i;
        if (i - k < m && z[i - k] < len) {
            lp[i] = z[i - k];
        } else {
            j = i >= k + lp[k] - 1 ? 0 : len - 1;
            while (j < m && j + i < n && j + i < l && pattern[j] == text[j + i])
                ++j;
            lp[i] = j;
            k = i;
        }
        if (emit(i, lp[i])) return;
    }
}

inline void ls_text(std::vector<int> &ls, int n, std::string_view pattern,
                    std::string_view text, const std::vector<int> &z) {
    const int m = static_cast<int>(pattern.size()), l = static_cast<int>(text.size());
    int j = 0;
    while (m - 1 - j >= 0 && l - 1 - j >= 0 && pattern[m - 1 - j] == text[l - 1 - j])
        ++j;
    ls[n - 1] = j;
    if (n <= 1) return;
    j = 0;
    while (m - 1 - j >= 0 && l - 2 - j >= 0 && pattern[m - 1 - j] == text[l - 2 - j])
        ++j;
    ls[n - 2] = j;
    int k = n - 2;
    for (int i = n - 3; i >= 0; --i) {
        const int len = i - k + ls[k];
        const int pattern_index = i + m - k - 1;
        if (pattern_index >= 0 && pattern_index < m && z[pattern_index] < len) {
            ls[i] = z[i + m - k - 1];
        } else {
            j = i <= k - ls[k] + 1 ? 0 : len - 1;
            while (m - 1 - j >= 0 && l - n + i - j >= 0 &&
                   pattern[m - 1 - j] == text[l - n + i - j])
                ++j;
            ls[i] = j;
            k = i;
        }
    }
}

template <typename Reporter, typename Stop>
void both(int offset, std::string_view left, std::string_view right,
          std::string_view text, CrossingWorkspace &w, Reporter &report,
          Stop &stop, bool reuse, bool fused) {
    const int a = static_cast<int>(left.size()), b = static_cast<int>(right.size());
    assert(a > 0 && b > 0);
    auto size_for = [reuse](std::vector<int> &v, int n) {
        if (!reuse || v.size() < static_cast<std::size_t>(n)) v.resize(n);
    };
    size_for(w.pattern, b);
    KMP_LP_pattern(w.pattern, right);
    size_for(w.lp, a);
    size_for(w.ls, a);
    auto candidate = [&](int i, int value) {
        if (i == 0) {
            if (value < a) return false;
            report(offset - a, offset + value - 1, a);
        } else {
            if (w.ls[i - 1] + value < a - i) return false;
            report(offset - w.ls[i - 1] - a + i, offset + value - 1, a - i);
        }
        return stop();
    };
    if (fused) {
        KMP_LS_pattern(w.ls, left);
        lp_text(w.lp, a, right, text, w.pattern, candidate);
        if (stop()) return;
    } else {
        lp_text(w.lp, a, right, text, w.pattern, [](int, int) { return false; });
        KMP_LS_pattern(w.ls, left);
        for (int i = 0; i < a; ++i)
            if (candidate(i, w.lp[i])) return;
    }
    size_for(w.lp, b);
    ls_text(w.lp, b, left, text, w.ls);
    // Keep right-crossing report order unchanged; do not fuse the reverse scan.
    for (int i = 0; i + 1 < b; ++i) {
        if (w.lp[i] + w.pattern[i + 1] >= i + 1) {
            report(offset - w.lp[i], offset + i + w.pattern[i + 1], i + 1);
            if (stop()) return;
        }
    }
    if (w.lp[b - 1] >= b)
        report(offset - w.lp[b - 1], offset + b - 1, b);
}
} // namespace crossing_experimental
