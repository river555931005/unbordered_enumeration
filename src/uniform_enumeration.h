#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

// One persistent set of first-mismatch certificates for a complete, fixed-n
// Duval traversal. No suffix array, LZ parsing, runs, or length thresholds.
// Only states with root_length() == length() are output parents. In particular,
// the shorter-root expanded states must still be updated.
//
// Workspace is O(n^2) words. The proposed O(1)-per-unbordered-word bound is for
// the complete traversal, not for individual advances or arbitrary prefixes.
template <bool CountOperations = false> class UniformUnborderedEnumerator {
  public:
    struct Counters {
        std::uint64_t states = 1;
        std::uint64_t initialized = 0;
        std::uint64_t suffix_positions = 0;
        std::uint64_t bucket_heads = 0;
        std::uint64_t refreshed = 0;
        std::uint64_t comparisons = 0;
    };

    UniformUnborderedEnumerator(int n, int sigma) : n_(n), sigma_(sigma), h_(n / 2) {
        if (n < 1 || sigma < 2 || sigma > 26)
            throw std::invalid_argument("require n >= 1 and 2 <= sigma <= 26");
        const auto total = static_cast<std::size_t>(n) * h_;
        if (total > static_cast<std::size_t>(std::numeric_limits<int>::max()))
            throw std::length_error("too many certificate indices");
        // The mirrored half removes modular arithmetic from character scans.
        // Every suffix write updates both halves; this adds only O(r) work.
        text_.assign(static_cast<std::size_t>(n) * 2, 'a');
        heads_.assign(n, -1);
        counts_.assign(n, h_);
        indicator_.assign((static_cast<std::size_t>(n) + 63) / 64, 0);
        certificates_.reserve(total);
        pending_.reserve(total);
        for (int cut = 0; cut < n; ++cut) {
            for (int p = 1; p <= h_; ++p) {
                const int start = cut >= p ? cut - p : cut - p + n;
                const int bucket = dependency_max(start, cut, p);
                const int id = static_cast<int>(certificates_.size());
                certificates_.push_back({cut, p, start, p, heads_[bucket]});
                heads_[bucket] = id;
            }
        }
        if (h_ == 0)
            indicator_[0] = 1; // n=1 has no proper borders.
        if constexpr (CountOperations)
            counters_.initialized = total;
    }

    int length() const { return n_; }
    int root_length() const { return root_length_; }
    bool is_output_parent() const { return root_length_ == n_; }
    std::string_view word() const { return {text_.data(), static_cast<std::size_t>(n_)}; }
    const std::vector<std::uint64_t> &indicator() const { return indicator_; }
    const Counters &counters() const { return counters_; }
    std::size_t workspace_bytes() const {
        return text_.capacity() + certificates_.capacity() * sizeof(Certificate) +
               (pending_.capacity() + heads_.capacity() + counts_.capacity()) * sizeof(int) +
               indicator_.capacity() * sizeof(std::uint64_t);
    }

    bool advance() {
        int j = n_ - 1;
        const char largest = static_cast<char>('a' + sigma_ - 1);
        while (j >= 0 && text_[j] == largest)
            --j;
        if (j < 0)
            return false;

        // Detach every old list before reinserting any refreshed certificate.
        pending_.clear();
        for (int bucket = j; bucket < n_; ++bucket) {
            int id = heads_[bucket];
            heads_[bucket] = -1;
            while (id >= 0) {
                pending_.push_back(id);
                id = certificates_[id].next;
            }
        }
        if constexpr (CountOperations) {
            ++counters_.states;
            counters_.suffix_positions += n_ - j;
            counters_.bucket_heads += n_ - j;
            counters_.refreshed += pending_.size();
        }

        ++text_[j];
        text_[n_ + j] = text_[j];
        root_length_ = j + 1;
        for (int pos = root_length_; pos < n_; ++pos) {
            text_[pos] = text_[pos - root_length_];
            text_[n_ + pos] = text_[pos];
        }

        for (int id : pending_) {
            Certificate &certificate = certificates_[id];
            const int cut = certificate.cut;
            const int p = certificate.p;
            const int start = certificate.start;
            const bool old_match = certificate.first == p;
            int t = std::min({p, std::max(0, j - start), std::max(0, j - cut)});
            const char *left = text_.data() + start;
            const char *right = text_.data() + cut;
            while (t < p) {
                if constexpr (CountOperations)
                    ++counters_.comparisons;
                if (left[t] != right[t])
                    break;
                ++t;
            }
            certificate.first = t;
            const bool new_match = t == p;
            if (old_match != new_match) {
                counts_[cut] += new_match ? 1 : -1;
                const auto mask = std::uint64_t{1} << (cut & 63);
                auto &bits = indicator_[static_cast<std::size_t>(cut) >> 6];
                if (counts_[cut] == 0)
                    bits |= mask;
                else
                    bits &= ~mask;
            }
            const int watched = std::min(t + 1, p);
            const int bucket = dependency_max(start, cut, watched);
            certificate.next = heads_[bucket];
            heads_[bucket] = id;
        }
        return true;
    }

    // Expensive independent reconstruction, called by correctness tests only.
    bool validate() const {
        std::vector<unsigned char> seen(certificates_.size(), 0);
        std::vector<int> counts(n_, 0);
        for (int bucket = 0; bucket < n_; ++bucket) {
            int id = heads_[bucket];
            while (id >= 0) {
                if (static_cast<std::size_t>(id) >= certificates_.size() || seen[id])
                    return false;
                seen[id] = 1;
                const auto &c = certificates_[id];
                int t = 0;
                while (t < c.p && text_[c.start + t] == text_[c.cut + t])
                    ++t;
                if (t != c.first || dependency_max(c.start, c.cut, std::min(t + 1, c.p)) != bucket)
                    return false;
                counts[c.cut] += t == c.p;
                id = c.next;
            }
        }
        if (std::find(seen.begin(), seen.end(), 0) != seen.end() || counts != counts_)
            return false;
        for (int i = 0; i < n_; ++i) {
            if (text_[i] != text_[n_ + i] ||
                ((indicator_[static_cast<std::size_t>(i) >> 6] >> (i & 63)) & 1) !=
                    static_cast<unsigned>(counts[i] == 0))
                return false;
        }
        if ((n_ & 63) && (indicator_.back() >> (n_ & 63)))
            return false;
        return true;
    }

  private:
    struct Certificate {
        int cut;
        int p;
        int start;
        int first;
        int next;
    };
    int dependency_max(int start, int cut, int watched) const {
        return std::min(n_ - 1, std::max(start, cut) + watched - 1);
    }

    int n_, sigma_, h_;
    int root_length_ = 1;
    std::string text_;
    std::vector<Certificate> certificates_;
    std::vector<int> heads_, counts_, pending_;
    std::vector<std::uint64_t> indicator_;
    Counters counters_;
};
