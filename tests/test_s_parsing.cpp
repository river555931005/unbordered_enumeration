#include <gtest/gtest.h>
#include "../src/string_utils/suffix_tree.h"

TEST(s_parsing, Case1) {
    std::string word = "a";
    std::vector<int> s_vector, i_vector;
    ST_parsing(word, s_vector, i_vector);
    std::vector<int> s_expected {-1, 0};
    EXPECT_EQ(s_vector, s_expected);
    std::vector<int> i_expected {-1, -1};
    EXPECT_EQ(i_vector, i_expected);
}

TEST(s_parsing, Case2) {
    std::string word = "aaaa";
    std::vector<int> s_vector, i_vector;
    ST_parsing(word, s_vector, i_vector);
    std::vector<int> s_expected {-1, 0, 3};
    EXPECT_EQ(s_vector, s_expected);
    std::vector<int> i_expected {-1, -1, 0};
    EXPECT_EQ(i_vector, i_expected);
}

TEST(s_parsing, Case3) {
    std::string word = "abaababa";
    std::vector<int> s_vector, i_vector;
    ST_parsing(word, s_vector, i_vector);
    std::vector<int> s_expected {-1, 0, 1, 2, 5, 7};
    EXPECT_EQ(s_vector, s_expected);
    std::vector<int> i_expected {-1, -1, -1, 0, 0, 1};
    EXPECT_EQ(i_vector, i_expected);
}

TEST(s_parsing, Case4) {
    std::string word = "abcbcbbcbaba";
    std::vector<int> s_vector, i_vector;
    ST_parsing(word, s_vector, i_vector);
    std::vector<int> s_expected {-1, 0, 1, 2, 5, 8, 10, 11};
    EXPECT_EQ(s_vector, s_expected);
    std::vector<int> i_expected {-1, -1, -1, -1, 1, 1, 0, 0};
    EXPECT_EQ(i_vector, i_expected);
}

TEST(s_parsing, Case5) {
    std::string word = "abcdbabdcadbcbdbabcabcb";
    std::vector<int> s_vector, i_vector;
    ST_parsing(word, s_vector, i_vector);
    std::vector<int> s_expected {-1, 0, 1, 2, 3, 4, 6, 7, 8, 9, 11, 12, 14, 17, 19, 22};
    EXPECT_EQ(s_vector, s_expected);
    std::vector<int> i_expected {-1, -1, -1, -1, -1, 1, 0, 3, 2, 0, 3, 2, 6, 4, 8, 11};
    EXPECT_EQ(i_vector, i_expected);
}

TEST(s_parsing, Case6) {
    std::string word = "1011010110110";
    std::vector<int> s_vector, i_vector;
    ST_parsing(word, s_vector, i_vector);
    std::vector<int> s_expected {-1, 0, 1, 2, 5, 10, 12};
    EXPECT_EQ(s_vector, s_expected);
    std::vector<int> i_expected {-1, -1, -1, 0, 0, 1, 0};
    EXPECT_EQ(i_vector, i_expected);
}

TEST(s_parsing, Case7) {
    std::string word = "aaba";
    std::vector<int> s_vector, i_vector;
    ST_parsing(word, s_vector, i_vector);
    std::vector<int> s_expected {-1, 0, 1, 2, 3};
    EXPECT_EQ(s_vector, s_expected);
    std::vector<int> i_expected {-1, -1, 0, -1, 0};
    EXPECT_EQ(i_vector, i_expected);
}

TEST(s_parsing, Case8) {
    std::string word = "aabaabaab$";
    std::vector<int> s_vector, i_vector;
    ST_parsing(word, s_vector, i_vector);
    std::vector<int> s_expected {-1, 0, 1, 2, 8, 9};
    EXPECT_EQ(s_vector, s_expected);
    std::vector<int> i_expected {-1, -1, 0, -1, 0, -1};
    EXPECT_EQ(i_vector, i_expected);
}