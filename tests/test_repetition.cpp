#include <gtest/gtest.h>
#include <algorithm>
#include <cstdint>
#include "../src/string_utils/KMP_LP.h"
#include "../src/run_structure/repetition.h"

TEST(find_right_repetition_test, Case1) {
    std::string left = "ba", right = "aa";
    std::vector<std::tuple<int, int, int>> results;
    std::vector<std::tuple<int, int, int>> expected = {
        {1, 3, 1}
    };
    find_right_repetition(left.size(), left, right, results);
    EXPECT_EQ(results, expected);
}

TEST(find_right_repetition_test, Case2) {
    std::string left = "baaa", right = "baa";
    std::vector<std::tuple<int, int, int>> results;
    std::vector<std::tuple<int, int, int>> expected = {};
    find_right_repetition(left.size(), left, right, results);
    EXPECT_EQ(results, expected);
}

TEST(find_right_repetition_test, Case3) {
    std::string left = "baaabaa", right = "baaabaabaaabaabaa";
    std::vector<std::tuple<int, int, int>> results;
    std::vector<std::tuple<int, int, int>> expected = {
        {2, 9, 3}, {5, 13, 4}, {0, 23, 7}
    };
    find_right_repetition(left.size(), left, right, results);
    EXPECT_EQ(results, expected);
}

TEST(find_right_repetition_test, Case4) {
    std::string left = "abcbcb", right = "bcb";
    std::vector<std::tuple<int, int, int>> results;
    std::vector<std::tuple<int, int, int>> expected = {
        {5, 6, 1}, {3, 8, 3}
    };
    find_right_repetition(left.size(), left, right, results);
    EXPECT_EQ(results, expected);
}

TEST(find_right_repetition_test, Case5) {
    std::string left = "bcb", right = "bcbcba";
    std::vector<std::tuple<int, int, int>> results;
    std::vector<std::tuple<int, int, int>> expected = {
        {2, 3, 1}, {3, 7, 2}, {0, 5, 3}
    };
    find_right_repetition(left.size(), left, right, results);
    EXPECT_EQ(results, expected);
}

TEST(find_right_repetition_test, Case6) {
    std::string left = "abacbabdbab", right = "acbabdb";
    std::vector<std::tuple<int, int, int>> results;
    std::vector<std::tuple<int, int, int>> expected = {
        
    };
    find_right_repetition(left.size(), left, right, results);
    EXPECT_EQ(results, expected);
}

TEST(find_left_repetition_test, Case1) {
    std::string left = "abcbcb", right = "bcb";
    std::vector<std::tuple<int, int, int>> results;
    std::vector<std::tuple<int, int, int>> expected = {
        {3, 8, 3}, {1, 5, 2}, {5, 6, 1}
    };
    find_left_repetition(left.size(), left, right, results);
    EXPECT_EQ(results, expected);
}

TEST(find_left_repetition_test, Case2) {
    std::string left = "bcb", right = "abcbcb";
    std::vector<std::tuple<int, int, int>> results;
    std::vector<std::tuple<int, int, int>> expected = {};
    find_left_repetition(left.size(), left, right, results);
    EXPECT_EQ(results, expected);
}

TEST(find_left_repetition_test, Case3) {
    std::string left = "baaabaa", right = "baaabaabaaabaabaa";
    std::vector<std::tuple<int, int, int>> results;
    std::vector<std::tuple<int, int, int>> expected = {
        {0, 23, 7}, {2, 9, 3}, {5, 6, 1}
    };
    find_left_repetition(left.size(), left, right, results);
    EXPECT_EQ(results, expected);
}

TEST(find_left_repetition_test, Case4) {
    std::string left = "ba", right = "aa";
    std::vector<std::tuple<int, int, int>> results;
    std::vector<std::tuple<int, int, int>> expected = {
        {1, 3, 1}
    };
    find_left_repetition(left.size(), left, right, results);
    EXPECT_EQ(results, expected);
}

TEST(find_left_repetition_test, Case5) {
    std::string left = "abacbabdbab", right = "acbabdb";
    std::vector<std::tuple<int, int, int>> results;
    std::vector<std::tuple<int, int, int>> expected = {
        {0, 17, 9}, {8, 11, 2}
    };
    find_left_repetition(left.size(), left, right, results);
    EXPECT_EQ(results, expected);
}

TEST(find_all_repetition_test, Case1) {
    std::string text = "baaabaabaaabaabaaabaabaab";
    std::vector<std::tuple<int, int, int>> results;
    std::vector<std::tuple<int, int, int>> expected = {
        {0, 23, 7}, {1, 3, 1}, {2, 9, 3}, {5, 6, 1}, {5, 13, 4},
        {8, 10, 1}, {9, 16, 3}, {12, 13, 1}, {12, 20, 4}, {15, 17, 1},
        {16, 23, 3}, {16, 24, 3}, {19, 20, 1}, {22, 23, 1} // {16, 23, 3} this one should be removed?
    };
    find_all_repetition(text, results);

    std::sort(results.begin(), results.end());
    auto last = std::unique(results.begin(), results.end());
    results.erase(last, results.end());

    EXPECT_EQ(results, expected);
}

TEST(find_all_repetition_test, Case2) {
    std::string text = "aabaabaab$";
    std::vector<std::tuple<int, int, int>> results;
    std::vector<std::tuple<int, int, int>> expected = {
        {0, 1, 1}, {0, 8, 3}, {3, 4, 1}, {6, 7, 1}
    };
    find_all_repetition(text, results);

    std::sort(results.begin(), results.end());
    auto last = std::unique(results.begin(), results.end());
    results.erase(last, results.end());

    EXPECT_EQ(results, expected);
}

TEST(find_all_repetition_test, Case3) {
    std::string text = "abacbabdbabacbabdb$";
    std::vector<std::tuple<int, int, int>> results;
    std::vector<std::tuple<int, int, int>> expected = {
        {0, 17, 9}, {8, 11, 2}
    };
    find_all_repetition(text, results);

    std::sort(results.begin(), results.end());
    auto last = std::unique(results.begin(), results.end());
    results.erase(last, results.end());

    EXPECT_EQ(results, expected);
}

namespace {

void expect_square_centers_match_runs(const std::string &word) {
    const std::string text = word + word + '$';
    const int max_period = static_cast<int>(word.size() / 2);

    std::vector<std::tuple<int, int, int>> runs;
    find_all_repetition(text, runs);

    std::vector<bool> expected(text.size(), false);
    for (const auto &run : runs) {
        const int start = std::get<0>(run);
        const int end = std::get<1>(run);
        const int period = std::get<2>(run);
        if (period > max_period) {
            continue;
        }
        for (int center = start + period; center <= end - period + 1; ++center) {
            expected[center] = true;
        }
    }

    std::vector<bool> actual;
    find_square_centers(text, max_period, actual);
    EXPECT_EQ(actual, expected) << "word=" << word;
}

} // namespace

TEST(find_square_centers_test, ExhaustiveBinaryThroughLength10) {
    for (int length = 1; length <= 10; ++length) {
        const std::uint32_t count = std::uint32_t{1} << length;
        for (std::uint32_t bits = 0; bits < count; ++bits) {
            std::string word(length, 'a');
            for (int i = 0; i < length; ++i) {
                if ((bits >> i) & 1U) {
                    word[i] = 'b';
                }
            }
            expect_square_centers_match_runs(word);
        }
    }
}

TEST(find_square_centers_test, RepetitionRichWords) {
    const std::vector<std::string> words = {
        std::string(256, 'a'),
        std::string(64, 'a') + std::string(64, 'b')
            + std::string(64, 'a') + std::string(64, 'b'),
        "abababababababababababababababab",
        "abcabcabcabcabcabcabcabcabcabc",
        "baaabaabaaabaabaaabaabaab"
    };
    for (const auto &word : words) {
        expect_square_centers_match_runs(word);
    }
}
