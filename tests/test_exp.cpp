#include <gtest/gtest.h>
#include <algorithm>
#include "../src/exp.h"

TEST(SingleUnborderedTest, Case1) {
    std::string word = "aab";
    std::vector<std::string> results;
    improved_method_single_word(word, results);
    std::vector<std::string> expected = { "aab", "baa" };
    std::sort(expected.begin(), expected.end());
    std::sort(results.begin(), results.end());
    EXPECT_EQ(expected, results);
}

TEST(UnborderedEnumerationTest, Length2Alphabet4) {
    std::vector<std::string> words, naive, improved;
    enumerateLyndonWords(2, 4, words);
    naive_method(words, naive);
    improved_method(words, improved);
    std::sort(naive.begin(), naive.end());
    std::sort(improved.begin(), improved.end());
    EXPECT_EQ(naive, improved);
}

TEST(BorderedEnumerationTest, Length3Alphabet4) {
    std::vector<std::string> words, naive, improved;
    enumerateLyndonWords(3, 4, words);
    naive_method(words, naive);
    improved_method(words, improved);
    std::sort(naive.begin(), naive.end());
    std::sort(improved.begin(), improved.end());
    EXPECT_EQ(naive, improved);
}

TEST(BorderedEnumerationTest, Length4Alphabet4) {
    std::vector<std::string> words, naive, improved;
    enumerateLyndonWords(4, 4, words);
    naive_method(words, naive);
    improved_method(words, improved);
    std::sort(naive.begin(), naive.end());
    std::sort(improved.begin(), improved.end());
    EXPECT_EQ(naive, improved);
}