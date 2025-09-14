#include <gtest/gtest.h>
#include "../src/string_utils/KMP_LP.h"

TEST(KMP_LP_pattern, Case1) {
    std::string pattern = "baa";
    std::vector<int> LP;
    LP.resize(pattern.size());
    KMP_LP_pattern(LP, pattern);
    std::vector<int> expected{3, 0, 0};
    EXPECT_EQ(LP, expected);
}

TEST(KMP_LP_pattern, Case2) {
    std::string pattern = "aaa";
    std::vector<int> LP;
    LP.resize(pattern.size());
    KMP_LP_pattern(LP, pattern);
    std::vector<int> expected{3, 2, 1};
    EXPECT_EQ(LP, expected);
}

TEST(KMP_LP_pattern, Case3) {
    std::string pattern = "baaabaabaaabaabaa";
    std::vector<int> LP;
    LP.resize(pattern.size());
    KMP_LP_pattern(LP, pattern);
    std::vector<int> expected{17, 0, 0, 0, 3, 0, 0, 10, 0, 0, 0, 3, 0, 0, 3, 0, 0};
    EXPECT_EQ(LP, expected);
}

TEST(KMP_LP_text, Case1) {
    std::string left = "b", right = "aa", concate = left + right;
    std::vector<int> LP;
    LP.resize(left.size());
    KMP_LP_text(LP, right, concate);
    std::vector<int> expected{0};
    EXPECT_EQ(LP, expected);
}

TEST(KMP_LP_text, Case2) {
    std::string left = "aa", right = "aa", concate = left + right;
    std::vector<int> LP;
    LP.resize(left.size());
    KMP_LP_text(LP, right, concate);
    std::vector<int> expected{2, 2};
    EXPECT_EQ(LP, expected);
}

TEST(KMP_LP_text, Case3) {
    std::string left = "baaa", right = "baa", concate = left + right;
    std::vector<int> LP;
    LP.resize(left.size());
    KMP_LP_text(LP, right, concate);
    std::vector<int> expected{3, 0, 0, 0};
    EXPECT_EQ(LP, expected);
}

TEST(KMP_LP_text, Case4) {    
    std::string left = "aba", right = "ba", concate = left + right;
    std::vector<int> LP;
    LP.resize(left.size());
    KMP_LP_text(LP, right, concate);
    std::vector<int> expected{0, 2, 0};
    EXPECT_EQ(LP, expected);
}

TEST(KMP_LP_text, Case5) {    
    std::string left = "baaabaa", right = "baaabaabaaabaabaa", concate = left + right;
    std::vector<int> LP;
    LP.resize(left.size());
    KMP_LP_text(LP, right, concate);
    std::vector<int> expected{17, 0, 0, 0, 3, 0, 0};
    EXPECT_EQ(LP, expected);
}

TEST(KMP_LP_text, Case6) {    
    std::string left = "abacbabdbab", right = "acbabdb", concate = left + right;
    std::vector<int> LP;
    LP.resize(left.size());
    KMP_LP_text(LP, right, concate);
    std::vector<int> expected{1, 0, 7, 0, 0, 1, 0, 0, 0, 1, 0 };
    EXPECT_EQ(LP, expected);
}

TEST(KMP_LS_text, Case1) {
    std::string left = "b", right = "aa", concate = left + right;
    std::vector<int> LS;
    LS.resize(right.size());
    KMP_LS_text(LS, left, concate);
    std::vector<int> expected{0, 0};
    EXPECT_EQ(LS, expected);
}

TEST(KMP_LS_text, Case2) {
    std::string left = "aa", right = "aa", concate = left + right;
    std::vector<int> LS;
    LS.resize(right.size());
    KMP_LS_text(LS, left, concate);
    std::vector<int> expected{2, 2};
    EXPECT_EQ(LS, expected);
}

TEST(KMP_LS_text, Case3) {
    std::string left = "baaa", right = "baa", concate = left + right;
    std::vector<int> LS;
    LS.resize(right.size());
    KMP_LS_text(LS, left, concate);
    std::vector<int> expected{0, 1, 2};
    EXPECT_EQ(LS, expected);
}

TEST(KMP_LS_text, Case4) {
    std::string left = "baa", right = "baa", concate = left + right;
    std::vector<int> LS;
    LS.resize(right.size());
    KMP_LS_text(LS, left, concate);
    std::vector<int> expected{0, 1, 3};
    EXPECT_EQ(LS, expected);
}

TEST(KMP_LS_text, Case5) {
    std::string left = "aba", right = "ba", concate = left + right;
    std::vector<int> LS;
    LS.resize(right.size());
    KMP_LS_text(LS, left, concate);
    std::vector<int> expected{0, 3};
    EXPECT_EQ(LS, expected);
}

TEST(KMP_LS_text, Case6) {
    std::string left = "baaabaa", right = "baaabaabaaabaabaa", concate = left + right;
    std::vector<int> LS;
    LS.resize(right.size());
    KMP_LS_text(LS, left, concate);
    std::vector<int> expected{0, 1, 5, 2, 0, 1, 7, 0, 1, 5, 2, 0, 1, 7, 0, 1, 5};
    EXPECT_EQ(LS, expected);
}

TEST(KMP_LS_pattern, Case1) {
    std::string pattern = "baa";
    std::vector<int> LS;
    LS.resize(pattern.size());
    KMP_LS_pattern(LS, pattern);
    std::vector<int> expected{0, 1, 3};
    EXPECT_EQ(LS, expected);
}

TEST(KMP_LS_pattern, Case2) {
    std::string pattern = "baaabaabaaabaabaa";
    std::vector<int> LS;
    LS.resize(pattern.size());
    KMP_LS_pattern(LS, pattern);
    std::vector<int> expected{0, 1, 3, 2, 0, 1, 5, 0, 1, 10, 2, 0, 1, 5, 0, 1, 17};
    EXPECT_EQ(LS, expected);
}

TEST(KMP_LS_pattern, Case3) {
    std::string pattern = "baaabaa";
    std::vector<int> LS;
    LS.resize(pattern.size());
    KMP_LS_pattern(LS, pattern);
    std::vector<int> expected{0, 1, 3, 2, 0, 1, 7};
    EXPECT_EQ(LS, expected);
}