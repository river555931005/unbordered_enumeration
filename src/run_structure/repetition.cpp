#include "repetition.h"
#include "../timing_profiler.h"
#include <algorithm>
// #include <iostream>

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
    TimingProfile &profile = timing_profile();
    std::vector<int> s_vector, i_vector;
    // ST_parsing(text, s_vector, i_vector);
    auto stage_start = TimingClock::now();
    SA_parsing(text, s_vector, i_vector);
    profile.repetition_sa_parsing_ns += elapsed_ns(stage_start);

    int m = s_vector.size();
    // runs that cross the boundary
    stage_start = TimingClock::now();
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
    profile.repetition_cross_boundary_ns += elapsed_ns(stage_start);

    stage_start = TimingClock::now();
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
    profile.repetition_propagate_ns += elapsed_ns(stage_start);

    stage_start = TimingClock::now();
    results.clear();
    for (auto v : tmp_results) {
        for (auto r : v) {
            results.push_back(r);
        }
    }
    profile.repetition_flatten_ns += elapsed_ns(stage_start);

    // std::sort(results.begin(), results.end());
    // auto last = std::unique(results.begin(), results.end());
    // results.erase(last, results.end());
}
