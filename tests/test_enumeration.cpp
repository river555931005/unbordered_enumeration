#include <gtest/gtest.h>
#include "../src/lyndon/enumeration.h"

TEST(LyndonEnumerationTest, Length1Alphabet2) {
    std::vector<std::string> result;
    enumerateLyndonWords(1, 2, result);
    std::vector<std::string> expected = {"a", "b"};
    EXPECT_EQ(result, expected);
}

TEST(LyndonEnumerationTest, Length2Alphabet2) {
    std::vector<std::string> result;
    enumerateLyndonWords(2, 2, result);
    std::vector<std::string> expected = {"ab"};
    EXPECT_EQ(result, expected);
}

TEST(LyndonEnumerationTest, Length3Alphabet2) {
    std::vector<std::string> result;
    enumerateLyndonWords(3, 2, result);
    std::vector<std::string> expected = {"aab", "abb"};
    EXPECT_EQ(result, expected);
}