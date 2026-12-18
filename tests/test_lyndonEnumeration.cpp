#include "../src/enumeration.h"

#include <gtest/gtest.h>

TEST(LyndonEnumerationTest, Length1Alphabet1) {
    std::vector<std::string> result;
    enumerateLyndonWords(1, 1, result, false);
    std::vector<std::string> expected = {"a"};
    EXPECT_EQ(result, expected);
}

TEST(LyndonEnumerationTest, Length1Alphabet4) {
    std::vector<std::string> result;
    enumerateLyndonWords(1, 4, result, false);
    std::vector<std::string> expected = {"a", "b", "c", "d"};
    EXPECT_EQ(result, expected);
}

TEST(LyndonEnumerationTest, Length2Alphabet4) {
    std::vector<std::string> result;
    enumerateLyndonWords(2, 4, result, false);
    std::vector<std::string> expected = {"ab", "ac", "ad", "bc", "bd", "cd"};
    EXPECT_EQ(result, expected);
}

TEST(LyndonEnumerationTest, Length3Alphabet4) {
    std::vector<std::string> result;
    enumerateLyndonWords(3, 4, result, false);
    std::vector<std::string> expected = {"aab", "aac", "aad", "abb", "abc", "abd", "acb",
                                         "acc", "acd", "adb", "adc", "add", "bbc", "bbd",
                                         "bcc", "bcd", "bdc", "bdd", "ccd", "cdd"};
    EXPECT_EQ(result, expected);
}

TEST(LyndonEnumerationTest, Length4Alphabet4) {
    std::vector<std::string> result;
    enumerateLyndonWords(4, 4, result, false);
    std::vector<std::string> expected = {
        "aaab", "aaac", "aaad", "aabb", "aabc", "aabd", "aacb", "aacc", "aacd", "aadb",
        "aadc", "aadd", "abac", "abad", "abbb", "abbc", "abbd", "abcb", "abcc", "abcd",
        "abdb", "abdc", "abdd", "acad", "acbb", "acbc", "acbd", "accb", "accc", "accd",
        "acdb", "acdc", "acdd", "adbb", "adbc", "adbd", "adcb", "adcc", "adcd", "addb",
        "addc", "addd", "bbbc", "bbbd", "bbcc", "bbcd", "bbdc", "bbdd", "bcbd", "bccc",
        "bccd", "bcdc", "bcdd", "bdcc", "bdcd", "bddc", "bddd", "cccd", "ccdd", "cddd"};
    EXPECT_EQ(result, expected);
}

TEST(LyndonEnumerationTest, Length_leq_4Alphabet4) {
    std::vector<std::string> result;
    enumerateLyndonWords(4, 4, result, true);
    std::vector<std::string> expected = {
        "a",    "aaab", "aaac", "aaad", "aab",  "aabb", "aabc", "aabd", "aac",  "aacb",
        "aacc", "aacd", "aad",  "aadb", "aadc", "aadd", "ab",   "abac", "abad", "abb",
        "abbb", "abbc", "abbd", "abc",  "abcb", "abcc", "abcd", "abd",  "abdb", "abdc",
        "abdd", "ac",   "acad", "acb",  "acbb", "acbc", "acbd", "acc",  "accb", "accc",
        "accd", "acd",  "acdb", "acdc", "acdd", "ad",   "adb",  "adbb", "adbc", "adbd",
        "adc",  "adcb", "adcc", "adcd", "add",  "addb", "addc", "addd", "b",    "bbbc",
        "bbbd", "bbc",  "bbcc", "bbcd", "bbd",  "bbdc", "bbdd", "bc",   "bcbd", "bcc",
        "bccc", "bccd", "bcd",  "bcdc", "bcdd", "bd",   "bdc",  "bdcc", "bdcd", "bdd",
        "bddc", "bddd", "c",    "cccd", "ccd",  "ccdd", "cd",   "cdd",  "cddd", "d"};
    EXPECT_EQ(result, expected);
}