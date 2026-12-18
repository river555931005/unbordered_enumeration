#include "repetition.h"
#include "crossing_experimental.h"
#include "../third_party/ellert_fischer/runs.hpp"

#include "../bench_counters.h"
#include "../string_utils/KMP_LP.h"
#include "../string_utils/sa_construction.h"
#include "../string_utils/suffix_tree.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string_view>

namespace {

using Repetition = std::tuple<int, int, int>;
bool is_crossing_experiment(RepetitionAlgorithm algorithm);
void run_crossing_experiment(std::string_view word, RepetitionAlgorithm algorithm,
                             RotationScratch &scratch, MasterPhaseProfile *profile);

class ScopedPhaseTimer {
  public:
    explicit ScopedPhaseTimer(std::int64_t *target)
        : target_(target), begin_(target == nullptr ? std::chrono::steady_clock::time_point{}
                                                    : std::chrono::steady_clock::now()) {}

    ~ScopedPhaseTimer() {
        if (target_ != nullptr) {
            *target_ += std::chrono::duration_cast<std::chrono::nanoseconds>(
                            std::chrono::steady_clock::now() - begin_)
                            .count();
        }
    }

  private:
    std::int64_t *target_;
    std::chrono::steady_clock::time_point begin_;
};

template <typename Reporter>
void find_right_repetition_impl(int offset, std::string_view left, std::string_view right,
                                std::string_view concatenated, CrossingWorkspace &workspace,
                                Reporter &report) {
    const int n = static_cast<int>(right.size());
    // Exact sizes: KMP_LP_text and KMP_LS_text read their working length from
    // the vector's size, so an over-long buffer silently computes the wrong
    // answer.  resize() on warm capacity does not allocate anyway.
    workspace.lp.resize(n);
    workspace.ls.resize(n);
    KMP_LP_pattern(workspace.lp, right);
    KMP_LS_text(workspace.ls, left, concatenated, workspace.pattern);

    for (int i = 0; i + 1 < n; ++i) {
        if (workspace.ls[i] + workspace.lp[i + 1] >= i + 1) {
            report(offset - workspace.ls[i], offset + i + workspace.lp[i + 1], i + 1);
        }
    }
    if (workspace.ls[n - 1] >= n) {
        report(offset - workspace.ls[n - 1], offset + n - 1, n);
    }
}

template <typename Reporter>
void find_left_repetition_impl(int offset, std::string_view left, std::string_view right,
                               std::string_view concatenated, CrossingWorkspace &workspace,
                               Reporter &report) {
    const int n = static_cast<int>(left.size());
    // Exact sizes: KMP_LP_text and KMP_LS_text read their working length from
    // the vector's size, so an over-long buffer silently computes the wrong
    // answer.  resize() on warm capacity does not allocate anyway.
    workspace.lp.resize(n);
    workspace.ls.resize(n);
    KMP_LP_text(workspace.lp, right, concatenated, workspace.pattern);
    KMP_LS_pattern(workspace.ls, left);

    if (workspace.lp[0] >= n) {
        report(offset - n, offset + workspace.lp[0] - 1, n);
    }
    for (int i = 1; i < n; ++i) {
        if (workspace.ls[i - 1] + workspace.lp[i] >= n - i) {
            report(offset - workspace.ls[i - 1] - n + i, offset + workspace.lp[i] - 1, n - i);
        }
    }
}

// The two crossing directions need the same Z/KMP information: LP(right) and
// LS(left).  The generic entry points compute each twice because they can be
// called independently.  LZ boundaries always need both, so share the tables.
template <typename Reporter, typename StopPredicate>
void find_both_repetitions_shared_impl(int offset, std::string_view left, std::string_view right,
                                       std::string_view concatenated, CrossingWorkspace &workspace,
                                       Reporter &report, StopPredicate &should_stop) {
    const int left_size = static_cast<int>(left.size());
    const int right_size = static_cast<int>(right.size());

    // pattern holds LP(right), ls holds LS(left), and lp is reused for the two
    // text-scan outputs after the left-crossing candidates have been reported.
    workspace.pattern.resize(right_size);
    KMP_LP_pattern(workspace.pattern, right);
    workspace.lp.resize(left_size);
    KMP_LP_text_preprocessed(workspace.lp, right, concatenated, workspace.pattern);
    workspace.ls.resize(left_size);
    KMP_LS_pattern(workspace.ls, left);

    if (workspace.lp[0] >= left_size) {
        report(offset - left_size, offset + workspace.lp[0] - 1, left_size);
        if (should_stop())
            return;
    }
    for (int i = 1; i < left_size; ++i) {
        if (workspace.ls[i - 1] + workspace.lp[i] >= left_size - i) {
            report(offset - workspace.ls[i - 1] - left_size + i, offset + workspace.lp[i] - 1,
                   left_size - i);
            if (should_stop())
                return;
        }
    }

    workspace.lp.resize(right_size);
    KMP_LS_text_preprocessed(workspace.lp, left, concatenated, workspace.ls);
    for (int i = 0; i + 1 < right_size; ++i) {
        if (workspace.lp[i] + workspace.pattern[i + 1] >= i + 1) {
            report(offset - workspace.lp[i], offset + i + workspace.pattern[i + 1], i + 1);
            if (should_stop())
                return;
        }
    }
    if (workspace.lp[right_size - 1] >= right_size) {
        report(offset - workspace.lp[right_size - 1], offset + right_size - 1, right_size);
    }
}

class RotationCoverage {
  public:
    // Borrows its two arrays so a caller enumerating millions of words can hand
    // the same storage back every time.  `assign`/`resize` on a vector that is
    // already large enough does not allocate, so after the first word of a
    // given length this constructor is pure initialisation.
    RotationCoverage(int word_length, std::vector<std::uint8_t> &bordered,
                     std::vector<int> &next_uncovered)
        : word_length_(word_length), first_(word_length / 2), bordered_(bordered),
          next_uncovered_(next_uncovered), covered_count_(0) {
        bordered_.assign(word_length, 0);
        next_uncovered_.resize(word_length + 1);
        for (int i = 0; i <= word_length_; ++i) {
            next_uncovered_[i] = i;
        }
    }

    bool period_is_relevant(int period) const { return period <= word_length_ / 2; }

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
        for (int position = find_next(left); position <= right; position = find_next(position)) {
            bordered_[position] = 1;
            ++covered_count_;
            BENCH_COUNT(coverage_marks, 1);
            next_uncovered_[position] = find_next(position + 1);
        }
    }

    bool complete() const { return covered_count_ == word_length_; }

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
        const std::size_t words = (static_cast<std::size_t>(word_length_) + 63) / 64;
        indicator.assign(words, 0);
        for (int i = 0; i < word_length_; ++i) {
            if (!bordered_[i]) {
                int rotation = first_ + i;
                if (rotation >= word_length_)
                    rotation -= word_length_;
                indicator[static_cast<std::size_t>(rotation) >> 6] |= 1ULL << (rotation & 63);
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

// Exact full-indicator path for low-transition cyclic words.  Equal characters
// around a cut give an immediate border of length one.  Only transition cuts
// can remain unbordered, so when there are few of them it is cheaper to run a
// linear prefix-function predicate on those rotations than to construct an LZ
// parse and enumerate every factor-boundary crossing.
template <typename Reporter>
bool classify_sparse_transition_rotations(std::string_view word, int word_length,
                                          CrossingWorkspace &workspace,
                                          Reporter &report_unbordered) {
    if (word_length <= 1) {
        if (word_length == 1)
            report_unbordered(0);
        return true;
    }
    constexpr int kMaxTransitions = 32;
    if (word[0] == word[word_length - 1]) {
        // A cyclic run crosses index zero.  The compact run argument below is
        // simplest and cheapest when every run has one linear representative;
        // use the general LZ path otherwise.
        return false;
    }

    std::vector<int> &run_starts = workspace.lp;
    std::vector<int> &run_lengths = workspace.ls;
    std::vector<int> &run_characters = workspace.pattern;
    run_starts.clear();
    run_lengths.clear();
    run_characters.clear();
    int start = 0;
    while (start < word_length) {
        if (static_cast<int>(run_starts.size()) == kMaxTransitions) {
            return false;
        }
        const unsigned char character = static_cast<unsigned char>(word[start]);
        run_starts.push_back(start);
        run_characters.push_back(character);

        // Sparse-transition inputs have long equal-character runs.  Compare
        // eight bytes at a time so discovering their boundaries does not pay
        // one branch per character.  memcpy keeps unaligned loads defined and
        // is lowered to a plain load by optimizing compilers.
        const std::uint64_t repeated = UINT64_C(0x0101010101010101) * character;
        int next = start + 1;
        while (next + 8 <= word_length) {
            std::uint64_t chunk;
            std::memcpy(&chunk, word.data() + next, sizeof(chunk));
            if (chunk != repeated)
                break;
            next += 8;
        }
        while (next < word_length && static_cast<unsigned char>(word[next]) == character) {
            ++next;
        }
        run_lengths.push_back(next - start);
        start = next;
    }
    const int run_count = static_cast<int>(run_starts.size());

    // At a run boundary j, any border is a square centred at that cut.  Its
    // left arm starts in some earlier run k carrying the same character as j.
    // Once the first partial run is aligned, all internal run lengths must be
    // equal and only the last right-hand run may be longer.  Enumerating those
    // O(R^2) alignments avoids O(n) character scans for R <= 32.
    const int half = word_length / 2;
    for (int j = 0; j < run_count; ++j) {
        bool bordered = false;
        for (int distance = 1; distance < run_count && !bordered; ++distance) {
            const int k = (j - distance + run_count) % run_count;
            if (run_characters[k] != run_characters[j] || run_lengths[k] < run_lengths[j]) {
                continue;
            }

            int border_length = run_lengths[j];
            bool matches = true;
            for (int step = 1; step < distance; ++step) {
                const int left_run = (k + step) % run_count;
                const int right_run = (j + step) % run_count;
                border_length += run_lengths[left_run];
                if (border_length > half || run_characters[left_run] != run_characters[right_run]) {
                    matches = false;
                    break;
                }
                const bool last = step + 1 == distance;
                if ((!last && run_lengths[left_run] != run_lengths[right_run]) ||
                    (last && run_lengths[left_run] > run_lengths[right_run])) {
                    matches = false;
                    break;
                }
            }
            if (matches && distance > 1 && border_length <= half) {
                bordered = true;
            }
        }
        if (!bordered) {
            report_unbordered(run_starts[j]);
        }
    }
    return true;
}

struct RepetitionNode {
    int start;
    int end;
    int period;
    int next;
};

class RepetitionBuckets {
  public:
    explicit RepetitionBuckets(int text_length) : head_(text_length, -1), tail_(text_length, -1) {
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

    template <typename Consumer> void for_each_at(int start, Consumer &&consume) {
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

    const std::vector<int> &rank() const { return rank_; }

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
                coverage.add(start - left_extension, next + right_extension - 1, period);
            }
        }
    };

    process_order(normal_lengths);
    if (!coverage.complete()) {
        process_order(reverse_lengths);
    }
}

template <typename Reporter>
void collect_main_lorentz(std::string_view text, int offset, CrossingWorkspace &workspace,
                          Reporter &report) {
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

void collect_main_lorentz_coverage(std::string_view text, int offset, CrossingWorkspace &workspace,
                                   RotationCoverage &coverage) {
    BENCH_COUNT(ml_calls, 1);
    if (text.size() <= 1 ||
        coverage.text_range_is_covered(offset, offset + static_cast<int>(text.size()) - 1)) {
        return;
    }

    const size_t left_length = text.size() / 2;
    const int middle = offset + static_cast<int>(left_length);
    const std::string_view left = text.substr(0, left_length);
    const std::string_view right = text.substr(left_length);
    auto cover = [&coverage](int start, int end, int period) { coverage.add(start, end, period); };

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

// True when the word is within a small mismatch budget of having a period of
// 32 or less -- the shape that makes the NSS backend's direct LCE scans long.
//
// Early exit does the work here: on unstructured input the mismatch budget is
// exhausted after a handful of positions, so the scan reads a few hundred
// characters rather than 32n.
bool has_small_period(std::string_view text, int word_length) {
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

// Below this length NSS runs unconditionally, without paying for the scan
// above.  Its worst case is quadratic, but 64^2 character operations is a few
// microseconds in absolute terms, and this is the range the enumeration loop
// lives in -- where the scan would itself be a fifth of the budget.  Measured
// worst case in that range, on the most adversarial family, is 1.9x.
constexpr int kNssUnconditionalBelow = 64;

// Which backend `Auto` should use.
//
// Measured on the tuning seed pool under the README_methodology.md protocol,
// one backend call per word (`--max-scan 1`), n from 16 to 65536:
//
//   * NSS is the cheapest backend on every aperiodic family at every length --
//     uniform sigma 2/3/4/26 and Thue-Morse, by 3-5x over Main-Lorentz, and
//     the margin widens with n.  There is no crossover to find on those.
//   * Its one failure mode is a long low-period stretch, which makes the
//     direct LCE scans quadratic.  On a^(n-1)b it loses from n = 32 and the
//     penalty diverges: 1,605x at n = 65536, 14.9 s against Main-Lorentz's
//     9.3 ms.  That cliff, not a length, is what this predicate exists to
//     avoid.
//   * Main-Lorentz is the right fallback for those words: it beat LZ on every
//     periodic point measured, including 9.3 ms against 20.8 ms on a^(n-1)b
//     and 6.5 ms against 25.6 ms on Fibonacci, both at n = 65536.
//
// LZ never won a point in that grid, so Auto no longer selects it; it stays
// available as an explicit choice.  That supersedes the old length-based
// ML-versus-LZ split, whose LZ branch NSS now dominates outright.
//
// Confirmed on the disjoint evaluation pool, 200 points: Auto is within 1.13x
// of the best named backend everywhere except two known cases, and the
// a^(n-1)b cliff is gone -- 9.18 ms against raw NSS's 14.2 s at n = 65536.
// The two residuals are deliberate, not oversights:
//
//   * n = 48 and 64 on the periodic families, up to 1.93x.  That is the price
//     of the gate above, paid so that the enumeration hot path never runs the
//     scan.  It is bounded: the quadratic cannot exceed 64^2 here.
//   * Sturmian input at n >= 4096, 1.39-1.56x.  A Fibonacci word has no small
//     period, so `has_small_period` correctly does not fire, and NSS is chosen
//     while Main-Lorentz would be somewhat better.  Detecting it needs more
//     than a period scan, and the miss is a constant factor rather than a
//     cliff, so it is not worth charging every word for.
RepetitionAlgorithm select_backend(std::string_view text, int word_length) {
    if (word_length <= kNssUnconditionalBelow) {
        return RepetitionAlgorithm::NssRuns;
    }
    if (has_small_period(text, word_length)) {
        return RepetitionAlgorithm::MainLorentz;
    }
    return RepetitionAlgorithm::NssRuns;
}

RepetitionBuckets build_lz_repetition_buckets(const std::string &text,
                                              RotationCoverage *coverage = nullptr,
                                              MasterPhaseProfile *profile = nullptr,
                                              bool no_lcp = false, bool shared_crossing = false,
                                              bool stack_candidates = false,
                                              CrossingWorkspace *reusable_workspace = nullptr,
                                              bool fused_crossing = false,
                                              bool logical_crossing = false) {
    std::vector<int> s_vector, i_vector;
    SAParsingPhaseProfile parsing_profile;
    if (stack_candidates) {
        SA_parsing_no_lcp_stack(text, s_vector, i_vector,
                                profile == nullptr ? nullptr : &parsing_profile);
    } else if (no_lcp) {
        SA_parsing_no_lcp(text, s_vector, i_vector,
                          profile == nullptr ? nullptr : &parsing_profile);
    } else {
        SA_parsing(text, s_vector, i_vector, profile == nullptr ? nullptr : &parsing_profile);
    }
    if (profile != nullptr) {
        profile->sa_build_ns += parsing_profile.suffix.sa_build_ns;
        profile->plcp_build_ns += parsing_profile.suffix.plcp_build_ns;
        profile->lcp_build_ns += parsing_profile.suffix.lcp_build_ns;
        profile->lz_candidate_build_ns += parsing_profile.candidate_build_ns;
        profile->lz_phrase_compare_ns += parsing_profile.phrase_compare_ns;
        profile->lz_factor_postprocess_ns += parsing_profile.factor_postprocess_ns;
    }

    const int factor_count = static_cast<int>(s_vector.size());
    BENCH_COUNT(lz_factors, factor_count);
    const auto bucket_begin = profile == nullptr ? std::chrono::steady_clock::time_point{}
                                                 : std::chrono::steady_clock::now();
    RepetitionBuckets buckets(static_cast<int>(text.size()));
    if (profile != nullptr) {
        profile->lz_bucket_init_ns += std::chrono::duration_cast<std::chrono::nanoseconds>(
                                          std::chrono::steady_clock::now() - bucket_begin)
                                          .count();
    }
    CrossingWorkspace local_workspace;
    CrossingWorkspace &workspace = reusable_workspace == nullptr ? local_workspace : *reusable_workspace;

    // Repetitions that cross an LZ factor boundary.
    {
        ScopedPhaseTimer crossing_timer(profile == nullptr ? nullptr : &profile->lz_crossing_ns);
        for (int i = 2; i < factor_count; ++i) {
            const int left_len =
                2 * (s_vector[i - 1] - s_vector[i - 2]) + (s_vector[i] - s_vector[i - 1]);
            const int requested_left_begin = s_vector[i - 1] - left_len + 1;
            const int left_begin = std::max(requested_left_begin, 0);
            const int boundary = s_vector[i - 1] + 1;
            const std::string_view text_view(text);
            const std::string_view left = text_view.substr(left_begin, boundary - left_begin);
            const std::string_view right =
                text_view.substr(boundary, s_vector[i] - s_vector[i - 1]);
            const std::string_view concatenated =
                text_view.substr(left_begin, left.size() + right.size());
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
            if (shared_crossing) {
                auto should_stop = [coverage]() {
                    return coverage != nullptr && coverage->complete();
                };
                if (reusable_workspace != nullptr || fused_crossing || logical_crossing) {
                    crossing_experimental::both(boundary, left, right, concatenated, workspace,
                                                store, should_stop, reusable_workspace != nullptr,
                                                fused_crossing);
                } else {
                    find_both_repetitions_shared_impl(boundary, left, right, concatenated, workspace,
                                                      store, should_stop);
                }
            } else {
                find_left_repetition_impl(boundary, left, right, concatenated, workspace, store);
                find_right_repetition_impl(boundary, left, right, concatenated, workspace, store);
            }
            if (coverage != nullptr && coverage->complete()) {
                return buckets;
            }
        }
    }

    // Repetitions wholly contained in a copied factor are translated from its
    // source. Keep the witness until propagation is complete; a boolean alone
    // would lose the containment information needed by later factors.
    {
        ScopedPhaseTimer propagation_timer(profile == nullptr ? nullptr
                                                              : &profile->lz_propagation_ns);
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
    }

    return buckets;
}

} // namespace

// for the concatenation of two strings tu, offset = |t|
void find_right_repetition(const int offset, const std::string &left, const std::string &right,
                           std::vector<std::tuple<int, int, int>> &results) {
    const std::string concatenated = left + right;
    CrossingWorkspace workspace;
    auto store = [&results](int start, int end, int period) {
        results.emplace_back(start, end, period);
    };
    find_right_repetition_impl(offset, left, right, concatenated, workspace, store);
}

void find_left_repetition(const int offset, const std::string &left, const std::string &right,
                          std::vector<std::tuple<int, int, int>> &results) {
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

void find_all_repetition_main_lorentz(const std::string &text,
                                      std::vector<std::tuple<int, int, int>> &results) {
    results.clear();
    CrossingWorkspace workspace;
    auto store = [&results](int start, int end, int period) {
        results.emplace_back(start, end, period);
    };
    collect_main_lorentz(text, 0, workspace, store);
}

namespace {

// ---------------------------------------------------------------- NSS runs --
//
// Every maximal repetition has a Lyndon root, and the root starting at i is
// exactly S[i, nss[i]) where nss[i] is the next position whose suffix is
// smaller.  So the runs are recovered by computing nss once per alphabet order
// and extending each candidate period both ways.  Two orders are needed: a run
// whose root is Lyndon under one order need not be under the other.
//
// nss comes from a stack rather than a suffix array.  That matters here far
// more than the asymptotics suggest: libsais spends 8.3 us on a 17-byte input
// and 9.7 us on 33 bytes -- a fixed cost, independent of length -- while the
// entire budget for a Lyndon word at n = 16 is under a microsecond.
//
// Suffix comparisons use direct scans.  On unstructured input those stop after
// a character or two, but the worst case is quadratic; making the bound
// unconditional needs Ellert-Fischer's charged ordering of the LCE queries,
// which is the next step if the constant here proves worth it.

// Length of the longest common prefix of S[i..] and S[j..].
inline int common_prefix(const char *text, int size, int i, int j) {
    int length = 0;
    while (i + length < size && j + length < size && text[i + length] == text[j + length]) {
        BENCH_COUNT(char_cmp, 1);
        ++length;
    }
    BENCH_COUNT(char_cmp, 1);
    return length;
}

// Length of the longest common suffix of S[..i) and S[..j).
inline int common_suffix(const char *text, int i, int j) {
    int length = 0;
    while (i - 1 - length >= 0 && j - 1 - length >= 0 &&
           text[i - 1 - length] == text[j - 1 - length]) {
        BENCH_COUNT(char_cmp, 1);
        ++length;
    }
    BENCH_COUNT(char_cmp, 1);
    return length;
}

// nss[i] = min{ j > i : suffix j is smaller than suffix i }, or `size`.
// `ascending` selects the alphabet order.
//
// The comparison that settles nss[i] has already measured the common prefix of
// the two suffixes, which is exactly the right extension the run needs.  Ellert
// and Fischer's point is to keep it: recomputing it in a second pass doubles
// the scanning for nothing.
void compute_nss(const char *text, int size, bool ascending, std::vector<int> &nss,
                 std::vector<int> &right_lce, std::vector<int> &stack) {
    nss.assign(size, size);
    right_lce.assign(size, 0);
    stack.clear();

    for (int i = size - 1; i >= 0; --i) {
        int shared = 0;
        while (!stack.empty()) {
            const int candidate = stack.back();
            shared = common_prefix(text, size, i, candidate);
            // A suffix that is a proper prefix of the other is the smaller one.
            bool candidate_is_smaller;
            if (candidate + shared == size) {
                candidate_is_smaller = true;
            } else if (i + shared == size) {
                candidate_is_smaller = false;
            } else {
                const unsigned char left = static_cast<unsigned char>(text[candidate + shared]);
                const unsigned char right = static_cast<unsigned char>(text[i + shared]);
                candidate_is_smaller = ascending ? (left < right) : (left > right);
            }
            if (candidate_is_smaller)
                break;
            stack.pop_back();
        }
        if (stack.empty()) {
            nss[i] = size;
        } else {
            nss[i] = stack.back();
            right_lce[i] = shared;
        }
        BENCH_COUNT(cells, 1);
        stack.push_back(i);
    }
}

void collect_nss_runs(const std::string &text, RotationCoverage &coverage, std::vector<int> &nss,
                      std::vector<int> &right_lce, std::vector<int> &stack) {
    const int size = static_cast<int>(text.size());
    const char *data = text.data();

    for (int pass = 0; pass < 2; ++pass) {
        compute_nss(data, size, pass == 0, nss, right_lce, stack);

        for (int i = 0; i < size; ++i) {
            const int next = nss[i];
            if (next >= size)
                continue;
            const int period = next - i;
            if (!coverage.period_is_relevant(period))
                continue;

            // A run needs left + right >= period to reach exponent 2, so the
            // left scan can stop as soon as it has enough -- but the exact
            // boundary is still needed for the interval it covers, so it only
            // saves work when the run does not exist.
            const int right = right_lce[i];
            const int left = common_suffix(data, i, next);
            if (left + right >= period) {
                coverage.add(i - left, next + right - 1, period);
                if (coverage.complete())
                    return;
            }
        }
    }
}

// The shared body: fills `coverage` for the doubled text using the requested
// backend.  Both entry points below differ only in where the storage lives.
void cover_rotations(const std::string &text, int word_length, RepetitionAlgorithm algorithm,
                     CrossingWorkspace &workspace, RotationCoverage &coverage) {
    if (algorithm == RepetitionAlgorithm::Auto) {
        algorithm = select_backend(text, word_length);
    }

    if (algorithm == RepetitionAlgorithm::LzFactorization ||
        algorithm == RepetitionAlgorithm::LzSharedCrossing ||
        algorithm == RepetitionAlgorithm::LzNoLcp ||
        algorithm == RepetitionAlgorithm::LzNoLcpSharedCrossing ||
        algorithm == RepetitionAlgorithm::LzNoLcpStack ||
        algorithm == RepetitionAlgorithm::LzNoLcpStackSharedCrossing ||
        algorithm == RepetitionAlgorithm::LzSparseTransitions) {
        build_lz_repetition_buckets(
            text, &coverage, nullptr,
            algorithm != RepetitionAlgorithm::LzFactorization &&
                algorithm != RepetitionAlgorithm::LzSharedCrossing,
            algorithm == RepetitionAlgorithm::LzSharedCrossing ||
                algorithm == RepetitionAlgorithm::LzNoLcpSharedCrossing ||
                algorithm == RepetitionAlgorithm::LzNoLcpStackSharedCrossing ||
                algorithm == RepetitionAlgorithm::LzSparseTransitions,
            algorithm == RepetitionAlgorithm::LzNoLcpStack ||
                algorithm == RepetitionAlgorithm::LzNoLcpStackSharedCrossing);
    } else if (algorithm == RepetitionAlgorithm::MainLorentz) {
        collect_main_lorentz_coverage(text, 0, workspace, coverage);
    } else if (algorithm == RepetitionAlgorithm::LyndonTree) {
        collect_lyndon_repetitions(text, coverage);
    } else if (algorithm == RepetitionAlgorithm::NssRuns) {
        collect_nss_runs(text, coverage, workspace.lp, workspace.ls, workspace.pattern);
    } else {
        throw std::invalid_argument("Unknown repetition backend");
    }
}

} // namespace

void find_unbordered_rotation_indicators(const std::string &text, int word_length,
                                         RepetitionAlgorithm algorithm,
                                         std::vector<bool> &indicator) {
    if (is_crossing_experiment(algorithm)) {
        RotationScratch scratch;
        find_unbordered_rotations(std::string_view(text).substr(0,word_length),algorithm,scratch);
        scratch.to_vector(indicator);
        return;
    }
    if (algorithm == RepetitionAlgorithm::LzSparseTransitions) {
        indicator.assign(word_length, false);
        CrossingWorkspace sparse_workspace;
        auto report = [&indicator](int rotation) { indicator[rotation] = true; };
        if (classify_sparse_transition_rotations(std::string_view(text).substr(0, word_length),
                                                 word_length, sparse_workspace, report)) {
            return;
        }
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

namespace {
bool is_crossing_experiment(RepetitionAlgorithm algorithm) {
    return algorithm == RepetitionAlgorithm::LzStackSharedReuse ||
           algorithm == RepetitionAlgorithm::LzStackSharedLogical ||
           algorithm == RepetitionAlgorithm::LzStackSharedFused ||
           algorithm == RepetitionAlgorithm::LzStackSharedReuseFused ||
           algorithm == RepetitionAlgorithm::EllertFischerRuns;
}

void run_crossing_experiment(std::string_view word, RepetitionAlgorithm algorithm,
                             RotationScratch &scratch, MasterPhaseProfile *profile) {
    const int n = static_cast<int>(word.size());
    {
        ScopedPhaseTimer timer(profile == nullptr ? nullptr : &profile->scratch_reset_ns);
        scratch.reset(n);
    }
    if (n == 0) {
        scratch.indicator_.clear();
        return;
    }
    const bool ef = algorithm == RepetitionAlgorithm::EllertFischerRuns;
    {
        ScopedPhaseTimer timer(profile == nullptr ? nullptr : &profile->doubled_text_ns);
        if (ef) {
            // Author API requires a smaller sentinel at BOTH ends. All supported
            // enumeration alphabet symbols are positive byte values.
            scratch.ef_text.resize(static_cast<std::size_t>(n) * 2 + 2);
            scratch.ef_text.front() = scratch.ef_text.back() = 0;
            for (int i = 0; i < n; ++i) {
                const auto c = static_cast<std::uint8_t>(word[i]);
                if (c == 0) throw std::invalid_argument("EF requires a positive-byte alphabet");
                scratch.ef_text[i + 1] = scratch.ef_text[n + i + 1] = c;
            }
        } else {
            scratch.doubled.assign(word.begin(), word.end());
            scratch.doubled.append(word.begin(), word.end());
            scratch.doubled.push_back('$');
        }
    }
    const auto coverage_begin = profile == nullptr ? std::chrono::steady_clock::time_point{}
                                                  : std::chrono::steady_clock::now();
    RotationCoverage coverage(n, scratch.bordered, scratch.next_uncovered);
    if (profile != nullptr)
        profile->coverage_init_ns += std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now() - coverage_begin).count();
    if (ef) {
        std::vector<linear_time_runs::run_type<std::uint32_t>> runs;
        {
            ScopedPhaseTimer timer(profile == nullptr ? nullptr : &profile->runs_build_ns);
            runs = linear_time_runs::compute_all_runs<std::uint8_t, std::uint32_t>(
                scratch.ef_text.data(), scratch.ef_text.size());
        }
        {
            // Include destruction of the author's output list in this phase.
            ScopedPhaseTimer timer(profile == nullptr ? nullptr : &profile->runs_coverage_ns);
            for (const auto &run : runs) {
                const int start = static_cast<int>(run.start) - 1;
                const int end = start + static_cast<int>(run.length) - 1;
                coverage.add(start, end, static_cast<int>(run.period));
            }
            std::vector<linear_time_runs::run_type<std::uint32_t>>().swap(runs);
        }
    } else {
        const bool reuse = algorithm == RepetitionAlgorithm::LzStackSharedReuse ||
                           algorithm == RepetitionAlgorithm::LzStackSharedReuseFused;
        const bool fused = algorithm == RepetitionAlgorithm::LzStackSharedFused ||
                           algorithm == RepetitionAlgorithm::LzStackSharedReuseFused;
        build_lz_repetition_buckets(scratch.doubled, &coverage, profile, true, true, true,
                                    reuse ? &scratch.workspace : nullptr, fused, true);
    }
    {
        ScopedPhaseTimer timer(profile == nullptr ? nullptr : &profile->indicator_finish_ns);
        coverage.finish(scratch.indicator_);
    }
}
} // namespace

void find_unbordered_rotations(std::string_view word, RepetitionAlgorithm algorithm,
                               RotationScratch &scratch) {
    if (is_crossing_experiment(algorithm)) {
        run_crossing_experiment(word, algorithm, scratch, nullptr);
        return;
    }
    const int word_length = static_cast<int>(word.size());
    scratch.reset(word_length);

    if (algorithm == RepetitionAlgorithm::LzSparseTransitions) {
        const std::size_t indicator_words = (static_cast<std::size_t>(word_length) + 63) / 64;
        scratch.indicator_.assign(indicator_words, 0);
        scratch.sparse_unbordered_rotations_.clear();
        auto report = [&scratch](int rotation) {
            scratch.indicator_[static_cast<std::size_t>(rotation) >> 6] |= 1ULL << (rotation & 63);
            scratch.sparse_unbordered_rotations_.push_back(rotation);
        };
        if (classify_sparse_transition_rotations(word, word_length, scratch.workspace, report)) {
            scratch.sparse_unbordered_rotations_valid_ = true;
            return;
        }
        scratch.sparse_unbordered_rotations_.clear();
    }

    // Rebuild the doubled text in place; `assign` reuses the existing capacity.
    scratch.doubled.assign(word.begin(), word.end());
    scratch.doubled.append(word.begin(), word.end());
    scratch.doubled.push_back('$');

#ifdef BENCH_ABLATE
    if (bench_ablate_level >= 3)
        return;
#endif
    RotationCoverage coverage(word_length, scratch.bordered, scratch.next_uncovered);
#ifdef BENCH_ABLATE
    if (bench_ablate_level >= 2)
        return;
#endif
    cover_rotations(scratch.doubled, word_length, algorithm, scratch.workspace, coverage);
#ifdef BENCH_ABLATE
    if (bench_ablate_level >= 1)
        return;
#endif
    coverage.finish(scratch.indicator_);
}

void find_unbordered_rotations_profiled_master(std::string_view word, RotationScratch &scratch,
                                               MasterPhaseProfile &profile,
                                               RepetitionAlgorithm algorithm) {
    if (is_crossing_experiment(algorithm)) {
        run_crossing_experiment(word, algorithm, scratch, &profile);
        return;
    }
    if (algorithm != RepetitionAlgorithm::LzFactorization &&
        algorithm != RepetitionAlgorithm::LzSharedCrossing &&
        algorithm != RepetitionAlgorithm::LzNoLcp &&
        algorithm != RepetitionAlgorithm::LzNoLcpSharedCrossing &&
        algorithm != RepetitionAlgorithm::LzNoLcpStack &&
        algorithm != RepetitionAlgorithm::LzNoLcpStackSharedCrossing) {
        throw std::invalid_argument("profiled Master requires an LZ backend");
    }
    const int word_length = static_cast<int>(word.size());

    {
        ScopedPhaseTimer timer(&profile.scratch_reset_ns);
        scratch.reset(word_length);
    }
    {
        ScopedPhaseTimer timer(&profile.doubled_text_ns);
        scratch.doubled.assign(word.begin(), word.end());
        scratch.doubled.append(word.begin(), word.end());
        scratch.doubled.push_back('$');
    }

    // Keep the coverage object's lifetime through finish(), but time only its
    // O(n) array initialization here.
    const auto coverage_begin = std::chrono::steady_clock::now();
    RotationCoverage coverage(word_length, scratch.bordered, scratch.next_uncovered);
    profile.coverage_init_ns += std::chrono::duration_cast<std::chrono::nanoseconds>(
                                    std::chrono::steady_clock::now() - coverage_begin)
                                    .count();

    build_lz_repetition_buckets(scratch.doubled, &coverage, &profile,
                                algorithm != RepetitionAlgorithm::LzFactorization &&
                                    algorithm != RepetitionAlgorithm::LzSharedCrossing,
                                algorithm == RepetitionAlgorithm::LzSharedCrossing ||
                                    algorithm == RepetitionAlgorithm::LzNoLcpSharedCrossing ||
                                    algorithm == RepetitionAlgorithm::LzNoLcpStackSharedCrossing,
                                algorithm == RepetitionAlgorithm::LzNoLcpStack ||
                                    algorithm == RepetitionAlgorithm::LzNoLcpStackSharedCrossing);

    {
        ScopedPhaseTimer timer(&profile.indicator_finish_ns);
        coverage.finish(scratch.indicator_);
    }
}

void RotationScratch::reset(int word_length) {
    word_length_ = word_length;
    sparse_unbordered_rotations_valid_ = false;
    sparse_unbordered_rotations_.clear();
    doubled.reserve(static_cast<std::size_t>(word_length) * 2 + 1);
    bordered.reserve(word_length);
    next_uncovered.reserve(static_cast<std::size_t>(word_length) + 1);
    indicator_.reserve((static_cast<std::size_t>(word_length) + 63) / 64);
}

void RotationScratch::to_vector(std::vector<bool> &out) const {
    out.assign(word_length_, false);
    for (int i = 0; i < word_length_; ++i) {
        if (is_unbordered(i))
            out[i] = true;
    }
}

#include "crossing_factorial_impl.h"
#include "crossing_adaptive_impl.h"
#include "crossing_batch_impl.h"
