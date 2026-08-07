#include <gtest/gtest.h>
#include <algorithm>
#include <vector>
#include "../src/enumeration.h"
#include <chrono>
#include <iostream>
#include <random>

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

void implicit_to_explicit(
    const std::vector<std::string> &implicit_,
    const std::vector<std::vector<bool>> &indicators,
    std::vector<std::string> &explicit_
) {
    if (implicit_.size() != indicators.size()) {
        throw std::runtime_error(
            "implicit_.size(): " + std::to_string(implicit_.size()) +
            " != indicators.size(): " + std::to_string(indicators.size())
        );
    }
    for (int i = 0; i < implicit_.size(); i++) {
        const std::string s = implicit_[i];
        int n = s.size();
        for (int j = 0; j < n; j++) {
            if (indicators[i][j]) {
                explicit_.push_back(s.substr(j, n-j) + s.substr(0, j));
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
    std::vector<std::string> expected = { "aab", "baa" };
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
    std::vector<std::string> expected = { "aabaabb", "bbaabaa" };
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
    std::vector<std::string> expected = { "abacbabdb", "abdbabacb", "acbabdbab", "babacbabd", "babdbabac", "bdbabacba", "cbabdbaba", "dbabacbab" };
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
            find_unbordered_rotation_indicators(
                doubled,
                length,
                RepetitionAlgorithm::LzFactorization,
                lz
            );
            EXPECT_EQ(expected, lz) << "LZ mismatch for " << word;

            std::vector<bool> main_lorentz;
            find_unbordered_rotation_indicators(
                doubled,
                length,
                RepetitionAlgorithm::MainLorentz,
                main_lorentz
            );
            EXPECT_EQ(expected, main_lorentz) << "Main-Lorentz mismatch for " << word;

            std::vector<bool> lyndon;
            find_unbordered_rotation_indicators(
                doubled,
                length,
                RepetitionAlgorithm::LyndonTree,
                lyndon
            );
            EXPECT_EQ(expected, lyndon) << "Lyndon mismatch for " << word;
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
                 RepetitionAlgorithm::MainLorentz,
                 RepetitionAlgorithm::LyndonTree,
             }) {
            std::vector<bool> actual;
            find_unbordered_rotation_indicators(
                doubled,
                static_cast<int>(word.size()),
                algorithm,
                actual
            );
            EXPECT_EQ(expected, actual) << "Mismatch for " << word;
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
