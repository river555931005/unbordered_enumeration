#include "../src/string_utils/KMP_unbordered.h"

#include <gtest/gtest.h>

TEST(KMP_unbordered_test, Case1) {
    std::string word = "a";
    bool result = KMP_is_unbordered(word);
    bool expected = true;
    EXPECT_EQ(result, expected);
}

TEST(KMP_unbordered_test, Case2) {
    std::string word = "aa";
    bool result = KMP_is_unbordered(word);
    bool expected = false;
    EXPECT_EQ(result, expected);
}

TEST(KMP_unbordered_test, Case3) {
    std::string word = "ab";
    bool result = KMP_is_unbordered(word);
    bool expected = true;
    EXPECT_EQ(result, expected);
}

TEST(KMP_unbordered_test, Case4) {
    std::string word = "abcab";
    bool result = KMP_is_unbordered(word);
    bool expected = false;
    EXPECT_EQ(result, expected);
}

TEST(KMP_unbordered_test, Case5) {
    std::string word = "aaaab";
    bool result = KMP_is_unbordered(word);
    bool expected = true;
    EXPECT_EQ(result, expected);
}