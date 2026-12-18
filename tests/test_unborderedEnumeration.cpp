#include "../src/enumeration.h"

#include <algorithm>
#include <chrono>
#include <gtest/gtest.h>
#include <iostream>
#include <random>
#include <vector>

namespace {

std::vector<bool> brute_force_indicators(const std::string &word) {
    std::vector<bool> result(word.size(), false);
    for (size_t shift = 0; shift < word.size(); ++shift) {
        const std::string rotation = word.substr(shift) + word.substr(0, shift);
        result[shift] = KMP_is_unbordered(rotation);
    }
    return result;
}

std::string binary_word(int length, int value) {
    std::string word(length, 'a');
    for (int i = 0; i < length; ++i) {
        if ((value >> i) & 1) {
            word[i] = 'b';
        }
    }
    return word;
}

} // namespace

void implicit_to_explicit(const std::vector<std::string> &implicit_,
                          const std::vector<std::vector<bool>> &indicators,
                          std::vector<std::string> &explicit_) {
    if (implicit_.size() != indicators.size()) {
        throw std::runtime_error("implicit_.size(): " + std::to_string(implicit_.size()) +
                                 " != indicators.size(): " + std::to_string(indicators.size()));
    }
    for (std::size_t i = 0; i < implicit_.size(); ++i) {
        const std::string &s = implicit_[i];
        const std::size_t n = s.size();
        for (std::size_t j = 0; j < n; ++j) {
            if (indicators[i][j]) {
                explicit_.push_back(s.substr(j, n - j) + s.substr(0, j));
            }
        }
    }
}

TEST(SingleUnborderedTest, Case1) {
    std::string word = "aab";
    std::vector<std::string> implicit_, explicit_;
    std::vector<std::vector<bool>> indicators;
    implicit_enumeration_single_word(word, implicit_, indicators);
    implicit_to_explicit(implicit_, indicators, explicit_);
    std::vector<std::string> expected = {"aab", "baa"};
    std::sort(expected.begin(), expected.end());
    std::sort(explicit_.begin(), explicit_.end());
    EXPECT_EQ(expected, explicit_);
}

TEST(SingleUnborderedTest, Case2) {
    std::string word = "aabaabb";
    std::vector<std::string> implicit_, explicit_;
    std::vector<std::vector<bool>> indicators;
    implicit_enumeration_single_word(word, implicit_, indicators);
    implicit_to_explicit(implicit_, indicators, explicit_);
    // std::vector<std::string> words {word};
    // KMP_enumeration(words, results);
    std::vector<std::string> expected = {"aabaabb", "bbaabaa"};
    std::sort(expected.begin(), expected.end());
    std::sort(explicit_.begin(), explicit_.end());
    EXPECT_EQ(expected, explicit_);
}

TEST(SingleUnborderedTest, Case3) {
    std::string word = "abacbabdb";
    std::vector<std::string> implicit_, explicit_;
    std::vector<std::vector<bool>> indicators;
    implicit_enumeration_single_word(word, implicit_, indicators);
    implicit_to_explicit(implicit_, indicators, explicit_);
    // std::vector<std::string> words {word};
    // KMP_enumeration(words, results);
    std::vector<std::string> expected = {"abacbabdb", "abdbabacb", "acbabdbab", "babacbabd",
                                         "babdbabac", "bdbabacba", "cbabdbaba", "dbabacbab"};
    std::sort(expected.begin(), expected.end());
    std::sort(explicit_.begin(), explicit_.end());
    EXPECT_EQ(expected, explicit_);
}

TEST(UnborderedIndicatorDifferentialTest, AllBackendsMatchKmp) {
    for (int length = 1; length <= 10; ++length) {
        for (int value = 0; value < (1 << length); ++value) {
            const std::string word = binary_word(length, value);
            const std::string doubled = word + word + '$';
            const std::vector<bool> expected = brute_force_indicators(word);

            std::vector<bool> lz;
            find_unbordered_rotation_indicators(doubled, length,
                                                RepetitionAlgorithm::LzFactorization, lz);
            EXPECT_EQ(expected, lz) << "LZ mismatch for " << word;

            std::vector<bool> shared_only_lz;
            find_unbordered_rotation_indicators(
                doubled, length, RepetitionAlgorithm::LzSharedCrossing, shared_only_lz);
            EXPECT_EQ(expected, shared_only_lz) << "shared-only LZ mismatch for " << word;

            std::vector<bool> no_lcp_lz;
            find_unbordered_rotation_indicators(doubled, length, RepetitionAlgorithm::LzNoLcp,
                                                no_lcp_lz);
            EXPECT_EQ(expected, no_lcp_lz) << "no-LCP LZ mismatch for " << word;

            std::vector<bool> shared_crossing_lz;
            find_unbordered_rotation_indicators(
                doubled, length, RepetitionAlgorithm::LzNoLcpSharedCrossing, shared_crossing_lz);
            EXPECT_EQ(expected, shared_crossing_lz) << "shared-crossing LZ mismatch for " << word;

            std::vector<bool> stack_shared_crossing_lz;
            find_unbordered_rotation_indicators(doubled, length,
                                                RepetitionAlgorithm::LzNoLcpStackSharedCrossing,
                                                stack_shared_crossing_lz);
            EXPECT_EQ(expected, stack_shared_crossing_lz)
                << "stack shared-crossing LZ mismatch for " << word;

            std::vector<bool> stack_lz;
            find_unbordered_rotation_indicators(doubled, length, RepetitionAlgorithm::LzNoLcpStack,
                                                stack_lz);
            EXPECT_EQ(expected, stack_lz) << "stack no-LCP LZ mismatch for " << word;

            std::vector<bool> sparse_transition_lz;
            find_unbordered_rotation_indicators(
                doubled, length, RepetitionAlgorithm::LzSparseTransitions, sparse_transition_lz);
            EXPECT_EQ(expected, sparse_transition_lz)
                << "sparse-transition LZ mismatch for " << word;

            std::vector<bool> main_lorentz;
            find_unbordered_rotation_indicators(doubled, length, RepetitionAlgorithm::MainLorentz,
                                                main_lorentz);
            EXPECT_EQ(expected, main_lorentz) << "Main-Lorentz mismatch for " << word;

            std::vector<bool> lyndon;
            find_unbordered_rotation_indicators(doubled, length, RepetitionAlgorithm::LyndonTree,
                                                lyndon);
            EXPECT_EQ(expected, lyndon) << "Lyndon mismatch for " << word;

            std::vector<bool> nss;
            find_unbordered_rotation_indicators(doubled, length, RepetitionAlgorithm::NssRuns, nss);
            EXPECT_EQ(expected, nss) << "NSS mismatch for " << word;
        }
    }
}

TEST(UnborderedIndicatorDifferentialTest, RandomAndPeriodicInputsMatchKmp) {
    std::mt19937 generator(26);
    std::vector<std::string> words;
    words.push_back(std::string(256, 'a'));
    words.push_back(std::string(255, 'a') + 'b');

    std::string alternating;
    for (int i = 0; i < 256; ++i) {
        alternating.push_back("ab"[i % 2]);
    }
    words.push_back(alternating);

    for (int sample = 0; sample < 200; ++sample) {
        const int length = 1 + static_cast<int>(generator() % 128);
        const int alphabet_size = sample % 2 == 0 ? 2 : 4;
        std::string word(length, 'a');
        for (char &character : word) {
            character = static_cast<char>('a' + generator() % alphabet_size);
        }
        words.push_back(std::move(word));
    }

    for (const std::string &word : words) {
        const std::string doubled = word + word + '$';
        const std::vector<bool> expected = brute_force_indicators(word);
        for (RepetitionAlgorithm algorithm : {
                 RepetitionAlgorithm::Auto,
                 RepetitionAlgorithm::LzFactorization,
                 RepetitionAlgorithm::LzSharedCrossing,
                 RepetitionAlgorithm::LzNoLcp,
                 RepetitionAlgorithm::LzNoLcpSharedCrossing,
                 RepetitionAlgorithm::LzNoLcpStack,
                 RepetitionAlgorithm::LzNoLcpStackSharedCrossing,
                 RepetitionAlgorithm::LzSparseTransitions,
                 RepetitionAlgorithm::MainLorentz,
                 RepetitionAlgorithm::LyndonTree,
                 RepetitionAlgorithm::NssRuns,
             }) {
            std::vector<bool> actual;
            find_unbordered_rotation_indicators(doubled, static_cast<int>(word.size()), algorithm,
                                                actual);
            EXPECT_EQ(expected, actual) << "Mismatch for " << word;
        }
    }
}

TEST(UnborderedIndicatorDifferentialTest, SparseTransitionsMatchesTernaryExhaustively) {
    for (int length = 1; length <= 9; ++length) {
        int count = 1;
        for (int i = 0; i < length; ++i)
            count *= 3;
        for (int value = 0; value < count; ++value) {
            int encoded = value;
            std::string word(length, 'a');
            for (char &character : word) {
                character = static_cast<char>('a' + encoded % 3);
                encoded /= 3;
            }
            const std::vector<bool> expected = brute_force_indicators(word);
            std::vector<bool> actual;
            find_unbordered_rotation_indicators(word + word + '$', length,
                                                RepetitionAlgorithm::LzSparseTransitions, actual);
            EXPECT_EQ(expected, actual) << "word=" << word;
        }
    }
}

TEST(UnborderedIndicatorDifferentialTest, SparseRotationListMatchesFullIndicator) {
    const std::vector<std::string> words = {"aaaaab", "aaaabaaab", "aabbaaab", "abacabad",
                                            std::string(255, 'a') + 'b'};
    RotationScratch scratch;
    for (const std::string &word : words) {
        const std::vector<bool> expected = brute_force_indicators(word);
        find_unbordered_rotations(word, RepetitionAlgorithm::LzSparseTransitions, scratch);
        ASSERT_TRUE(scratch.has_sparse_unbordered_rotations()) << word;

        std::vector<int> expected_rotations;
        for (int rotation = 0; rotation < static_cast<int>(word.size()); ++rotation) {
            EXPECT_EQ(expected[rotation], scratch.is_unbordered(rotation))
                << "word=" << word << " rotation=" << rotation;
            if (expected[rotation])
                expected_rotations.push_back(rotation);
        }
        EXPECT_EQ(expected_rotations, scratch.sparse_unbordered_rotations()) << word;
    }
}

// `select_backend` switches on a length gate and on a period scan, so Auto
// takes a different branch either side of the gate and on low-period input.
// Those are behavioural boundaries introduced by the selector, not by any
// backend, so they need their own coverage: a routing bug here would send a
// word to a backend that is merely slow, or -- if the branch is wrong -- to
// one whose answer never gets checked against anything.
TEST(BackendSelectionTest, AutoMatchesBruteForceAcrossTheLengthGate) {
    // The gate sits at 64; 63/64/65 straddle it, and the rest cover the range
    // where the quadratic failure mode would otherwise appear.
    for (int length : {2, 31, 62, 63, 64, 65, 66, 127, 128, 129, 200}) {
        std::vector<std::string> words;

        // a^(n-1)b -- period 1, the shape the period scan exists to catch.
        words.push_back(std::string(length - 1, 'a') + 'b');
        // Unary: every rotation is bordered for length > 1.
        words.push_back(std::string(length, 'a'));

        // Small periods either side of the scan's 32-period ceiling.
        for (int period : {2, 3, 7, 31, 32, 33, 40}) {
            if (period >= length)
                continue;
            std::string periodic;
            while (static_cast<int>(periodic.size()) < length) {
                periodic.push_back(static_cast<char>('a' + periodic.size() % period));
            }
            periodic.resize(length);
            words.push_back(periodic);
            // The same word with one character disturbed, which is what keeps
            // it inside the scan's mismatch budget rather than exactly periodic.
            std::string disturbed = periodic;
            disturbed[length / 2] = 'z';
            words.push_back(std::move(disturbed));
        }

        for (const std::string &word : words) {
            const std::string doubled = word + word + '$';
            const std::vector<bool> expected = brute_force_indicators(word);

            std::vector<bool> chosen;
            find_unbordered_rotation_indicators(doubled, length, RepetitionAlgorithm::Auto, chosen);
            EXPECT_EQ(expected, chosen) << "Auto mismatch at length " << length << " for " << word;

            // Whichever branch Auto took, the backend it could have taken has
            // to agree, so a future change to the thresholds cannot silently
            // change an answer.
            for (RepetitionAlgorithm algorithm :
                 {RepetitionAlgorithm::NssRuns, RepetitionAlgorithm::MainLorentz}) {
                std::vector<bool> actual;
                find_unbordered_rotation_indicators(doubled, length, algorithm, actual);
                EXPECT_EQ(expected, actual)
                    << "backend mismatch at length " << length << " for " << word;
            }
        }
    }
}

TEST(UnborderedEnumerationTest, Length2Alphabet4) {
    int length = 2, alphabetSize = 4;
    std::vector<std::string> words, KMP, implicit_, explicit_, nielsen;
    std::vector<std::vector<bool>> indicators;
    nielsen_enumeration(length, alphabetSize, nielsen);
    enumerateLyndonWords(length, alphabetSize, words, true);
    KMP_enumeration(words, KMP);
    implicit_enumeration(words, implicit_, indicators);
    implicit_to_explicit(implicit_, indicators, explicit_);
    std::sort(KMP.begin(), KMP.end());
    std::sort(explicit_.begin(), explicit_.end());
    std::sort(nielsen.begin(), nielsen.end());
    EXPECT_EQ(KMP, explicit_);
    EXPECT_EQ(nielsen, explicit_);
}

TEST(UnborderedEnumerationTest, Length3Alphabet4) {
    int length = 3, alphabetSize = 4;
    std::vector<std::string> words, KMP, implicit_, explicit_, nielsen;
    std::vector<std::vector<bool>> indicators;
    nielsen_enumeration(length, alphabetSize, nielsen);
    enumerateLyndonWords(length, alphabetSize, words, true);
    KMP_enumeration(words, KMP);
    implicit_enumeration(words, implicit_, indicators);
    implicit_to_explicit(implicit_, indicators, explicit_);
    std::sort(KMP.begin(), KMP.end());
    std::sort(explicit_.begin(), explicit_.end());
    std::sort(nielsen.begin(), nielsen.end());
    EXPECT_EQ(KMP, explicit_);
    EXPECT_EQ(nielsen, explicit_);
}

TEST(UnborderedEnumerationTest, Length4Alphabet4) {
    int length = 4, alphabetSize = 4;
    std::vector<std::string> words, KMP, implicit_, explicit_, nielsen;
    std::vector<std::vector<bool>> indicators;
    nielsen_enumeration(length, alphabetSize, nielsen);
    enumerateLyndonWords(length, alphabetSize, words, true);
    KMP_enumeration(words, KMP);
    implicit_enumeration(words, implicit_, indicators);
    implicit_to_explicit(implicit_, indicators, explicit_);
    std::sort(KMP.begin(), KMP.end());
    std::sort(explicit_.begin(), explicit_.end());
    std::sort(nielsen.begin(), nielsen.end());
    EXPECT_EQ(KMP, explicit_);
    EXPECT_EQ(nielsen, explicit_);
}

TEST(UnborderedEnumerationTest, Length7Alphabet4) {
    int length = 7, alphabetSize = 4;
    std::vector<std::string> words, KMP, implicit_, explicit_, nielsen;
    std::vector<std::vector<bool>> indicators;
    nielsen_enumeration(length, alphabetSize, nielsen);
    enumerateLyndonWords(length, alphabetSize, words, true);
    KMP_enumeration(words, KMP);
    implicit_enumeration(words, implicit_, indicators);
    implicit_to_explicit(implicit_, indicators, explicit_);
    std::sort(KMP.begin(), KMP.end());
    std::sort(explicit_.begin(), explicit_.end());
    std::sort(nielsen.begin(), nielsen.end());
    EXPECT_EQ(KMP, explicit_);
    EXPECT_EQ(nielsen, explicit_);
}

TEST(UnborderedEnumerationTest, Length8Alphabet4) {
    int length = 8, alphabetSize = 4;
    std::vector<std::string> words, KMP, implicit_, explicit_, nielsen;
    std::vector<std::vector<bool>> indicators;
    nielsen_enumeration(length, alphabetSize, nielsen);
    enumerateLyndonWords(length, alphabetSize, words, true);
    KMP_enumeration(words, KMP);
    implicit_enumeration(words, implicit_, indicators);
    implicit_to_explicit(implicit_, indicators, explicit_);
    std::sort(KMP.begin(), KMP.end());
    std::sort(explicit_.begin(), explicit_.end());
    std::sort(nielsen.begin(), nielsen.end());
    EXPECT_EQ(KMP, explicit_);
    EXPECT_EQ(nielsen, explicit_);
}

TEST(UnborderedEnumerationTest, Length9Alphabet4) {
    int length = 9, alphabetSize = 4;
    std::vector<std::string> words, KMP, implicit_, explicit_, nielsen;
    std::vector<std::vector<bool>> indicators;
    nielsen_enumeration(length, alphabetSize, nielsen);
    enumerateLyndonWords(length, alphabetSize, words, true);
    KMP_enumeration(words, KMP);
    implicit_enumeration(words, implicit_, indicators);
    implicit_to_explicit(implicit_, indicators, explicit_);
    std::sort(KMP.begin(), KMP.end());
    std::sort(explicit_.begin(), explicit_.end());
    std::sort(nielsen.begin(), nielsen.end());
    EXPECT_EQ(KMP, explicit_);
    EXPECT_EQ(nielsen, explicit_);
}

TEST(UnborderedEnumerationTest, Length10Alphabet4) {
    int length = 10, alphabetSize = 4;
    std::vector<std::string> words, KMP, implicit_, explicit_, nielsen;
    std::vector<std::vector<bool>> indicators;
    nielsen_enumeration(length, alphabetSize, nielsen);
    enumerateLyndonWords(length, alphabetSize, words, true);
    KMP_enumeration(words, KMP);
    implicit_enumeration(words, implicit_, indicators);
    implicit_to_explicit(implicit_, indicators, explicit_);
    std::sort(KMP.begin(), KMP.end());
    std::sort(explicit_.begin(), explicit_.end());
    std::sort(nielsen.begin(), nielsen.end());
    EXPECT_EQ(KMP, explicit_);
    EXPECT_EQ(nielsen, explicit_);
}

TEST(UnborderedEnumerationTest, Length6Alphabet15) {
    int length = 6, alphabetSize = 15;
    std::vector<std::string> words, KMP, implicit_, explicit_, nielsen;
    std::vector<std::vector<bool>> indicators;
    nielsen_enumeration(length, alphabetSize, nielsen);
    enumerateLyndonWords(length, alphabetSize, words, true);
    KMP_enumeration(words, KMP);
    implicit_enumeration(words, implicit_, indicators);
    implicit_to_explicit(implicit_, indicators, explicit_);
    std::sort(KMP.begin(), KMP.end());
    std::sort(explicit_.begin(), explicit_.end());
    std::sort(nielsen.begin(), nielsen.end());
    EXPECT_EQ(KMP, explicit_);
    EXPECT_EQ(nielsen, explicit_);
}
