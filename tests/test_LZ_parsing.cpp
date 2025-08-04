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