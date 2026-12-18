#include "../src/run_structure/circular_runs.h"
#include "../src/enumeration.h"
#include "../src/run_structure/repetition.h"
#include <gtest/gtest.h>
#include <random>
#include <string>
#include <vector>

namespace {
namespace cr = circular_runs;

// Direct definition: rotation r is unbordered iff no 1 <= p < n has
// rot[0..p) == rot[n-p..n).
std::vector<bool> brute(const std::string &w) {
    const int n = static_cast<int>(w.size());
    std::vector<bool> out(n, true);
    for (int r = 0; r < n; ++r) {
        for (int p = 1; p < n && out[r]; ++p) {
            bool eq = true;
            for (int k = 0; k < p && eq; ++k) eq = w[(r + k) % n] == w[(r + n - p + k) % n];
            if (eq) out[r] = false;
        }
    }
    return out;
}

std::vector<bool> circular(const std::string &w, cr::Scratch &s) {
    cr::unbordered_rotations(w, s);
    std::vector<bool> out(w.size());
    for (int r = 0; r < static_cast<int>(w.size()); ++r) out[r] = cr::is_unbordered(s, r);
    return out;
}

std::vector<bool> ef(const std::string &w) {
    RotationScratch rs;
    find_unbordered_rotations(w, RepetitionAlgorithm::EllertFischerRuns, rs);
    std::vector<bool> out(w.size());
    for (int r = 0; r < static_cast<int>(w.size()); ++r) out[r] = rs.is_unbordered(r);
    return out;
}

std::string word_of(std::uint64_t code, int n, int sigma, char base = 'a') {
    std::string w(n, base);
    for (int i = 0; i < n; ++i) {
        w[i] = static_cast<char>(base + code % sigma);
        code /= sigma;
    }
    return w;
}

TEST(CircularRuns, ExhaustiveSmallWords) {
    cr::Scratch s; // reused across words: buffer reuse is part of the contract
    for (long long budget : {-1LL, 0LL, 1LL})
    for (int sigma : {2, 3, 4}) {
        const int max_n = sigma == 2 ? 16 : sigma == 3 ? 10 : 8;
        for (int n = 1; n <= max_n; ++n) {
            std::uint64_t total = 1;
            for (int k = 0; k < n; ++k) total *= sigma;
            for (std::uint64_t code = 0; code < total; ++code) {
                const std::string w = word_of(code, n, sigma);
                s.wrap_budget = budget;
                ASSERT_EQ(circular(w, s), brute(w)) << w << " budget " << budget;
            }
        }
    }
}

TEST(CircularRuns, GeneratedNssAndIndicators) {
    cr::Scratch s;
    for (int sigma : {2, 3}) {
        const auto alphabet = std::string_view("abc").substr(0, sigma);
        for (int n = 1; n <= 7; ++n) {
            std::vector<std::string> expected;
            enumerateLyndonWords(n, sigma, expected, false, 0);
            std::vector<std::string> words;
            cr::for_each_lyndon_with_nss(n, alphabet, s,
                [&](std::string_view word, cr::LyndonNssView nss) {
                    words.emplace_back(word);
                    EXPECT_EQ(nss.size, word.size());
                    const auto indicator = brute(words.back());
                    for (std::uint32_t i = 0; i < word.size(); ++i) {
                        auto next = i + 1;
                        while (next < word.size() && word.substr(next) >= word.substr(i))
                            ++next;
                        EXPECT_EQ(nss.next_smaller_suffix(i), next) << word << " at " << i;
                        EXPECT_EQ(nss.longest_lyndon_prefix(i), next - i) << word << " at " << i;
                        EXPECT_EQ(cr::is_unbordered(s, i), indicator[i]) << word << " at " << i;
                    }
                    return false;
                });
            EXPECT_EQ(words, expected);
        }
    }
}

TEST(CircularRuns, HighBytesAndComplementOrder) {
    // Symbols near both ends of the byte range exercise the complemented order.
    cr::Scratch s;
    for (int n = 1; n <= 9; ++n) {
        std::uint64_t total = 1;
        for (int k = 0; k < n; ++k) total *= 3;
        for (std::uint64_t code = 0; code < total; ++code) {
            std::string w = word_of(code, n, 3);
            for (char &c : w) c = c == 'a' ? '\x01' : c == 'b' ? '\x7f' : '\xff';
            ASSERT_EQ(circular(w, s), brute(w));
        }
    }
}

std::string fibonacci(int n) {
    std::string a = "a", b = "ab";
    while (static_cast<int>(b.size()) < n) { std::string c = b + a; a = b; b = c; }
    return b.substr(0, n);
}

std::string thue_morse(int n) {
    std::string w(n, 'a');
    for (int i = 0; i < n; ++i) w[i] = __builtin_popcount(static_cast<unsigned>(i)) % 2 ? 'b' : 'a';
    return w;
}

TEST(CircularRuns, StructuredAndPerturbedAgainstBruteForce) {
    cr::Scratch s;
    std::mt19937 rng(20261020);
    for (int n = 2; n <= 200; ++n) {
        std::vector<std::string> words = {fibonacci(n), thue_morse(n), std::string(n - 1, 'a') + "b",
                                          std::string(n, 'a')};
        for (int p : {1, 2, 3, 5, 7, n / 3 + 1, n / 2, n / 2 + 1}) {
            if (p < 1) continue;
            std::string base(p, 'a');
            for (int k = 0; k < p; ++k) base[k] = static_cast<char>('a' + rng() % 3);
            std::string w(n, 'a');
            for (int i = 0; i < n; ++i) w[i] = base[i % p];
            words.push_back(w);
            w[rng() % n] = 'd';
            words.push_back(w);
            w[rng() % n] = 'e';
            words.push_back(w);
        }
        for (const auto &w : words)
            for (long long budget : {-1LL, 0LL, 1LL}) {
                s.wrap_budget = budget;
                ASSERT_EQ(circular(w, s), brute(w)) << w << " budget " << budget;
            }
    }
}

TEST(CircularRuns, LargeRandomAndStructuredAgainstEllertFischer) {
    cr::Scratch s;
    std::mt19937 rng(17);
    for (int n : {1000, 4096, 65537, 300000}) {
        for (int sigma : {2, 3, 4, 8, 26, 52}) {
            std::string w(n, 'a');
            for (auto &c : w) c = static_cast<char>('A' + rng() % sigma);
            ASSERT_EQ(circular(w, s), ef(w)) << n << ' ' << sigma;
        }
        ASSERT_EQ(circular(fibonacci(n), s), ef(fibonacci(n)));
        ASSERT_EQ(circular(thue_morse(n), s), ef(thue_morse(n)));
        std::string u(n - 1, 'a');
        u += 'b';
        ASSERT_EQ(circular(u, s), ef(u));
        std::string np(n, 'a');
        for (int i = 0; i < n; ++i) np[i] = static_cast<char>('a' + (i % 37) % 3);
        for (int k = 0; k < 20; ++k) np[rng() % n] = static_cast<char>('a' + rng() % 3);
        ASSERT_EQ(circular(np, s), ef(np));
    }
}

TEST(CircularRuns, BothWrapPathsAreExercised) {
    cr::Scratch s;
    std::uint64_t direct = 0, tables = 0;
    for (int n = 2; n <= 300; ++n) {
        const std::string u = std::string(n - 1, 'a') + "b";
        s.wrap_budget = -1;
        cr::unbordered_rotations(u, s);
        direct += s.wrap_chars;
        tables += s.z_tables;
    }
    EXPECT_GT(direct, 0u);
    EXPECT_GT(tables, 0u); // almost-unary words exhaust the direct budget
}

TEST(CircularRuns, RejectsZeroByte) {
    cr::Scratch s;
    EXPECT_THROW(cr::unbordered_rotations(std::string("a\0b", 3), s), std::invalid_argument);
}

} // namespace
