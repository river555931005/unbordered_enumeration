#include "repetition.h"
#include "../bench_counters.h"
#include "../string_utils/sa_construction.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <stdexcept>
#include <string_view>
// #include <iostream>

namespace {

using Repetition = std::tuple<int, int, int>;

template <typename Reporter>
void find_right_repetition_impl(
    int offset,
    std::string_view left,
    std::string_view right,
    std::string_view concatenated,
    CrossingWorkspace &workspace,
    Reporter &report
) {
    const int n = static_cast<int>(right.size());
    workspace.lp.resize(n);
    workspace.ls.resize(n);
    KMP_LP_pattern(workspace.lp, right);
    KMP_LS_text(workspace.ls, left, concatenated, workspace.pattern);

    for (int i = 0; i + 1 < n; ++i) {
        if (workspace.ls[i] + workspace.lp[i + 1] >= i + 1) {
            report(
                offset - workspace.ls[i],
                offset + i + workspace.lp[i + 1],
                i + 1
            );
        }
    }
    if (workspace.ls[n - 1] >= n) {
        report(offset - workspace.ls[n - 1], offset + n - 1, n);
    }
}

template <typename Reporter>
void find_left_repetition_impl(
    int offset,
    std::string_view left,
    std::string_view right,
    std::string_view concatenated,
    CrossingWorkspace &workspace,
    Reporter &report
) {
    const int n = static_cast<int>(left.size());
    workspace.lp.resize(n);
    workspace.ls.resize(n);
    KMP_LP_text(workspace.lp, right, concatenated, workspace.pattern);
    KMP_LS_pattern(workspace.ls, left);

    if (workspace.lp[0] >= n) {
        report(offset - n, offset + workspace.lp[0] - 1, n);
    }
    for (int i = 1; i < n; ++i) {
        if (workspace.ls[i - 1] + workspace.lp[i] >= n - i) {
            report(
                offset - workspace.ls[i - 1] - n + i,
                offset + workspace.lp[i] - 1,
                n - i
            );
        }
    }
}

class RotationCoverage {
public:
    // Borrows its two arrays so a caller enumerating millions of words can hand
    // the same storage back every time.  `assign`/`resize` on a vector that is
    // already large enough does not allocate, so after the first word of a
    // given length this constructor is pure initialisation.
    RotationCoverage(
        int word_length,
        std::vector<std::uint8_t> &bordered,
        std::vector<int> &next_uncovered
    )
        : word_length_(word_length),
          first_(word_length / 2),
          bordered_(bordered),
          next_uncovered_(next_uncovered),
          covered_count_(0) {
        bordered_.assign(word_length, 0);
        next_uncovered_.resize(word_length + 1);
        for (int i = 0; i <= word_length_; ++i) {
            next_uncovered_[i] = i;
        }
    }

    bool period_is_relevant(int period) const {
        return period <= word_length_ / 2;
    }

    void add(int start, int end, int period) {
        BENCH_COUNT(coverage_probes, 1);
        if (!period_is_relevant(period) || complete()) {
            return;
        }
        BENCH_COUNT(repetitions, 1);

        int left = std::max(start + period, first_);
        int right = std::min(end - period + 1, first_ + word_length_ - 1);
        if (left > right) {
            return;
        }

        left -= first_;
        right -= first_;
        for (int position = find_next(left); position <= right;
             position = find_next(position)) {
            bordered_[position] = 1;
            ++covered_count_;
            BENCH_COUNT(coverage_marks, 1);
            next_uncovered_[position] = find_next(position + 1);
        }
    }

    bool complete() const {
        return covered_count_ == word_length_;
    }

    bool text_range_is_covered(int start, int end) {
        const int left = std::max(start, first_) - first_;
        const int right = std::min(end, first_ + word_length_ - 1) - first_;
        if (left > right) {
            return true;
        }
        return find_next(left) > right;
    }

    void finish(std::vector<bool> &indicator) const {
        indicator.assign(word_length_, false);
        for (int i = 0; i < word_length_; ++i) {
            if (!bordered_[i]) {
                indicator[(first_ + i) % word_length_] = true;
            }
        }
    }

    void finish(std::vector<std::uint64_t> &indicator) const {
        const std::size_t words =
            (static_cast<std::size_t>(word_length_) + 63) / 64;
        indicator.assign(words, 0);
        for (int i = 0; i < word_length_; ++i) {
            if (!bordered_[i]) {
                int rotation = first_ + i;
                if (rotation >= word_length_) rotation -= word_length_;
                indicator[static_cast<std::size_t>(rotation) >> 6] |=
                    1ULL << (rotation & 63);
            }
        }
    }

private:
    int find_next(int position) {
        int root = position;
        while (next_uncovered_[root] != root) {
            root = next_uncovered_[root];
        }
        while (next_uncovered_[position] != position) {
            const int parent = next_uncovered_[position];
            next_uncovered_[position] = root;
            position = parent;
        }
        return root;
    }

    int word_length_;
    int first_;
    std::vector<std::uint8_t> &bordered_;
    std::vector<int> &next_uncovered_;
    int covered_count_;
};

struct RepetitionNode {
    int start;
    int end;
    int period;
    int next;
};

class RepetitionBuckets {
public:
    explicit RepetitionBuckets(int text_length)
        : head_(text_length, -1), tail_(text_length, -1) {
        nodes_.reserve(text_length * 2);
    }

    void add(int start, int end, int period) {
        const int node_index = static_cast<int>(nodes_.size());
        nodes_.push_back({start, end, period, -1});
        if (head_[start] == -1) {
            head_[start] = node_index;
        } else {
            nodes_[tail_[start]].next = node_index;
        }
        tail_[start] = node_index;
    }

    template <typename Consumer>
    void for_each_at(int start, Consumer &&consume) {
        int node_index = head_[start];
        while (node_index != -1) {
            // Copy before invoking the consumer: it may append to nodes_ and
            // reallocate the backing array.
            const RepetitionNode node = nodes_[node_index];
            node_index = node.next;
            consume(node);
        }
    }

    void append_to(std::vector<Repetition> &results) const {
        results.clear();
        results.reserve(nodes_.size());
        for (int start = 0; start < static_cast<int>(head_.size()); ++start) {
            for (int node_index = head_[start]; node_index != -1;
                 node_index = nodes_[node_index].next) {
                const RepetitionNode &node = nodes_[node_index];
                results.emplace_back(node.start, node.end, node.period);
            }
        }
    }

private:
    std::vector<int> head_;
    std::vector<int> tail_;
    std::vector<RepetitionNode> nodes_;
};

class LceIndex {
public:
    explicit LceIndex(const std::string &text) : size_(static_cast<int>(text.size())) {
        std::vector<int> suffix_array;
        std::vector<int> lcp;
        sa_lcp_construction(text, suffix_array, lcp);

        rank_.resize(size_);
        for (int i = 0; i < size_; ++i) {
            rank_[suffix_array[i]] = i;
        }

        logarithm_.resize(size_ + 1, 0);
        for (int i = 2; i <= size_; ++i) {
            logarithm_[i] = logarithm_[i / 2] + 1;
        }

        sparse_.push_back(std::move(lcp));
        for (int level = 1; (1 << level) <= size_; ++level) {
            const int span = 1 << level;
            const int half = span >> 1;
            std::vector<int> row(size_ - span + 1);
            for (int i = 0; i + span <= size_; ++i) {
                row[i] = std::min(sparse_[level - 1][i], sparse_[level - 1][i + half]);
            }
            sparse_.push_back(std::move(row));
        }
    }

    int lce(int first, int second) const {
        if (first == second) {
            return size_ - first;
        }

        int left_rank = rank_[first];
        int right_rank = rank_[second];
        if (left_rank > right_rank) {
            std::swap(left_rank, right_rank);
        }

        // lcp[k] compares suffix_array[k - 1] with suffix_array[k].
        const int begin = left_rank + 1;
        const int length = right_rank - left_rank;
        const int level = logarithm_[length];
        const int span = 1 << level;
        return std::min(sparse_[level][begin], sparse_[level][right_rank - span + 1]);
    }

    const std::vector<int> &rank() const {
        return rank_;
    }

private:
    int size_;
    std::vector<int> rank_;
    std::vector<int> logarithm_;
    std::vector<std::vector<int>> sparse_;
};

std::string encode_alphabet_order(const std::string &text, bool reversed) {
    std::array<bool, 256> present{};
    for (size_t i = 0; i + 1 < text.size(); ++i) {
        present[static_cast<unsigned char>(text[i])] = true;
    }

    std::array<int, 256> alphabet_rank{};
    int alphabet_size = 0;
    for (int character = 0; character < 256; ++character) {
        if (present[character]) {
            alphabet_rank[character] = alphabet_size++;
        }
    }

    std::string encoded(text.size(), '\0');
    for (size_t i = 0; i + 1 < text.size(); ++i) {
        const unsigned char character = static_cast<unsigned char>(text[i]);
        const int rank = alphabet_rank[character];
        const int code = reversed ? alphabet_size - rank : rank + 1;
        encoded[i] = static_cast<char>(code);
    }
    // The final unique sentinel is smaller than every alphabet symbol in both
    // orders, as required when computing the next smaller suffix.
    encoded.back() = '\0';
    return encoded;
}

std::vector<int> longest_lyndon_lengths(const std::vector<int> &suffix_rank) {
    const int size = static_cast<int>(suffix_rank.size());
    std::vector<int> lengths(size, 1);
    std::vector<int> stack;
    stack.reserve(size);

    for (int i = size - 1; i >= 0; --i) {
        while (!stack.empty() && suffix_rank[stack.back()] > suffix_rank[i]) {
            stack.pop_back();
        }
        lengths[i] = stack.empty() ? size - i : stack.back() - i;
        stack.push_back(i);
    }
    return lengths;
}

std::vector<int> build_suffix_rank(const std::string &text) {
    std::vector<int> suffix_array;
    sa_construction(text, suffix_array);

    std::vector<int> rank(text.size());
    for (int i = 0; i < static_cast<int>(suffix_array.size()); ++i) {
        rank[suffix_array[i]] = i;
    }
    return rank;
}

void collect_lyndon_repetitions(const std::string &text, RotationCoverage &coverage) {
    const int size = static_cast<int>(text.size());
    const std::string normal_order = encode_alphabet_order(text, false);
    const std::string reverse_order = encode_alphabet_order(text, true);

    const LceIndex forward(normal_order);
    std::string reversed_text(normal_order.rbegin(), normal_order.rend());
    const LceIndex backward(reversed_text);
    const std::vector<int> reverse_suffix_rank = build_suffix_rank(reverse_order);

    auto lcs = [&backward, size](int first, int second) {
        if (first < 0 || second < 0) {
            return 0;
        }
        return backward.lce(size - 1 - first, size - 1 - second);
    };

    const std::vector<int> normal_lengths = longest_lyndon_lengths(forward.rank());
    const std::vector<int> reverse_lengths = longest_lyndon_lengths(reverse_suffix_rank);

    auto process_order = [&](const std::vector<int> &lengths) {
        for (int start = 0; start + 1 < size && !coverage.complete(); ++start) {
            const int period = lengths[start];
            const int next = start + period;
            if (next >= size) {
                continue;
            }

            const int left_extension = lcs(start - 1, next - 1);
            const int right_extension = forward.lce(start, next);
            if (left_extension + right_extension >= period) {
                coverage.add(
                    start - left_extension,
                    next + right_extension - 1,
                    period
                );
            }
        }
    };

    process_order(normal_lengths);
    if (!coverage.complete()) {
        process_order(reverse_lengths);
    }
}

template <typename Reporter>
void collect_main_lorentz(
    std::string_view text,
    int offset,
    CrossingWorkspace &workspace,
    Reporter &report
) {
    if (text.size() <= 1) {
        return;
    }

    const size_t left_length = text.size() / 2;
    const int middle = offset + static_cast<int>(left_length);
    const std::string_view left = text.substr(0, left_length);
    const std::string_view right = text.substr(left_length);

    find_left_repetition_impl(middle, left, right, text, workspace, report);
    find_right_repetition_impl(middle, left, right, text, workspace, report);

    collect_main_lorentz(left, offset, workspace, report);
    collect_main_lorentz(right, middle, workspace, report);
}

// Below this window size the recursion costs more in bookkeeping than the work
// it avoids: each node resizes two vectors, rebuilds a pattern prefix table and
// runs two KMP passes, and a length-33 doubled word produces about 130 such
// nodes for roughly 16 units of real work.  A window this small is handled by
// one direct scan instead.  The threshold is a constant, so the O(n log n)
// bound is untouched -- the same trade introsort makes when it hands short
// ranges to insertion sort.
constexpr int kSmallWindowLimit = 64;

// Reports every maximal repetition contained in text[0, len) whose period the
// coverage still cares about.  Repetitions crossing this window's boundary were
// already reported by an ancestor node, and one contained in a window cannot
// extend past it, so "maximal here" and "maximal in the whole text" coincide.
void collect_small_window(
    std::string_view text,
    int offset,
    RotationCoverage &coverage
) {
    const int len = static_cast<int>(text.size());
    const char *data = text.data();

    for (int period = 1; period * 2 <= len; ++period) {
        // A period the coverage would discard is not worth scanning for, and
        // periods only grow, so this ends the loop rather than skipping.
        if (!coverage.period_is_relevant(period)) break;

        // One pass with a running match length instead of a match/extend/skip
        // nest.  Over a sigma-letter alphabet the per-character comparison hits
        // about one time in sigma, so a branch on it is close to unpredictable
        // and was costing more than the comparison itself; `run` updates
        // through a conditional move instead.  The only branch left is the
        // report, which fires once per maximal repetition and so predicts well.
        const int limit = len - period;
        int run = 0;
        for (int i = 0; i < limit; ++i) {
            const bool match = data[i] == data[i + period];
            if (!match && run >= period) {
                // Matches on [i-run, i-1] mean a repetition spanning
                // [i-run, i-1+period], which reaches exponent 2 exactly when
                // run >= period.
                coverage.add(offset + i - run, offset + i - 1 + period, period);
                if (coverage.complete()) return;
            }
            run = match ? run + 1 : 0;
        }
        if (run >= period) {
            coverage.add(offset + limit - run, offset + limit - 1 + period, period);
            if (coverage.complete()) return;
        }
    }
}

void collect_main_lorentz_coverage(
    std::string_view text,
    int offset,
    CrossingWorkspace &workspace,
    RotationCoverage &coverage
) {
    BENCH_COUNT(ml_calls, 1);
    if (text.size() <= 1 ||
        coverage.text_range_is_covered(
            offset,
            offset + static_cast<int>(text.size()) - 1
        )) {
        return;
    }

    if (text.size() <= kSmallWindowLimit) {
        collect_small_window(text, offset, coverage);
        return;
    }

    const size_t left_length = text.size() / 2;
    const int middle = offset + static_cast<int>(left_length);
    const std::string_view left = text.substr(0, left_length);
    const std::string_view right = text.substr(left_length);
    auto cover = [&coverage](int start, int end, int period) {
        coverage.add(start, end, period);
    };

    find_left_repetition_impl(middle, left, right, text, workspace, cover);
    find_right_repetition_impl(middle, left, right, text, workspace, cover);
    if (coverage.complete()) {
        return;
    }

    // Repetitions fully contained in a child can only cover cuts inside that
    // child's text interval, so an already-covered child is safe to prune.
    collect_main_lorentz_coverage(left, offset, workspace, coverage);
    collect_main_lorentz_coverage(right, middle, workspace, coverage);
}

bool prefer_main_lorentz(std::string_view text, int word_length) {
    // With coverage pruning, Main-Lorentz wins on ordinary inputs until the
    // recursive O(n log n) work overtakes LZ's suffix-array setup.  It also
    // remains substantially faster on long, nearly periodic words because a
    // few crossing repetitions cover every rotation and stop the recursion.
    if (word_length <= 16384) {
        return true;
    }

    const int max_period = std::min(32, word_length / 2);
    const int mismatch_limit = std::max(2, word_length / 1024);
    for (int period = 1; period <= max_period; ++period) {
        int mismatches = 0;
        for (int i = period; i < word_length; ++i) {
            BENCH_COUNT(heuristic_chars, 1);
            if (text[i] != text[i - period] && ++mismatches > mismatch_limit) {
                break;
            }
        }
        if (mismatches <= mismatch_limit) {
            return true;
        }
    }
    return false;
}

RepetitionBuckets build_lz_repetition_buckets(
    const std::string &text,
    RotationCoverage *coverage = nullptr
) {
    std::vector<int> s_vector, i_vector;
    SA_parsing(text, s_vector, i_vector);

    const int factor_count = static_cast<int>(s_vector.size());
    BENCH_COUNT(lz_factors, factor_count);
    RepetitionBuckets buckets(static_cast<int>(text.size()));
    CrossingWorkspace workspace;

    // Repetitions that cross an LZ factor boundary.
    for (int i = 2; i < factor_count; ++i) {
        const int left_len = 2 * (s_vector[i - 1] - s_vector[i - 2])
                           + (s_vector[i] - s_vector[i - 1]);
        const int requested_left_begin = s_vector[i - 1] - left_len + 1;
        const int left_begin = std::max(requested_left_begin, 0);
        const int boundary = s_vector[i - 1] + 1;
        const std::string_view text_view(text);
        const std::string_view left = text_view.substr(left_begin, boundary - left_begin);
        const std::string_view right = text_view.substr(boundary, s_vector[i] - s_vector[i - 1]);
        const std::string_view concatenated = text_view.substr(
            left_begin,
            left.size() + right.size()
        );
        auto store = [&buckets, coverage](int start, int end, int period) {
            // A copied LZ witness keeps the same period. If it cannot mark a
            // rotation now, no later translation can make it relevant.
            if (coverage != nullptr && !coverage->period_is_relevant(period)) {
                return;
            }
            buckets.add(start, end, period);
            if (coverage != nullptr) {
                coverage->add(start, end, period);
            }
        };
        find_left_repetition_impl(boundary, left, right, concatenated, workspace, store);
        find_right_repetition_impl(boundary, left, right, concatenated, workspace, store);
        if (coverage != nullptr && coverage->complete()) {
            return buckets;
        }
    }

    // Repetitions wholly contained in a copied factor are translated from its
    // source. Keep the witness until propagation is complete; a boolean alone
    // would lose the containment information needed by later factors.
    for (int i = 1; i < factor_count; ++i) {
        const int length = s_vector[i] - s_vector[i - 1];
        const int source_begin = i_vector[i];
        const int source_end = source_begin + length - 1;
        if (source_begin == -1) {
            continue;
        }

        const int offset = s_vector[i - 1] + 1 - source_begin;
        for (int source = source_begin; source < source_end; ++source) {
            buckets.for_each_at(source, [&](const RepetitionNode &repetition) {
                if (coverage != nullptr && coverage->complete()) {
                    return;
                }
                if (repetition.end <= source_end) {
                    const int translated_start = repetition.start + offset;
                    const int translated_end = repetition.end + offset;
                    const int period = repetition.period;
                    buckets.add(translated_start, translated_end, period);
                    if (coverage != nullptr) {
                        coverage->add(translated_start, translated_end, period);
                    }
                }
            });
            if (coverage != nullptr && coverage->complete()) {
                return buckets;
            }
        }
    }

    return buckets;
}

} // namespace

// for the concatenation of two strings tu, offset = |t|
void find_right_repetition(const int offset, const std::string &left, const std::string &right, std::vector<std::tuple<int, int, int>> &results) {
    const std::string concatenated = left + right;
    CrossingWorkspace workspace;
    auto store = [&results](int start, int end, int period) {
        results.emplace_back(start, end, period);
    };
    find_right_repetition_impl(offset, left, right, concatenated, workspace, store);
}

void find_left_repetition(const int offset, const std::string &left, const std::string &right, std::vector<std::tuple<int, int, int>> &results) {
    const std::string concatenated = left + right;
    CrossingWorkspace workspace;
    auto store = [&results](int start, int end, int period) {
        results.emplace_back(start, end, period);
    };
    find_left_repetition_impl(offset, left, right, concatenated, workspace, store);
}

// text.back() is the unique symbol, '$'
void find_all_repetition(const std::string &text, std::vector<std::tuple<int, int, int>> &results) {
    auto buckets = build_lz_repetition_buckets(text);
    buckets.append_to(results);
}

void find_all_repetition_main_lorentz(
    const std::string &text,
    std::vector<std::tuple<int, int, int>> &results
) {
    results.clear();
    CrossingWorkspace workspace;
    auto store = [&results](int start, int end, int period) {
        results.emplace_back(start, end, period);
    };
    collect_main_lorentz(text, 0, workspace, store);
}

namespace {

// Rotate an n-bit field left by k: bit i of the result is bit (i+k mod n).
inline std::uint64_t rotate_left(std::uint64_t bits, int k, int n,
                                 std::uint64_t mask) {
    if (k == 0) return bits;
    return ((bits >> k) | (bits << (n - k))) & mask;
}

// Whole-word path for n <= 64: the indicator for every rotation fits in one
// machine word, so the answer is computed on the cycle directly.
//
// Rotation r has a border of length b exactly when w[i] == w[i+d mod n] for
// i = r .. r+b-1, where d = n-b.  Collecting those equalities per shift d into
// a bitmask turns the whole question into "does this mask contain b consecutive
// set bits starting at r", which is an AND of b rotations of the mask and costs
// O(log b) word operations rather than O(n) character comparisons.  Only
// b <= n/2 needs testing: a longer border implies a period p < n/2, and some
// multiple of p lands in [n/2, n), giving a border of at most n/2 as well.
//
// This replaces the doubled text, the coverage structure, the union-find and
// the output loop for these lengths -- together about 95% of the per-word cost.
bool bitparallel_indicator(const char *word, int n, std::uint64_t &out) {
    if (n > 64) return false;
    if (n <= 1) { out = 1; return true; }

    const std::uint64_t mask =
        (n == 64) ? ~0ULL : ((1ULL << n) - 1);

    // Persistent so it never has to be zeroed wholesale; every entry touched
    // here is put back to zero before returning, so it is always all-zero on
    // entry.  A zero entry therefore means "this symbol has not appeared yet".
    static thread_local std::uint64_t symbol_bits[256] = {};
    unsigned char present[64];
    int present_count = 0;

    for (int i = 0; i < n; ++i) {
        const unsigned char c = static_cast<unsigned char>(word[i]);
        if (symbol_bits[c] == 0) present[present_count++] = c;
        symbol_bits[c] |= 1ULL << i;
    }

    std::uint64_t bordered = 0;
    for (int d = (n + 1) / 2; d < n; ++d) {
        std::uint64_t equal = 0;
        for (int k = 0; k < present_count; ++k) {
            const std::uint64_t bits = symbol_bits[present[k]];
            equal |= bits & rotate_left(bits, d, n, mask);
        }

        // AND of `border` consecutive rotations of `equal`, by binary
        // decomposition: `block` holds the AND of 2^j consecutive rotations.
        int border = n - d;
        std::uint64_t accumulated = mask;
        std::uint64_t block = equal;
        int block_span = 1;
        int shift = 0;
        while (border) {
            if (border & 1) {
                accumulated &= rotate_left(block, shift, n, mask);
                shift += block_span;
            }
            border >>= 1;
            if (border) {
                block &= rotate_left(block, block_span, n, mask);
                block_span <<= 1;
            }
        }
        bordered |= accumulated;
        if (bordered == mask) break;
    }

    for (int k = 0; k < present_count; ++k) symbol_bits[present[k]] = 0;

    out = ~bordered & mask;
    return true;
}

// The shared body: fills `coverage` for the doubled text using the requested
// backend.  Both entry points below differ only in where the storage lives.
void cover_rotations(
    const std::string &text,
    int word_length,
    RepetitionAlgorithm algorithm,
    CrossingWorkspace &workspace,
    RotationCoverage &coverage
) {
    if (algorithm == RepetitionAlgorithm::Auto) {
        algorithm = prefer_main_lorentz(text, word_length)
            ? RepetitionAlgorithm::MainLorentz
            : RepetitionAlgorithm::LzFactorization;
    }

    if (algorithm == RepetitionAlgorithm::LzFactorization) {
        build_lz_repetition_buckets(text, &coverage);
    } else if (algorithm == RepetitionAlgorithm::MainLorentz) {
        collect_main_lorentz_coverage(text, 0, workspace, coverage);
    } else if (algorithm == RepetitionAlgorithm::LyndonTree) {
        collect_lyndon_repetitions(text, coverage);
    } else {
        throw std::invalid_argument("Unknown repetition backend");
    }
}

}  // namespace

void find_unbordered_rotation_indicators(
    const std::string &text,
    int word_length,
    RepetitionAlgorithm algorithm,
    std::vector<bool> &indicator
) {
    std::uint64_t bits = 0;
    if (bitparallel_indicator(text.data(), word_length, bits)) {
        indicator.assign(word_length, false);
        for (int i = 0; i < word_length; ++i) {
            indicator[i] = (bits >> i) & 1ULL;
        }
        return;
    }

    std::vector<std::uint8_t> bordered;
    std::vector<int> next_uncovered;
    CrossingWorkspace workspace;
    RotationCoverage coverage(word_length, bordered, next_uncovered);
    cover_rotations(text, word_length, algorithm, workspace, coverage);
    coverage.finish(indicator);
}

#ifdef BENCH_ABLATE
// Diagnostic build only: 0 runs everything, 1 stops before finish(), 2 stops
// before the repetition search, 3 stops after building the doubled text.
int bench_ablate_level = 0;
#endif

void find_unbordered_rotations(
    std::string_view word,
    RepetitionAlgorithm algorithm,
    RotationScratch &scratch
) {
    const int word_length = static_cast<int>(word.size());
    scratch.reset(word_length);

    {
        std::uint64_t bits = 0;
        if (bitparallel_indicator(word.data(), word_length, bits)) {
            scratch.indicator_.assign(1, bits);
            return;
        }
    }

    // Rebuild the doubled text in place; `assign` reuses the existing capacity.
    scratch.doubled.assign(word.begin(), word.end());
    scratch.doubled.append(word.begin(), word.end());
    scratch.doubled.push_back('$');

#ifdef BENCH_ABLATE
    if (bench_ablate_level >= 3) return;
#endif
    RotationCoverage coverage(
        word_length, scratch.bordered, scratch.next_uncovered);
#ifdef BENCH_ABLATE
    if (bench_ablate_level >= 2) return;
#endif
    cover_rotations(
        scratch.doubled, word_length, algorithm, scratch.workspace, coverage);
#ifdef BENCH_ABLATE
    if (bench_ablate_level >= 1) return;
#endif
    coverage.finish(scratch.indicator_);
}

void RotationScratch::reset(int word_length) {
    word_length_ = word_length;
    doubled.reserve(static_cast<std::size_t>(word_length) * 2 + 1);
    bordered.reserve(word_length);
    next_uncovered.reserve(static_cast<std::size_t>(word_length) + 1);
    indicator_.reserve((static_cast<std::size_t>(word_length) + 63) / 64);
}

void RotationScratch::to_vector(std::vector<bool> &out) const {
    out.assign(word_length_, false);
    for (int i = 0; i < word_length_; ++i) {
        if (is_unbordered(i)) out[i] = true;
    }
}
