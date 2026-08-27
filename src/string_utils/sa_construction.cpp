#include "sa_construction.h"

#include "../bench_counters.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <numeric>
#include <string_view>
#include <utility>

extern "C" {
#include "libsais.h"
}

using namespace std;

std::vector<int> build_lcp_kasai(const std::string &s, const std::vector<int> &sa) {
    int n = s.size();
    std::vector<int> rank(n, 0), lcp(n, 0);
    for (int i = 0; i < n; ++i)
        rank[sa[i]] = i;
    int h = 0;
    for (int i = 0; i < n; ++i) {
        if (rank[i] > 0) {
            int j = sa[rank[i] - 1];
            while (i + h < n && j + h < n && s[i + h] == s[j + h])
                ++h;
            lcp[rank[i]] = h;
            if (h > 0)
                --h;
        }
    }
    return lcp;
}

void sa_construction(const std::string &text, std::vector<int> &sa) {
    BENCH_COUNT(sa_calls, 1);
    const int32_t n = static_cast<int32_t>(text.size());
    const uint8_t *T = reinterpret_cast<const uint8_t *>(text.data());
    sa.assign(n, 0);
    libsais(T, sa.data(), n, 0, nullptr);
}

void sa_lcp_construction(const std::string &text, std::vector<int> &sa, std::vector<int> &lcp,
                         SaLcpPhaseProfile *profile) {
    BENCH_COUNT(sa_calls, 1);
    const int32_t n = static_cast<int32_t>(text.size());
    const uint8_t *T = reinterpret_cast<const uint8_t *>(text.data());
    const auto sa_begin = profile == nullptr ? std::chrono::steady_clock::time_point{}
                                             : std::chrono::steady_clock::now();
    sa.assign(n, 0);
    libsais(T, sa.data(), n, 0, nullptr);
    if (profile != nullptr) {
        profile->sa_build_ns += std::chrono::duration_cast<std::chrono::nanoseconds>(
                                    std::chrono::steady_clock::now() - sa_begin)
                                    .count();
    }

    const auto plcp_begin = profile == nullptr ? std::chrono::steady_clock::time_point{}
                                               : std::chrono::steady_clock::now();
    std::vector<int> plcp(n, 0);
    libsais_plcp(T, sa.data(), plcp.data(), n);
    if (profile != nullptr) {
        profile->plcp_build_ns += std::chrono::duration_cast<std::chrono::nanoseconds>(
                                      std::chrono::steady_clock::now() - plcp_begin)
                                      .count();
    }
    const auto lcp_begin = profile == nullptr ? std::chrono::steady_clock::time_point{}
                                              : std::chrono::steady_clock::now();
    lcp.assign(n, 0);
    libsais_lcp(plcp.data(), sa.data(), lcp.data(), n);
    if (profile != nullptr) {
        profile->lcp_build_ns += std::chrono::duration_cast<std::chrono::nanoseconds>(
                                     std::chrono::steady_clock::now() - lcp_begin)
                                     .count();
    }
}

template <class Ty> void updateIndex(Ty &Index, const Ty &SA, int k) {
    int n = SA.size();
    Index.clear();
    for (int i = n - k; i < n; ++i)
        Index.emplace_back(i);
    for (auto x : SA)
        if (x >= k)
            Index.emplace_back(x - k);
}

template <class Ty> int updateRank(Ty &NewRank, const Ty &Rank, const Ty &SA, int k) {
    int n = SA.size();
    int Idx = 0;
    NewRank[SA[0]] = 0;
    auto Compare = [&](int a, int b) {
        return Rank[a] != Rank[b] || a + k >= n || Rank[a + k] != Rank[b + k];
    };
    for (int i = 1; i < n; ++i)
        NewRank[SA[i]] = (Idx += Compare(SA[i - 1], SA[i]));
    return Idx + 1;
}

template <class Ty, class BucketTy, class FuncTy>
void counting_sort(const Ty &Input, Ty &Output, BucketTy &Bucket, FuncTy getKey) {
    fill(Bucket.begin(), Bucket.end(), 0);
    for (auto x : Input)
        ++Bucket[getKey(x)];
    std::partial_sum(Bucket.begin(), Bucket.end(), Bucket.begin());
    for (auto Iter = Input.rbegin(); Iter != Input.rend(); ++Iter)
        Output[--Bucket[getKey(*Iter)]] = std::move(*Iter);
}

void sa_lcp_construction_small(const std::string &text, std::vector<int> &sa,
                               std::vector<int> &lcp) {
    // int n = text.size();
    // sa.resize(n);
    // iota(sa.begin(), sa.end(), 0);

    // // SA, O(n^2 log n)
    // stable_sort(sa.begin(), sa.end(), [&](int i, int j) {
    //     if (i == j) return false;
    //     int x = i, y = j, N = n;
    //     while (x < N && y < N) {
    //         if (text[x] != text[y]) return text[x] < text[y];
    //         ++x; ++y;
    //     }

    //     return y < N;
    // });

    // // LCP
    // lcp.resize(n);
    // for (int k = 1; k < n; ++k) {
    //     int i = sa[k-1], j = sa[k], h = 0;
    //     while (i + h < n && j + h < n && text[i + h] == text[j + h]) ++h;
    //     lcp[k] = h;
    // }

    // ------------------------------------------------------------------
    // SA, O(n log n)
    int n = text.size(), BucketSize = 1 << (sizeof(char) * 8);
    std::vector<int> Rank(n), Index(n), Bucket(max(n + 1, BucketSize));
    sa.resize(n);
    for (int i = 0; i < n; ++i)
        Rank[Index[i] = i] = text[i];
    counting_sort(Index, sa, Bucket, [&](int x) { return Rank[x]; });
    for (int k = 1;; k *= 2) {
        updateIndex(Index, sa, k);
        counting_sort(Index, sa, Bucket, [&](int x) { return Rank[x]; });
        Rank.swap(Index);
        BucketSize = updateRank(Rank, Index, sa, k);
        if (BucketSize >= n)
            break;
        Bucket.resize(BucketSize);
    }
    lcp = build_lcp_kasai(text, sa);

    // ------------------------------------------------------------------
    // SA, O(n^2 log n)
    // const int n = static_cast<int>(text.size());
    // std::vector<std::pair<std::string_view, int>> suff;
    // suff.reserve(n);

    // for (int i = 0; i < n; ++i) {
    //     suff.emplace_back(std::string_view(text.data() + i, n - i), i);
    // }

    // std::sort(suff.begin(), suff.end(),
    //           [](const auto& a, const auto& b) { return a.first < b.first; });

    // sa.reserve(n);
    // for (const auto& p : suff) sa.push_back(p.second);

    // lcp = build_lcp_kasai(text, sa);
}
