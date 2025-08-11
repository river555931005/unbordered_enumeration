#include <gtest/gtest.h>
#include "../src/string_utils/KMP_LP.h"
#include "../src/run_structure/repetition.h"

TEST(find_right_repetition_test, Case1) {
    std::string left = "ba", right = "aa", concate = left + right;
    std::vector<int> LP(right.size(), 0), LS(right.size(), 0);
    KMP_LP_pattern(LP, right);
    KMP_LS_text(LS, left, concate);
    std::vector<std::tuple<int, int, int>> results;
    std::vector<std::tuple<int, int, int>> expected = {
        {1, 3, 1}
    };
    find_right_repetition(left.size(), LS, LP, results);
    EXPECT_EQ(results, expected);
}

TEST(find_right_repetition_test, Case2) {
    std::string left = "baaa", right = "baa", concate = left + right;
    std::vector<int> LP(right.size(), 0), LS(right.size(), 0);
    KMP_LP_pattern(LP, right);
    KMP_LS_text(LS, left, concate);
    std::vector<std::tuple<int, int, int>> results;
    std::vector<std::tuple<int, int, int>> expected = {};
    find_right_repetition(left.size(), LS, LP, results);
    EXPECT_EQ(results, expected);
}

TEST(find_right_repetition_test, Case3) {
    std::string left = "baaabaa", right = "baaabaabaaabaabaa", concate = left + right;
    std::vector<int> LP(right.size(), 0), LS(right.size(), 0);
    KMP_LP_pattern(LP, right);
    KMP_LS_text(LS, left, concate);
    std::vector<std::tuple<int, int, int>> results;
    std::vector<std::tuple<int, int, int>> expected = {
        {2, 9, 3}, {5, 13, 4}, {0, 23, 7}
    };
    find_right_repetition(left.size(), LS, LP, results);
    EXPECT_EQ(results, expected);
}

TEST(find_right_repetition_test, Case4) {
    std::string left = "abcbcb", right = "bcb", concate = left + right;
    std::vector<int> LP(right.size(), 0), LS(right.size(), 0);
    KMP_LP_pattern(LP, right);
    KMP_LS_text(LS, left, concate);
    std::vector<std::tuple<int, int, int>> results;
    std::vector<std::tuple<int, int, int>> expected = {
        {5, 6, 1}, {3, 8, 3}
    };
    find_right_repetition(left.size(), LS, LP, results);
    EXPECT_EQ(results, expected);
}

TEST(find_right_repetition_test, Case5) {
    std::string left = "bcb", right = "bcbcba", concate = left + right;
    std::vector<int> LP(right.size(), 0), LS(right.size(), 0);
    KMP_LP_pattern(LP, right);
    KMP_LS_text(LS, left, concate);
    std::vector<std::tuple<int, int, int>> results;
    std::vector<std::tuple<int, int, int>> expected = {
        {2, 3, 1}, {0, 5, 3}
    };
    find_right_repetition(left.size(), LS, LP, results);
    EXPECT_EQ(results, expected);
}

TEST(find_left_repetition_test, Case1) {
    std::string left = "abcbcb", right = "bcb", concate = left + right;
    std::vector<int> LP(left.size(), 0), LS(left.size(), 0);
    KMP_LP_text(LP, right, concate);
    KMP_LS_pattern(LS, left);
    std::vector<std::tuple<int, int, int>> results;
    std::vector<std::tuple<int, int, int>> expected = {
        {3, 8, 3}, {5, 6, 1}
    };
    find_left_repetition(left.size(), LS, LP, results);
    EXPECT_EQ(results, expected);
}

TEST(find_left_repetition_test, Case2) {
    std::string left = "bcb", right = "abcbcb", concate = left + right;
    std::vector<int> LP(left.size(), 0), LS(left.size(), 0);
    KMP_LP_text(LP, right, concate);
    KMP_LS_pattern(LS, left);
    std::vector<std::tuple<int, int, int>> results;
    std::vector<std::tuple<int, int, int>> expected = {};
    find_left_repetition(left.size(), LS, LP, results);
    EXPECT_EQ(results, expected);
}

TEST(find_left_repetition_test, Case3) {
    std::string left = "baaabaa", right = "baaabaabaaabaabaa", concate = left + right;
    std::vector<int> LP(left.size(), 0), LS(left.size(), 0);
    KMP_LP_text(LP, right, concate);
    KMP_LS_pattern(LS, left);
    std::vector<std::tuple<int, int, int>> results;
    std::vector<std::tuple<int, int, int>> expected = {
        {0, 23, 7}, {2, 9, 3}
    };
    find_left_repetition(left.size(), LS, LP, results);
    EXPECT_EQ(results, expected);
}

TEST(find_left_repetition_test, Case4) {
    std::string left = "ba", right = "aa", concate = left + right;
    std::vector<int> LP(left.size(), 0), LS(left.size(), 0);
    KMP_LP_text(LP, right, concate);
    KMP_LS_pattern(LS, left);
    std::vector<std::tuple<int, int, int>> results;
    std::vector<std::tuple<int, int, int>> expected = {
        {1, 3, 1}
    };
    find_left_repetition(left.size(), LS, LP, results);
    EXPECT_EQ(results, expected);
}