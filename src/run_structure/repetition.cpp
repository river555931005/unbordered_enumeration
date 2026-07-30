#include "repetition.h"
#include <algorithm>
#include <functional>
#include <limits>
#include <queue>
// #include <iostream>

namespace {

void find_crossing_repetitions(
    const std::string &text,
    const std::vector<int> &s_vector,
    std::vector<std::tuple<int, int, int>> &results
) {
    const int factor_count = static_cast<int>(s_vector.size());
    for (int i = 2; i < factor_count; ++i) {
        const int left_len = 2 * (s_vector[i - 1] - s_vector[i - 2])
                           + (s_vector[i] - s_vector[i - 1]);
        const int left_begin = s_vector[i - 1] - left_len + 1;
        const int boundary = s_vector[i - 1] + 1;

        const std::string left = left_begin < 0
            ? text.substr(0, boundary)
            : text.substr(left_begin, left_len);
        const std::string right = text.substr(
            boundary, s_vector[i] - s_vector[i - 1]);

        find_left_repetition(boundary, left, right, results);
        find_right_repetition(boundary, left, right, results);
    }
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
    std::vector<int> s_vector, i_vector;
    // ST_parsing(text, s_vector, i_vector);
    SA_parsing(text, s_vector, i_vector);

    int m = s_vector.size();
    // runs that cross the boundary
    find_crossing_repetitions(text, s_vector, results);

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

void find_square_centers(const std::string &text, int max_period,
                         std::vector<bool> &bordered_centers) {
    std::vector<int> s_vector, i_vector;
    SA_parsing(text, s_vector, i_vector);

    std::vector<std::tuple<int, int, int>> crossing_runs;
    find_crossing_repetitions(text, s_vector, crossing_runs);

    const int n = static_cast<int>(text.size());
    const int infinity = std::numeric_limits<int>::max();
    std::vector<int> minimum_half_length(n, infinity);

    // A run (start, end, period) contains a period-sized square centered at
    // every cut in [start + period, end - period + 1].  Convert those ranges
    // to the minimum period at each center with a sweep instead of expanding
    // every run range independently.
    size_t interval_count = 0;
    for (const auto &run : crossing_runs) {
        const int start = std::get<0>(run);
        const int end = std::get<1>(run);
        const int period = std::get<2>(run);
        if (period > max_period) {
            continue;
        }

        const int first_center = std::max(0, start + period);
        const int last_center = std::min(n - 1, end - period + 1);
        if (first_center <= last_center) {
            crossing_runs[interval_count++] =
                {first_center, last_center, period};
        }
    }
    crossing_runs.resize(interval_count);

    std::sort(crossing_runs.begin(), crossing_runs.end());
    using PeriodAndEnd = std::pair<int, int>;
    std::priority_queue<PeriodAndEnd, std::vector<PeriodAndEnd>,
                        std::greater<PeriodAndEnd>> active;
    size_t next_interval = 0;
    for (int center = 0; center < n; ++center) {
        while (next_interval < crossing_runs.size()
               && std::get<0>(crossing_runs[next_interval]) <= center) {
            active.emplace(std::get<2>(crossing_runs[next_interval]),
                           std::get<1>(crossing_runs[next_interval]));
            ++next_interval;
        }
        while (!active.empty() && active.top().second < center) {
            active.pop();
        }
        if (!active.empty()) {
            minimum_half_length[center] = active.top().first;
        }
    }

    // Only the shortest square at a cut is needed: if it does not fit inside
    // a copied source factor, no longer square at the same cut can fit either.

    // Each non-literal s-factor is a copy of [source_begin, source_end].
    // Propagate only the minimum square half-length at each center.  This
    // replaces the vector-of-vectors of complete run triples.
    const int factor_count = static_cast<int>(s_vector.size());
    for (int i = 1; i < factor_count; ++i) {
        const int length = s_vector[i] - s_vector[i - 1];
        const int source_begin = i_vector[i];
        if (source_begin == -1) {
            continue;
        }

        const int source_end = source_begin + length - 1;
        const int destination_begin = s_vector[i - 1] + 1;
        const int translation = destination_begin - source_begin;

        for (int center = source_begin + 1; center <= source_end; ++center) {
            const int half_length = minimum_half_length[center];
            if (half_length == infinity
                || half_length > center - source_begin
                || half_length > source_end - center + 1) {
                continue;
            }

            const int destination_center = center + translation;
            minimum_half_length[destination_center] = std::min(
                minimum_half_length[destination_center], half_length);
        }
    }

    bordered_centers.assign(n, false);
    for (int center = 0; center < n; ++center) {
        bordered_centers[center] = minimum_half_length[center] != infinity;
    }
}
