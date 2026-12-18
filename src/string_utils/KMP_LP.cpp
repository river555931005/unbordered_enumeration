#include "KMP_LP.h"

// An O(n log n) algorithm for finding all repetitions in a string
// doi: 10.1016/0196-6774(84)90021-X, section_2 (algorithm_1 and 2)
// LP[i] is the length of the LCP of pattern and text[1...n] (n = |LP|)
void KMP_LP_pattern(std::vector<int> &LP, std::string_view pattern) {
    int n = pattern.size(), j = 0;

    LP[0] = n;

    if (n > 1) {
        j = 0;
        while (j + 1 < n && pattern[j] == pattern[j + 1]) {
            j++;
        }
        LP[1] = j;

        int k = 1, len = 0;

        for (int i = 2; i < n; i++) {
            len = k + LP[k] - i; // [i, k+LP[k]-1]
            if (LP[i - k] < len) {
                LP[i] = LP[i - k];
            } else {
                if (i >= k + LP[k] - 1) {
                    j = 0;
                } else {
                    j = len - 1;
                }

                while (j + i < n && pattern[j] == pattern[j + i]) {
                    j++;
                }
                LP[i] = j;
                k = i;
            }
        }
    }
}

void KMP_LP_text(std::vector<int> &LP, std::string_view pattern, std::string_view text) {
    std::vector<int> pattern_scratch;
    KMP_LP_text(LP, pattern, text, pattern_scratch);
}

void KMP_LP_text(std::vector<int> &LP, std::string_view pattern, std::string_view text,
                 std::vector<int> &LP_pattern) {
    int m = pattern.size();
    // KMP_LP_pattern writes every entry, so zero-filling first is pure waste;
    // at these sizes the fill was a measurable share of the call.
    LP_pattern.resize(m);
    KMP_LP_pattern(LP_pattern, pattern);
    KMP_LP_text_preprocessed(LP, pattern, text, LP_pattern);
}

void KMP_LP_text_preprocessed(std::vector<int> &LP, std::string_view pattern, std::string_view text,
                              const std::vector<int> &LP_pattern) {
    int m = pattern.size(), n = LP.size(), l = text.size(), j = 0;
    const int pattern_size = m;

    // necessary because k start at 1
    while (j < m && j < l && pattern[j] == text[j]) {
        j++;
    }
    LP[0] = j;

    if (n > 1) {
        // modified for the case pattern == text
        j = 0;
        while (j < m && j + 1 < l && pattern[j] == text[j + 1]) {
            j++;
        }
        LP[1] = j;

        int k = 1, len = 0;

        for (int i = 2; i < n; i++) {
            len = k + LP[k] - i; // [i, k+LP[k]-1]
            if (i - k < pattern_size && LP_pattern[i - k] < len) {
                // std::cout << i << ",a" << "\n";
                LP[i] = LP_pattern[i - k];
            } else {
                if (i >= k + LP[k] - 1) {
                    j = 0;
                } else {
                    j = len - 1;
                }

                while (j < m && j + i < n && j + i < l && pattern[j] == text[j + i]) {
                    j++;
                }
                LP[i] = j;
                k = i;
            }
        }
    }
}

void KMP_LS_pattern(std::vector<int> &LS, std::string_view pattern) {
    int n = pattern.size(), j = 0;

    LS[n - 1] = n;

    if (n > 1) {
        j = 0;
        while (n - 2 - j >= 0 && pattern[n - 1 - j] == pattern[n - 2 - j]) {
            j++;
        }
        LS[n - 2] = j;

        int k = n - 2, len = 0;

        for (int i = n - 3; i >= 0; i--) {
            len = i - k + LS[k];           // [k-LS[k]+1, i]
            if (LS[i + n - k - 1] < len) { // i+(n-1-k)
                LS[i] = LS[i + n - k - 1];
            } else {
                if (i <= k - LS[k] + 1) {
                    j = 0;
                } else {
                    j = len - 1;
                }

                while (i - j >= 0 && pattern[n - 1 - j] == pattern[i - j]) {
                    j++;
                }
                LS[i] = j;
                k = i;
            }
        }
    }
}

void KMP_LS_text(std::vector<int> &LS, std::string_view pattern, std::string_view text) {
    std::vector<int> pattern_scratch;
    KMP_LS_text(LS, pattern, text, pattern_scratch);
}

void KMP_LS_text(std::vector<int> &LS, std::string_view pattern, std::string_view text,
                 std::vector<int> &LS_pattern) {
    int m = pattern.size();
    // Same as above: KMP_LS_pattern fills every entry.
    LS_pattern.resize(m);
    KMP_LS_pattern(LS_pattern, pattern);
    KMP_LS_text_preprocessed(LS, pattern, text, LS_pattern);
}

void KMP_LS_text_preprocessed(std::vector<int> &LS, std::string_view pattern, std::string_view text,
                              const std::vector<int> &LS_pattern) {
    int m = pattern.size(), n = LS.size(), l = text.size(), j = 0;
    const int pattern_size = m;

    // necessary because k start at n-2
    while (m - 1 - j >= 0 && l - 1 - j >= 0 && pattern[m - 1 - j] == text[l - 1 - j]) {
        j++;
    }
    LS[n - 1] = j;

    if (n > 1) {
        j = 0;
        while (m - 1 - j >= 0 && l - 2 - j >= 0 && pattern[m - 1 - j] == text[l - 2 - j]) {
            j++;
        }
        LS[n - 2] = j;

        int k = n - 2, len = 0;

        for (int i = n - 3; i >= 0; i--) {
            len = i - k + LS[k];                                                   // [k-LS[k]+1, i]
            const int pattern_index = i + m - k - 1;
            if (pattern_index >= 0 && pattern_index < pattern_size &&
                LS_pattern[pattern_index] < len) {
                LS[i] = LS_pattern[i + m - k - 1];
            } else {
                if (i <= k - LS[k] + 1) {
                    j = 0;
                } else {
                    j = len - 1;
                }

                while (m - 1 - j >= 0 && l - n + i - j >= 0 &&
                       pattern[m - 1 - j] == text[l - n + i - j]) {
                    j++;
                }
                LS[i] = j;
                k = i;
            }
        }
    }
}
