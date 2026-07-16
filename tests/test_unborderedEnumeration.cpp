#include <gtest/gtest.h>
#include <algorithm>
#include <vector>
#include "../src/enumeration.h"
#include <chrono>
#include <iostream>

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

TEST(PackedUnborderedTest, BinaryThroughLength18MatchesKMP) {
    std::vector<std::string> words;
    std::vector<uint64_t> indicators;
    enumerateLyndonWords(18, 2, words, true);
    implicit_enumeration_packed(words, indicators);

    ASSERT_EQ(words.size(), indicators.size());
    for (size_t i = 0; i < words.size(); ++i) {
        const std::string &word = words[i];
        for (size_t rotation = 0; rotation < word.size(); ++rotation) {
            const std::string shifted = word.substr(rotation)
                                      + word.substr(0, rotation);
            EXPECT_EQ(KMP_is_unbordered(shifted),
                      static_cast<bool>((indicators[i] >> rotation) & 1U));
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
