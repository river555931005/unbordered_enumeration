#include "repetition.h"
#include <algorithm>
#include <utility>
// #include <iostream>

namespace {

bool factor_less(const std::string &text, int first_begin, int first_end,
                 int second_begin, int second_end, bool inverse_order) {
    const int first_length = first_end - first_begin + 1;
    const int second_length = second_end - second_begin + 1;
    const int common_length = std::min(first_length, second_length);
    for (int offset = 0; offset < common_length; ++offset) {
        const auto first = static_cast<unsigned char>(text[first_begin + offset]);
        const auto second = static_cast<unsigned char>(text[second_begin + offset]);
        if (first != second) {
            return inverse_order ? first > second : first < second;
        }
    }
    return first_length < second_length;
}

// This stack is the implicit Lyndon forest from Bannai et al., Section 4.1.
// The interval recorded at i is the longest Lyndon word beginning at i.
std::vector<int> longest_lyndon_words(const std::string &text,
                                      bool inverse_order) {
    const int n = static_cast<int>(text.size());
    std::vector<int> lengths(n, 1);
    std::vector<std::pair<int, int>> forest;
    forest.reserve(n);

    for (int i = n - 1; i >= 0; --i) {
        int end = i;
        while (!forest.empty()) {
            const auto [next_begin, next_end] = forest.back();
            if (!factor_less(text, i, end, next_begin, next_end,
                             inverse_order)) {
                break;
            }
            end = next_end;
            forest.pop_back();
        }
        lengths[i] = end - i + 1;
        forest.emplace_back(i, end);
    }
    return lengths;
}

int common_prefix_length(const std::string &text, int first, int second) {
    const int n = static_cast<int>(text.size());
    int length = 0;
    while (first + length < n && second + length < n &&
           text[first + length] == text[second + length]) {
        ++length;
    }
    return length;
}

int common_suffix_length(const std::string &text, int first, int second) {
    int length = 0;
    while (first - length >= 0 && second - length >= 0 &&
           text[first - length] == text[second - length]) {
        ++length;
    }
    return length;
}

} // namespace

// for the concatenation of two strings tu, offset = |t|
void find_right_repetition(const int offset, const std::string &left, const std::string &right, std::vector<std::tuple<int, int, int>> &results) {
    int n = right.size();
    std::string concate = left+right;
    std::vector<int> LP(n, 0), LS(n, 0);
    KMP_LP_pattern(LP, right);
    KMP_LS_text(LS, left, concate);

    for (int i = 0; i+1 < n; i++) {
        if (LS[i]+LP[i+1] >= i+1) {
            results.push_back({offset-LS[i], offset+i+LP[i+1], i+1}); // {begin, end, period}
        }
    }
    if (LS[n-1] >= n) {
        results.push_back({offset-LS[n-1], offset+n-1, n}); // {begin, end, period}
    }
}

void find_left_repetition(const int offset, const std::string &left, const std::string &right, std::vector<std::tuple<int, int, int>> &results) {
    int n = left.size();
    std::string concate = left+right;
    std::vector<int> LP(n, 0), LS(n, 0);
    KMP_LP_text(LP, right, concate);
    KMP_LS_pattern(LS, left);

    if (LP[0] >= n) {
        results.push_back({offset-n, offset+LP[0]-1, n}); // {begin, end, period}
    }
    for (int i = 1; i < n; i++) {
        if (LS[i-1]+LP[i] >= n-i) {
            results.push_back({offset-LS[i-1]-n+i, offset+LP[i]-1, n-i}); // {begin, end, period}
        }
    }
}

// text.back() is the unique symbol, '$'
void find_all_repetition(const std::string text, std::vector<std::tuple<int, int, int>> &results) {
    find_all_repetition_sa(text, results, SuffixArrayBackend::Libsais);
}

void find_all_repetition(const std::string &text,
                         std::vector<std::tuple<int, int, int>> &results,
                         RepetitionBackend backend) {
    if (backend == RepetitionBackend::LyndonTree) {
        find_all_repetition_lyndon(text, results);
    } else {
        const SuffixArrayBackend sa_backend =
            backend == RepetitionBackend::OriginalDivsufsort
                ? SuffixArrayBackend::Divsufsort
                : backend == RepetitionBackend::OriginalLibsaisReusableContext
                    ? SuffixArrayBackend::LibsaisReusableContext
                    : SuffixArrayBackend::Libsais;
        find_all_repetition_sa(text, results, sa_backend);
    }
}

void find_all_repetition_sa(const std::string &text,
                            std::vector<std::tuple<int, int, int>> &results,
                            SuffixArrayBackend backend) {
    std::vector<int> s_vector, i_vector;
    // ST_parsing(text, s_vector, i_vector);
    SA_parsing(text, s_vector, i_vector, backend);

    int m = s_vector.size();
    // runs that cross the boundary
    for (int i = 2; i < m; i++) {
        std::string left, right;

        int left_len = 2*(s_vector[i-1]-s_vector[i-2]) + (s_vector[i]-s_vector[i-1]),
            left_begin = s_vector[i-1] - left_len + 1;
        if (left_begin < 0) {
            left = text.substr(0, s_vector[i-1]+1);
        } else {
            left = text.substr(left_begin, left_len);
        }
        right = text.substr(s_vector[i-1]+1, s_vector[i]-s_vector[i-1]);
        find_left_repetition(s_vector[i-1]+1, left, right, results);
        find_right_repetition(s_vector[i-1]+1, left, right, results);
    }

    std::vector<std::vector<std::tuple<int, int, int>>> tmp_results(text.size());
    for (auto r : results) {
        tmp_results[std::get<0>(r)].push_back(r);
    }

    // runs that are within a factor
    for (int i = 1; i < m; i++) {
        int len = s_vector[i]-s_vector[i-1], s = i_vector[i], e = s+len-1;
        if (s == -1) { continue; }
        for (int j = s; j < e; j++) {
            for (auto r : tmp_results[j]) {
                if (std::get<1>(r) <= e) {
                    int dif = s_vector[i-1]+1-s;
                    tmp_results[std::get<0>(r)+dif].push_back(
                        {std::get<0>(r)+dif, std::get<1>(r)+dif, std::get<2>(r)}
                    );
                }
            }
        }
    }

    results.clear();
    for (auto v : tmp_results) {
        for (auto r : v) {
            results.push_back(r);
        }
    }

    // std::sort(results.begin(), results.end());
    // auto last = std::unique(results.begin(), results.end());
    // results.erase(last, results.end());
}

void find_all_repetition_lyndon(
    const std::string &text,
    std::vector<std::tuple<int, int, int>> &results) {
    results.clear();
    const int n = static_cast<int>(text.size());
    if (n < 2) {
        return;
    }

    for (bool inverse_order : {false, true}) {
        const std::vector<int> lyndon =
            longest_lyndon_words(text, inverse_order);
        for (int root = 0; root < n; ++root) {
            const int period = lyndon[root];
            const int next = root + period;
            if (next >= n) {
                continue;
            }

            const int left = common_suffix_length(text, root - 1, next - 1);
            if (left > period) {
                continue; // root must be the leftmost L-root of this run
            }
            const int right = common_prefix_length(text, root, next);
            if (left + period + right >= 2 * period) {
                results.emplace_back(root - left, next + right - 1, period);
            }
        }
    }

    std::sort(results.begin(), results.end());
    results.erase(std::unique(results.begin(), results.end()), results.end());
}
