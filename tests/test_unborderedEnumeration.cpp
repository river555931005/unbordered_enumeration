#include <gtest/gtest.h>
#include <algorithm>
#include "../src/enumeration.h"
#include <chrono>
#include <iostream>
// #include <set>

// // 紀錄開始時間
// std::chrono::high_resolution_clock::time_point startTimer() {
//     return std::chrono::high_resolution_clock::now();
// }

// // 計算經過時間（毫秒）
// long long stopTimer(std::chrono::high_resolution_clock::time_point start) {
//     auto end = std::chrono::high_resolution_clock::now();
//     auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
//     return duration.count();
// }

// TEST(BorderedEnumerationTest, TimeTest) {
//     int alphabet_size_max = 4, len_max = 12;
//     for (int alphabet_size = 4; alphabet_size <= alphabet_size_max; alphabet_size++) {
//         for (int len = 3; len <= len_max; len++) {
//             std::vector<std::string> words, naive, improved;
//             enumerateLyndonWords(len, alphabet_size, words);
//             auto t1 = startTimer();
//             naive_method(words, naive);
//             long long naive_time = stopTimer(t1);
//             auto t2 = startTimer();
//             improved_method(words, improved);
//             long long improve_time = stopTimer(t2);
//             std::cout << "L" << len << "A" << alphabet_size;
//             std::cout << "[naive, improve](ms): " << naive_time << ", " << improve_time << "\n";
//             std::sort(naive.begin(), naive.end());
//             std::sort(improved.begin(), improved.end());
//             EXPECT_EQ(naive, improved);
//         }
//     }
// }

TEST(SingleUnborderedTest, Case1) {
    std::string word = "aab";
    std::vector<std::string> results;
    improved_method_single_word(word, results);
    std::vector<std::string> expected = { "aab", "baa" };
    std::sort(expected.begin(), expected.end());
    std::sort(results.begin(), results.end());
    EXPECT_EQ(expected, results);
}

TEST(SingleUnborderedTest, Case2) {
    std::string word = "aabaabb";
    std::vector<std::string> results;
    improved_method_single_word(word, results);
    // std::vector<std::string> words {word};
    // naive_method(words, results);
    std::vector<std::string> expected = { "aabaabb", "bbaabaa" };
    std::sort(expected.begin(), expected.end());
    std::sort(results.begin(), results.end());
    EXPECT_EQ(expected, results);
}

TEST(SingleUnborderedTest, Case3) {
    std::string word = "abacbabdb";
    std::vector<std::string> results;
    improved_method_single_word(word, results);
    // std::vector<std::string> words {word};
    // naive_method(words, results);
    std::vector<std::string> expected = { "abacbabdb", "abdbabacb", "acbabdbab", "babacbabd", "babdbabac", "bdbabacba", "cbabdbaba", "dbabacbab" };
    std::sort(expected.begin(), expected.end());
    std::sort(results.begin(), results.end());
    EXPECT_EQ(expected, results);
}

TEST(UnborderedEnumerationTest, Length2Alphabet4) {
    int length = 2, alphabetSize = 4;
    std::vector<std::string> words, naive, improved, nielsen;
    nielsen_method(length, alphabetSize, nielsen);
    enumerateLyndonWords(length, alphabetSize, words);
    naive_method(words, naive);
    improved_method(words, improved);
    std::sort(naive.begin(), naive.end());
    std::sort(improved.begin(), improved.end());
    std::sort(nielsen.begin(), nielsen.end());
    EXPECT_EQ(naive, improved);
    EXPECT_EQ(nielsen, improved);
}

TEST(UnborderedEnumerationTest, Length3Alphabet4) {
    int length = 3, alphabetSize = 4;
    std::vector<std::string> words, naive, improved, nielsen;
    nielsen_method(length, alphabetSize, nielsen);
    enumerateLyndonWords(length, alphabetSize, words);
    naive_method(words, naive);
    improved_method(words, improved);
    std::sort(naive.begin(), naive.end());
    std::sort(improved.begin(), improved.end());
    std::sort(nielsen.begin(), nielsen.end());
    EXPECT_EQ(naive, improved);
    EXPECT_EQ(nielsen, improved);
}

TEST(UnborderedEnumerationTest, Length4Alphabet4) {
    int length = 4, alphabetSize = 4;
    std::vector<std::string> words, naive, improved, nielsen;
    nielsen_method(length, alphabetSize, nielsen);
    enumerateLyndonWords(length, alphabetSize, words);
    naive_method(words, naive);
    improved_method(words, improved);
    std::sort(naive.begin(), naive.end());
    std::sort(improved.begin(), improved.end());
    std::sort(nielsen.begin(), nielsen.end());
    EXPECT_EQ(naive, improved);
    EXPECT_EQ(nielsen, improved);
}

TEST(UnborderedEnumerationTest, Length7Alphabet4) {
    int length = 7, alphabetSize = 4;
    std::vector<std::string> words, naive, improved, nielsen;
    nielsen_method(length, alphabetSize, nielsen);
    enumerateLyndonWords(length, alphabetSize, words);
    naive_method(words, naive);
    improved_method(words, improved);
    std::sort(naive.begin(), naive.end());
    std::sort(improved.begin(), improved.end());
    std::sort(nielsen.begin(), nielsen.end());
    EXPECT_EQ(naive, improved);
    EXPECT_EQ(nielsen, improved);
}

TEST(UnborderedEnumerationTest, Length8Alphabet4) {
    int length = 8, alphabetSize = 4;
    std::vector<std::string> words, naive, improved, nielsen;
    nielsen_method(length, alphabetSize, nielsen);
    enumerateLyndonWords(length, alphabetSize, words);
    naive_method(words, naive);
    improved_method(words, improved);
    std::sort(naive.begin(), naive.end());
    std::sort(improved.begin(), improved.end());
    std::sort(nielsen.begin(), nielsen.end());
    EXPECT_EQ(naive, improved);
    EXPECT_EQ(nielsen, improved);
}

TEST(UnborderedEnumerationTest, Length9Alphabet4) {
    int length = 9, alphabetSize = 4;
    std::vector<std::string> words, naive, improved, nielsen;
    nielsen_method(length, alphabetSize, nielsen);
    enumerateLyndonWords(length, alphabetSize, words);
    naive_method(words, naive);
    improved_method(words, improved);
    std::sort(naive.begin(), naive.end());
    std::sort(improved.begin(), improved.end());
    std::sort(nielsen.begin(), nielsen.end());
    EXPECT_EQ(naive, improved);
    EXPECT_EQ(nielsen, improved);
    // std::cout << naive.size() << ", " << improved.size() << "\n";
    // std::set<std::string> st(naive.begin(), naive.end());
    // for (auto & s : improved) {
    //     if (!st.count(s)) {
    //         std::cout << s << "\n";
    //         return;
    //     }
    // }
}

TEST(UnborderedEnumerationTest, Length10Alphabet4) {
    int length = 10, alphabetSize = 4;
    std::vector<std::string> words, naive, improved, nielsen;
    nielsen_method(length, alphabetSize, nielsen);
    enumerateLyndonWords(length, alphabetSize, words);
    naive_method(words, naive);
    improved_method(words, improved);
    std::sort(naive.begin(), naive.end());
    std::sort(improved.begin(), improved.end());
    std::sort(nielsen.begin(), nielsen.end());
    EXPECT_EQ(naive, improved);
    EXPECT_EQ(nielsen, improved);
}