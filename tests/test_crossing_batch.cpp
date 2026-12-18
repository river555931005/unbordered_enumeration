#include "../src/run_structure/crossing_batch.h"
#include "../src/run_structure/crossing_certificate.h"
#include "../src/string_utils/KMP_unbordered.h"
#include <gtest/gtest.h>
#include <climits>
#include <random>

namespace {
namespace cb = crossing_batch;
using Triple = std::tuple<int, int, int>;

const std::vector<std::string> kAllMethods = {"shared", "demand", "sieve4", "c000", "c001",
                                              "c010", "c011", "c100", "c101", "c110", "c111"};

cb::Config config(const std::string &name) {
    cb::Config c;
    EXPECT_TRUE(cb::parse_method(name, c)) << name;
    return c;
}

// Original generic crossing (old KMP tables), left stream then right stream,
// filtered by cap exactly as the pipeline store does.
std::vector<Triple> original_boundary(const std::string &left, const std::string &right, int cap) {
    std::vector<Triple> full, out;
    find_left_repetition(static_cast<int>(left.size()), left, right, full);
    find_right_repetition(static_cast<int>(left.size()), left, right, full);
    for (const auto &x : full)
        if (std::get<2>(x) <= cap) out.push_back(x);
    return out;
}

// Witness w is dominated by d: smaller-or-equal period and centre interval
// contained, so it cannot lower M at any centre.
bool dominated_by(const Triple &w, const Triple &d) {
    const auto [s, e, p] = w;
    const auto [s2, e2, p2] = d;
    return p2 <= p && s2 + p2 <= s + p && e - p + 1 <= e2 - p2 + 1;
}

void check_boundary(const std::string &left, const std::string &right, std::vector<int> caps) {
    std::vector<Triple> actual, skipped;
    for (int cap : caps) {
        const auto expected = original_boundary(left, right, cap);
        for (unsigned budget : {0u, 1u, 8u, 1024u}) {
            std::vector<Triple> legacy;
            crossing_certificate::witnesses(left, right, cap, legacy, budget, 4);
            ASSERT_EQ(expected, legacy);
            for (bool T : {false, true})
                for (bool B : {false, true}) {
                    cb::Profile profile;
                    cb::boundary_witnesses(left, right, cap, T, B, false, actual, budget,
                                           std::numeric_limits<std::size_t>::max(), &profile);
                    ASSERT_EQ(expected, actual) << left << "|" << right << " cap=" << cap
                                                << " budget=" << budget << " T=" << T << " B=" << B;
                    EXPECT_LE(profile.counts[cb::CharacterComparisons],
                              static_cast<std::uint64_t>(budget) * (left.size() + right.size()));
                    EXPECT_EQ(profile.counts[cb::Candidates],
                              profile.counts[cb::Rejected] + profile.counts[cb::ExactCandidates]);
                    // Early stop: the stream is cut at exactly the same witness.
                    for (std::size_t limit : {std::size_t{0}, std::size_t{1}, std::size_t{2},
                                              std::size_t{5}}) {
                        cb::boundary_witnesses(left, right, cap, T, B, false, actual, budget, limit);
                        auto prefix = expected;
                        prefix.resize(std::min(prefix.size(), limit));
                        ASSERT_EQ(prefix, actual) << "limit=" << limit;
                    }
                    if (!B) continue;
                    // Skip mode: an ordered sub-stream; every removed witness is
                    // dominated by a witness that is still emitted.
                    cb::boundary_witnesses(left, right, cap, T, true, true, skipped, budget);
                    std::size_t k = 0;
                    for (const auto &w : expected) {
                        if (k < skipped.size() && skipped[k] == w) {
                            ++k;
                            continue;
                        }
                        bool covered = false;
                        for (const auto &d : skipped) covered = covered || dominated_by(w, d);
                        ASSERT_TRUE(covered) << left << "|" << right << " cap=" << cap;
                    }
                    ASSERT_EQ(k, skipped.size()) << "skip mode emitted a non-original witness";
                }
        }
    }
}

std::string from_code(int code, int n, int sigma) {
    std::string s(n, 'a');
    for (char &c : s) {
        c = static_cast<char>('a' + code % sigma);
        code /= sigma;
    }
    return s;
}

std::vector<bool> kmp_indicator(const std::string &s) {
    std::vector<bool> out(s.size());
    for (std::size_t i = 0; i < s.size(); ++i)
        out[i] = KMP_is_unbordered(s.substr(i) + s.substr(0, i));
    return out;
}

// Least p with T[c-p..c) == T[c..c+p), p <= cap; INT_MAX if none.
std::vector<int> brute_center_minimum(const std::string &t, int cap) {
    const int N = static_cast<int>(t.size());
    std::vector<int> M(N, INT_MAX);
    for (int c = 0; c < N; ++c)
        for (int p = 1; p <= cap && c - p >= 0 && c + p <= N; ++p)
            if (t.compare(c - p, p, t, c, p) == 0) {
                M[c] = p;
                break;
            }
    return M;
}

void check_word(const std::string &s, RotationScratch &scratch, bool brute,
                const std::vector<unsigned> &budgets = {8}) {
    std::vector<bool> expected, actual;
    if (brute) expected = kmp_indicator(s);
    else {
        crossing_certificate::find(s, scratch);
        scratch.to_vector(expected);
    }
    for (unsigned budget : budgets)
        for (const auto &name : kAllMethods) {
            for (unsigned mode : {unsigned{cb::Plain}, unsigned{cb::Timers}, unsigned{cb::Counters}}) {
                cb::Profile profile;
                cb::find(s, config(name), scratch, &profile, mode, budget);
                scratch.to_vector(actual);
                ASSERT_EQ(expected, actual) << name << " mode=" << mode << " budget=" << budget
                                            << " n=" << s.size();
            }
        }
}

void check_streams_and_centres(const std::string &s) {
    std::vector<Triple> c0, p0, c1, p1;
    cb::witness_streams(s, config("sieve4"), c0, p0);
    std::vector<Triple> cs, ps;
    cb::witness_streams(s, config("shared"), cs, ps);
    ASSERT_EQ(cs, c0) << s; // cap filtering of shared == capped sieve
    ASSERT_EQ(ps, p0) << s;
    for (int route : {0, cb::kRouteWindow})
        for (const char *name : {"c000", "c001", "c010", "c011"}) {
            cb::witness_streams(s, config(name), c1, p1, 8, route);
            ASSERT_EQ(c0, c1) << name << " " << s << " route=" << route;
            ASSERT_EQ(p0, p1) << name << " " << s << " route=" << route;
        }
    const int n = static_cast<int>(s.size());
    const std::string doubled = s + s + "$";
    const auto brute = brute_center_minimum(doubled, n / 2);
    for (int route : {0, cb::kRouteWindow})
    for (bool T : {false, true})
        for (bool B : {false, true}) {
            std::vector<int> M;
            cb::center_minimum(s, T, B, M, 8, route);
            ASSERT_EQ(M.size(), doubled.size());
            for (int c = 0; c < static_cast<int>(M.size()); ++c) {
                // Soundness everywhere: every recorded value is a genuine square.
                if (M[c] != INT_MAX) {
                    ASSERT_GE(M[c], brute[c]) << s << " c=" << c;
                    ASSERT_EQ(0, doubled.compare(c - M[c], M[c], doubled, c, M[c])) << s;
                }
            }
            // Exactness on every centre: least square of half-length <= n/2.
            ASSERT_EQ(brute, M) << s << " T=" << T << " B=" << B;
        }
}
} // namespace

TEST(CrossingBatch, ExhaustiveBoundariesAgainstOriginalStream) {
    for (int n = 2; n <= 10; ++n)
        for (int code = 0; code < (1 << n); ++code) {
            const auto s = from_code(code, n, 2);
            std::vector<int> caps;
            for (int cap = 0; cap <= n; ++cap) caps.push_back(cap);
            for (int split = 1; split < n; ++split) check_boundary(s.substr(0, split), s.substr(split), caps);
        }
    for (int code = 0; code < 6561; ++code) {
        const auto s = from_code(code, 8, 3);
        for (int split = 1; split < 8; ++split)
            check_boundary(s.substr(0, split), s.substr(split), {0, 1, 2, 3, 4, 8});
    }
}

TEST(CrossingBatch, PeriodicPerturbedAndRandomBoundaries) {
    std::mt19937 rng(20261019);
    for (int n : {15, 16, 17, 33, 64, 127, 300, 1000}) {
        for (int period : {1, 2, 3, 5, 7, 12}) {
            for (int sigma : {2, 3, 26}) {
                std::string root(period, 'a');
                for (char &c : root) c = static_cast<char>('a' + rng() % sigma);
                std::string s(n, 'a');
                for (int i = 0; i < n; ++i) s[i] = root[i % period];
                for (int flips : {0, 1, 3}) {
                    std::string t = s;
                    for (int f = 0; f < flips; ++f) t[rng() % n] = static_cast<char>('a' + rng() % sigma);
                    for (int split : {1, 2, n / 4, n / 3, n / 2, 2 * n / 3, n - 2, n - 1})
                        if (split >= 1 && split < n)
                            check_boundary(t.substr(0, split), t.substr(split), {0, 3, n / 4, n / 2, n});
                }
            }
        }
        for (int sigma : {2, 4, 52, 256})
            for (int sample = 0; sample < 4; ++sample) {
                std::string s(n, 'a');
                for (char &c : s) c = static_cast<char>(1 + rng() % (sigma - 1));
                const int split = 1 + static_cast<int>(rng() % (n - 1));
                check_boundary(s.substr(0, split), s.substr(split), {n / 2, n});
            }
    }
}

TEST(CrossingBatch, ExhaustiveWordsKmpStreamsAndCentres) {
    RotationScratch scratch; // reused across lengths and methods on purpose
    for (int n = 1; n <= 12; ++n)
        for (int code = 0; code < (1 << n); ++code) {
            const auto s = from_code(code, n, 2);
            check_word(s, scratch, true, n <= 8 ? std::vector<unsigned>{0, 1, 8} : std::vector<unsigned>{8});
            check_streams_and_centres(s);
        }
    for (int n = 1; n <= 7; ++n) {
        int total = 1;
        for (int i = 0; i < n; ++i) total *= 3;
        for (int code = 0; code < total; ++code) {
            const auto s = from_code(code, n, 3);
            check_word(s, scratch, true);
            check_streams_and_centres(s);
        }
    }
}

TEST(CrossingBatch, StructuredWordsAgainstKmp) {
    RotationScratch scratch;
    std::mt19937 rng(171300);
    std::vector<std::string> words;
    for (int n : {64, 65, 255, 600, 1500}) {
        words.push_back(std::string(n - 1, 'a') + "b");
        std::string fib = "a", prev = "b";
        while (static_cast<int>(fib.size()) < n) {
            auto next = fib + prev;
            prev = fib;
            fib = next;
        }
        words.push_back(fib.substr(0, n));
        std::string tm = "a";
        while (static_cast<int>(tm.size()) < n) {
            std::string inv = tm;
            for (char &c : inv) c = c == 'a' ? 'b' : 'a';
            tm += inv;
        }
        words.push_back(tm.substr(0, n));
        for (int period : {2, 3, 7, n / 8}) {
            for (int sigma : {2, 8, 52}) {
                std::string root(period, 'a');
                for (char &c : root) c = static_cast<char>('A' + rng() % sigma);
                std::string s(n, 'a');
                for (int i = 0; i < n; ++i) s[i] = root[i % period];
                words.push_back(s);
                s[rng() % n] = static_cast<char>('A' + rng() % sigma);
                words.push_back(s);
                for (int f = 0; f < n / 100 + 1; ++f) s[rng() % n] = static_cast<char>('A' + rng() % sigma);
                words.push_back(s);
            }
        }
        for (int sigma : {2, 3, 4, 8, 16, 26, 52}) {
            std::string s(n, 'a');
            for (char &c : s) c = static_cast<char>('A' + rng() % sigma);
            words.push_back(s);
        }
    }
    for (const auto &w : words) {
        check_word(w, scratch, w.size() <= 600, {0, 1, 8});
        if (w.size() <= 255) check_streams_and_centres(w);
    }
}

TEST(CrossingBatch, LargeInputsAllMethodsAgree) {
    RotationScratch scratch;
    std::mt19937 rng(171301);
    for (int n : {4096, 65536, 1 << 18}) {
        check_word(std::string(n - 1, 'a') + "b", scratch, false);
        std::string fib = "a", prev = "b";
        while (static_cast<int>(fib.size()) < n) {
            auto next = fib + prev;
            prev = fib;
            fib = next;
        }
        check_word(fib.substr(0, n), scratch, false);
        for (int sigma : {2, 8, 52}) {
            std::string s(n, 'a');
            for (char &c : s) c = static_cast<char>('A' + rng() % sigma);
            check_word(s, scratch, false);
        }
    }
}

TEST(CrossingBatch, Contracts) {
    RotationScratch s;
    std::vector<Triple> out;
    cb::Config c;
    EXPECT_FALSE(cb::parse_method("c0101", c));
    EXPECT_FALSE(cb::parse_method("c2", c));
    for (const auto &name : kAllMethods) {
        ASSERT_TRUE(cb::parse_method(name, c));
        EXPECT_EQ(name, cb::method_name(c));
        cb::find("", c, s);
        EXPECT_TRUE(s.indicator_.empty());
    }
    EXPECT_THROW(cb::find("abc", config("c111"), s, nullptr, cb::Plain, 1025), std::length_error);
    EXPECT_THROW(cb::boundary_witnesses("a", "b", 1, false, false, true, out), std::invalid_argument);
    EXPECT_THROW(cb::boundary_witnesses("", "b", 1, false, false, false, out), std::invalid_argument);
    EXPECT_THROW(cb::witness_streams("ab", config("c100"), out, out), std::invalid_argument);
}

// Guards against vacuous passes: the batch segments, closed forms, the far
// certificate and the forced fallbacks must all be reached by inputs that the
// exact-stream tests above also cover.
TEST(CrossingBatch, NewPathsAreExercised) {
    cb::Profile total;
    std::vector<Triple> out;
    std::mt19937 rng(5);
    for (int n : {40, 200, 1000})
        for (int period : {1, 2, 3, 5})
            for (int flips : {0, 1}) {
                std::string root(period, 'a');
                for (char &c : root) c = static_cast<char>('a' + rng() % 3);
                std::string s(n, 'a');
                for (int i = 0; i < n; ++i) s[i] = root[i % period];
                if (period > 1) root[0] = root[0] == 'a' ? 'b' : 'a';
                for (int f = 0; f < flips; ++f) s[rng() % n] = 'z';
                for (int split : {n / 3, n / 2, 2 * n / 3})
                    for (unsigned budget : {0u, 8u})
                        for (bool skip : {false, true}) {
                            cb::Profile p;
                            cb::boundary_witnesses(s.substr(0, split), s.substr(split), n, true, true, skip,
                                                   out, budget, std::numeric_limits<std::size_t>::max(), &p);
                            ASSERT_EQ(original_boundary(s.substr(0, split), s.substr(split), n).empty(),
                                      out.empty());
                            for (int k = 0; k < cb::CounterCount; ++k) total.counts[k] += p.counts[k];
                        }
            }
    for (int k : {cb::BatchRuns, cb::BatchExcluded, cb::BatchClosedForm, cb::FarRejected,
                  cb::ShortSideCharacters, cb::LeftFallbacks})
        EXPECT_GT(total.counts[k], 0u) << cb::counter_names[k];
}
