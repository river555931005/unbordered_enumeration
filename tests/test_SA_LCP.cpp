#include <gtest/gtest.h>
#include "../src/string_utils/sa_construction.h"

TEST(SA_LCP_test, Case1) {
    std::string word = "a";
    std::vector<int> sa, lcp;
    sa_lcp_construction(word, sa, lcp);
    std::vector<int> sa_expected {0};
    EXPECT_EQ(sa, sa_expected);
    std::vector<int> lcp_expected {0};
    EXPECT_EQ(lcp, lcp_expected);
}

TEST(SA_LCP_test, Case2) {
    std::string word = "aa";
    std::vector<int> sa, lcp;
    sa_lcp_construction(word, sa, lcp);
    std::vector<int> sa_expected {1, 0};
    EXPECT_EQ(sa, sa_expected);
    std::vector<int> lcp_expected {0, 1};
    EXPECT_EQ(lcp, lcp_expected);
}

TEST(SA_LCP_test, Case3) {
    std::string word = "abbaac";
    std::vector<int> sa, lcp;
    sa_lcp_construction(word, sa, lcp);
    std::vector<int> sa_expected {3, 0, 4, 2, 1, 5};
    EXPECT_EQ(sa, sa_expected);
    std::vector<int> lcp_expected {0, 1, 1, 0, 1, 0};
    EXPECT_EQ(lcp, lcp_expected);
}

TEST(SA_LCP_test, Case4) {
    std::string word = "dcabds";
    std::vector<int> sa, lcp;
    sa_lcp_construction(word, sa, lcp);
    std::vector<int> sa_expected {2, 3, 1, 0, 4, 5};
    EXPECT_EQ(sa, sa_expected);
    std::vector<int> lcp_expected {0, 0, 0, 0, 1, 0};
    EXPECT_EQ(lcp, lcp_expected);
}

TEST(SA_LCP_test, Case5) {
    std::string word = "abcabcabc";
    std::vector<int> sa, lcp;
    sa_lcp_construction(word, sa, lcp);
    std::vector<int> sa_expected {6, 3, 0, 7, 4, 1, 8, 5, 2};
    EXPECT_EQ(sa, sa_expected);
    std::vector<int> lcp_expected {0, 3, 6, 0, 2, 5, 0, 1, 4};
    EXPECT_EQ(lcp, lcp_expected);
}