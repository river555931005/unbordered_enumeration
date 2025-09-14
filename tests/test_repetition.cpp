#include <gtest/gtest.h>
#include <algorithm>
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