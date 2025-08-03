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