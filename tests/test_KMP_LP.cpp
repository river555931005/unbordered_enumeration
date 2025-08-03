#include <gtest/gtest.h>
#include "../src/string_utils/KMP_LP.h"

TEST(KMP_LP_test, Case1) {
    std::string word = "baa";
    std::vector<int> LP;
    KMP_LP(LP, word);
    std::vector<int> expected{-1, 0, 0};
    EXPECT_EQ(LP, expected);
}

TEST(KMP_LP_test, Case2) {
    std::string word = "aaa";
    std::vector<int> LP;
    KMP_LP(LP, word);
    std::vector<int> expected{-1, 2, 1};
    EXPECT_EQ(LP, expected);
}

TEST(KMP_LP_test, Case3) {
    std::string word = "baaabaabaaabaabaa";
    std::vector<int> LP;
    KMP_LP(LP, word);
    std::vector<int> expected{-1, 0, 0, 0, 3, 0, 0, 10, 0, 0, 0, 3, 0, 0, 3, 0, 0};
    EXPECT_EQ(LP, expected);
}

TEST(KMP_LS_test, Case1) {
    std::string left = "b", right = "aa";
    std::vector<int> LS;
    KMP_LS(LS, left, right);
    std::vector<int> expected{0, 0};
    EXPECT_EQ(LS, expected);
}

TEST(KMP_LS_test, Case2) {
    std::string left = "aa", right = "aa";
    std::vector<int> LS;
    KMP_LS(LS, left, right);
    std::vector<int> expected{2, 2};
    EXPECT_EQ(LS, expected);
}

TEST(KMP_LS_test, Case3) {
    std::string left = "baaa", right = "baa";
    std::vector<int> LS;
    KMP_LS(LS, left, right);
    std::vector<int> expected{0, 1, 2};
    EXPECT_EQ(LS, expected);
}

TEST(KMP_LS_test, Case4) {
    std::string left = "baa", right = "baa";
    std::vector<int> LS;
    KMP_LS(LS, left, right);
    std::vector<int> expected{0, 1, 3};
    EXPECT_EQ(LS, expected);
}