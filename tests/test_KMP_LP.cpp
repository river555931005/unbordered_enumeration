#include <gtest/gtest.h>
#include "../src/string_utils/KMP_LP.h"

TEST(KMP_LP_test, Case1) {
    std::string left = "baa", right = "", concate = left + right;
    std::vector<int> LP;
    LP.resize(left.size());
    KMP_LP(LP, left, concate);
    std::vector<int> expected{3, 0, 0};
    EXPECT_EQ(LP, expected);
}

TEST(KMP_LP_test, Case2) {
    std::string left = "aaa", right = "", concate = left + right;
    std::vector<int> LP;
    LP.resize(left.size());
    KMP_LP(LP, left, concate);
    std::vector<int> expected{3, 2, 1};
    EXPECT_EQ(LP, expected);
}

TEST(KMP_LP_test, Case3) {
    std::string left = "baaabaabaaabaabaa", right = "", concate = left + right;
    std::vector<int> LP;
    LP.resize(left.size());
    KMP_LP(LP, left, concate);
    std::vector<int> expected{17, 0, 0, 0, 3, 0, 0, 10, 0, 0, 0, 3, 0, 0, 3, 0, 0};
    EXPECT_EQ(LP, expected);
}

TEST(KMP_LP_test, Case4) {
    std::string left = "b", right = "aa", concate = left + right;
    std::vector<int> LP;
    LP.resize(left.size());
    KMP_LP(LP, right, concate);
    std::vector<int> expected{0};
    EXPECT_EQ(LP, expected);
}

TEST(KMP_LP_test, Case5) {
    std::string left = "aa", right = "aa", concate = left + right;
    std::vector<int> LP;
    LP.resize(left.size());
    KMP_LP(LP, right, concate);
    std::vector<int> expected{2, 2};
    EXPECT_EQ(LP, expected);
}

TEST(KMP_LP_test, Case6) {
    std::string left = "baaa", right = "baa", concate = left + right;
    std::vector<int> LP;
    LP.resize(left.size());
    KMP_LP(LP, right, concate);
    std::vector<int> expected{3, 0, 0, 0};
    EXPECT_EQ(LP, expected);
}

TEST(KMP_LP_test, Case7) {
    std::string left = "aba", right = "ba", concate = left + right;
    std::vector<int> LP;
    LP.resize(left.size());
    KMP_LP(LP, right, concate);
    std::vector<int> expected{0, 2, 0};
    EXPECT_EQ(LP, expected);
}

TEST(KMP_LS_test, Case1) {
    std::string left = "b", right = "aa", concate = left + right;
    std::vector<int> LS;
    LS.resize(right.size());
    KMP_LS(LS, left, concate);
    std::vector<int> expected{0, 0};
    EXPECT_EQ(LS, expected);
}

TEST(KMP_LS_test, Case2) {
    std::string left = "aa", right = "aa", concate = left + right;
    std::vector<int> LS;
    LS.resize(right.size());
    KMP_LS(LS, left, concate);
    std::vector<int> expected{2, 2};
    EXPECT_EQ(LS, expected);
}

TEST(KMP_LS_test, Case3) {
    std::string left = "baaa", right = "baa", concate = left + right;
    std::vector<int> LS;
    LS.resize(right.size());
    KMP_LS(LS, left, concate);
    std::vector<int> expected{0, 1, 2};
    EXPECT_EQ(LS, expected);
}

TEST(KMP_LS_test, Case4) {
    std::string left = "baa", right = "baa", concate = left + right;
    std::vector<int> LS;
    LS.resize(right.size());
    KMP_LS(LS, left, concate);
    std::vector<int> expected{0, 1, 3};
    EXPECT_EQ(LS, expected);
}

TEST(KMP_LS_test, Case5) {
    std::string left = "aba", right = "ba", concate = left + right;
    std::vector<int> LS;
    LS.resize(right.size());
    KMP_LS(LS, left, concate);
    std::vector<int> expected{0, 3};
    EXPECT_EQ(LS, expected);
}

TEST(KMP_LS_test, Case6) {
    std::string left = "baa", right = "", concate = left + right;
    std::vector<int> LS;
    LS.resize(left.size());
    KMP_LS(LS, left, concate);
    std::vector<int> expected{0, 1, 3};
    EXPECT_EQ(LS, expected);
}

TEST(KMP_LS_test, Case7) {
    std::string left = "baaabaabaaabaabaa", right = "", concate = left + right;
    std::vector<int> LS;
    LS.resize(left.size());
    KMP_LS(LS, left, concate);
    std::vector<int> expected{0, 1, 3, 2, 0, 1, 5, 0, 1, 10, 2, 0, 1, 5, 0, 1, 17};
    EXPECT_EQ(LS, expected);
}