#include "sa_construction.h"

#include "../bench_counters.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <numeric>

extern "C" {
#include "libsais.h"
}

namespace {

std::vector<int> build_lcp_kasai(const std::string &s, const std::vector<int> &sa) {
    const int n = static_cast<int>(s.size());
    std::vector<int> rank(n, 0), lcp(n, 0);
    for (int i = 0; i < n; ++i) {
        rank[sa[i]] = i;
    }
    int h = 0;
    for (int i = 0; i < n; ++i) {
        if (rank[i] > 0) {
            const int j = sa[rank[i] - 1];
            while (i + h < n && j + h < n && s[i + h] == s[j + h]) {
                ++h;
            }
            lcp[rank[i]] = h;
            if (h > 0) {
                --h;
            }
        }
    }
    return lcp;
}

template <class Container>
void update_index(Container &index, const Container &suffix_array, int offset) {
    const int size = static_cast<int>(suffix_array.size());
    index.clear();
    for (int i = size - offset; i < size; ++i) {
        index.emplace_back(i);
    }
    for (const int suffix : suffix_array) {
        if (suffix >= offset) {
            index.emplace_back(suffix - offset);
        }
    }
}

template <class Container>
int update_rank(Container &new_rank, const Container &rank, const Container &suffix_array,
                int offset) {
    const int size = static_cast<int>(suffix_array.size());
    int distinct_ranks = 0;
    new_rank[suffix_array[0]] = 0;
    const auto differs = [&](int left, int right) {
        return rank[left] != rank[right] || left + offset >= size ||
               rank[left + offset] != rank[right + offset];
    };
    for (int i = 1; i < size; ++i) {
        distinct_ranks += differs(suffix_array[i - 1], suffix_array[i]);
        new_rank[suffix_array[i]] = distinct_ranks;
    }
    return distinct_ranks + 1;
}

template <class Container, class Bucket, class KeyFunction>
void counting_sort(const Container &input, Container &output, Bucket &bucket, KeyFunction get_key) {
    std::fill(bucket.begin(), bucket.end(), 0);
    for (const int value : input) {
        ++bucket[get_key(value)];
    }
    std::partial_sum(bucket.begin(), bucket.end(), bucket.begin());
    for (auto iterator = input.rbegin(); iterator != input.rend(); ++iterator) {
        output[--bucket[get_key(*iterator)]] = *iterator;
    }
}

} // namespace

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

void sa_lcp_construction_small(const std::string &text, std::vector<int> &sa,
                               std::vector<int> &lcp) {
    const int n = static_cast<int>(text.size());
    if (n == 0) {
        sa.clear();
        lcp.clear();
        return;
    }

    int bucket_size = 1 << (sizeof(char) * 8);
    std::vector<int> rank(n), index(n), bucket(std::max(n + 1, bucket_size));
    sa.resize(n);
    for (int i = 0; i < n; ++i) {
        rank[index[i] = i] = static_cast<unsigned char>(text[i]);
    }
    counting_sort(index, sa, bucket, [&](int suffix) { return rank[suffix]; });
    for (int offset = 1;; offset *= 2) {
        update_index(index, sa, offset);
        counting_sort(index, sa, bucket, [&](int suffix) { return rank[suffix]; });
        rank.swap(index);
        bucket_size = update_rank(rank, index, sa, offset);
        if (bucket_size >= n) {
            break;
        }
        bucket.resize(bucket_size);
    }
    lcp = build_lcp_kasai(text, sa);
}
