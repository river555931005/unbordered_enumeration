#include <gtest/gtest.h>
#include "../src/string_utils/suffix_tree.h"

TEST(LZ_parsing, Case1) {
    std::string word = "a";
    std::vector<int> LZ_vector;
    ST_parsing(word, LZ_vector);
    std::vector<int> expected {-1, 0};
    EXPECT_EQ(LZ_vector, expected);
}

TEST(LZ_parsing, Case2) {
    std::string word = "aaaa";
    std::vector<int> LZ_vector;
    ST_parsing(word, LZ_vector);
    std::vector<int> expected {-1, 0, 3};
    EXPECT_EQ(LZ_vector, expected);
}

TEST(LZ_parsing, Case3) {
    std::string word = "abaababa";
    std::vector<int> LZ_vector;
    ST_parsing(word, LZ_vector);
    std::vector<int> expected {-1, 0, 1, 2, 5, 7};
    EXPECT_EQ(LZ_vector, expected);
}

TEST(LZ_parsing, Case4) {
    std::string word = "abcbcbbcbaba";
    std::vector<int> LZ_vector;
    ST_parsing(word, LZ_vector);
    std::vector<int> expected {-1, 0, 1, 2, 5, 8, 10, 11};
    EXPECT_EQ(LZ_vector, expected);
}

TEST(LZ_parsing, Case5) {
    std::string word = "abcdbabdcadbcbdbabcabcb";
    std::vector<int> LZ_vector;
    ST_parsing(word, LZ_vector);
    std::vector<int> expected {-1, 0, 1, 2, 3, 4, 6, 7, 8, 9, 11, 12, 14, 17, 19, 22};
    EXPECT_EQ(LZ_vector, expected);
}

TEST(LZ_parsing, Case6) {
    std::string word = "1011010110110";
    std::vector<int> LZ_vector;
    ST_parsing(word, LZ_vector);
    std::vector<int> expected {-1, 0, 1, 2, 5, 10, 12};
    EXPECT_EQ(LZ_vector, expected);
}