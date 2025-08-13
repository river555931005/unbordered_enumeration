#include <gtest/gtest.h>
#include "../src/lyndon/enumeration.h"

TEST(LyndonEnumerationTest, Length1Alphabet1) {
    std::vector<std::string> result;
    enumerateLyndonWords(1, 1, result);
    std::vector<std::string> expected = {"a"};
    EXPECT_EQ(result, expected);
}

TEST(LyndonEnumerationTest, Length1Alphabet4) {
    std::vector<std::string> result;
    enumerateLyndonWords(1, 4, result);
    std::vector<std::string> expected = {"a", "b", "c", "d"};
    EXPECT_EQ(result, expected);
}

TEST(LyndonEnumerationTest, Length2Alphabet4) {
    std::vector<std::string> result;
    enumerateLyndonWords(2, 4, result);
    std::vector<std::string> expected = {"ab", "ac", "ad", "bc", "bd", "cd"};
    EXPECT_EQ(result, expected);
}

TEST(LyndonEnumerationTest, Length3Alphabet4) {
    std::vector<std::string> result;
    enumerateLyndonWords(3, 4, result);
    std::vector<std::string> expected = {
        "aab", "aac", "aad", "abb", "abc", "abd", "acb", "acc", "acd", "adb",
        "adc", "add", "bbc", "bbd", "bcc", "bcd", "bdc", "bdd", "ccd", "cdd"};
    EXPECT_EQ(result, expected);
}

TEST(LyndonEnumerationTest, Length4Alphabet4) {
    std::vector<std::string> result;
    enumerateLyndonWords(4, 4, result);
    std::vector<std::string> expected = {
        "aaab", "aaac", "aaad", "aabb", "aabc", "aabd", "aacb", "aacc", "aacd",
        "aadb", "aadc", "aadd", "abac", "abad", "abbb", "abbc", "abbd", "abcb",
        "abcc", "abcd", "abdb", "abdc", "abdd", "acad", "acbb", "acbc", "acbd",
        "accb", "accc", "accd", "acdb", "acdc", "acdd", "adbb", "adbc", "adbd",
        "adcb", "adcc", "adcd", "addb", "addc", "addd", "bbbc", "bbbd", "bbcc",
        "bbcd", "bbdc", "bbdd", "bcbd", "bccc", "bccd", "bcdc", "bcdd", "bdcc",
        "bdcd", "bddc", "bddd", "cccd", "ccdd", "cddd"};
    EXPECT_EQ(result, expected);
}