#include "../src/string_utils/suffix_tree.h"

#include <gtest/gtest.h>

// TEST(s_parsing_ST, Case1) {
//     std::string word = "a";
//     std::vector<int> s_vector, i_vector;
//     ST_parsing(word, s_vector, i_vector);
//     std::vector<int> s_expected {-1, 0};
//     EXPECT_EQ(s_vector, s_expected);
//     std::vector<int> i_expected {-1, -1};
//     EXPECT_EQ(i_vector, i_expected);
// }

// TEST(s_parsing_ST, Case2) {
//     std::string word = "aaaa";
//     std::vector<int> s_vector, i_vector;
//     ST_parsing(word, s_vector, i_vector);
//     std::vector<int> s_expected {-1, 0, 3};
//     EXPECT_EQ(s_vector, s_expected);
//     std::vector<int> i_expected {-1, -1, 0};
//     EXPECT_EQ(i_vector, i_expected);
// }

// TEST(s_parsing_ST, Case3) {
//     std::string word = "abaababa";
//     std::vector<int> s_vector, i_vector;
//     ST_parsing(word, s_vector, i_vector);
//     std::vector<int> s_expected {-1, 0, 1, 2, 5, 7};
//     EXPECT_EQ(s_vector, s_expected);
//     std::vector<int> i_expected {-1, -1, -1, 0, 0, 1};
//     EXPECT_EQ(i_vector, i_expected);
// }

// TEST(s_parsing_ST, Case4) {
//     std::string word = "abcbcbbcbaba";
//     std::vector<int> s_vector, i_vector;
//     ST_parsing(word, s_vector, i_vector);
//     std::vector<int> s_expected {-1, 0, 1, 2, 5, 8, 10, 11};
//     EXPECT_EQ(s_vector, s_expected);
//     std::vector<int> i_expected {-1, -1, -1, -1, 1, 1, 0, 0};
//     EXPECT_EQ(i_vector, i_expected);
// }

// TEST(s_parsing_ST, Case5) {
//     std::string word = "abcdbabdcadbcbdbabcabcb";
//     std::vector<int> s_vector, i_vector;
//     ST_parsing(word, s_vector, i_vector);
//     std::vector<int> s_expected {-1, 0, 1, 2, 3, 4, 6, 7, 8, 9, 11, 12, 14, 17, 19, 22};
//     EXPECT_EQ(s_vector, s_expected);
//     std::vector<int> i_expected {-1, -1, -1, -1, -1, 1, 0, 3, 2, 0, 3, 2, 6, 4, 8, 11};
//     EXPECT_EQ(i_vector, i_expected);
// }

// TEST(s_parsing_ST, Case6) {
//     std::string word = "1011010110110";
//     std::vector<int> s_vector, i_vector;
//     ST_parsing(word, s_vector, i_vector);
//     std::vector<int> s_expected {-1, 0, 1, 2, 5, 10, 12};
//     EXPECT_EQ(s_vector, s_expected);
//     std::vector<int> i_expected {-1, -1, -1, 0, 0, 1, 0};
//     EXPECT_EQ(i_vector, i_expected);
// }

// TEST(s_parsing_ST, Case7) {
//     std::string word = "aaba";
//     std::vector<int> s_vector, i_vector;
//     ST_parsing(word, s_vector, i_vector);
//     std::vector<int> s_expected {-1, 0, 1, 2, 3};
//     EXPECT_EQ(s_vector, s_expected);
//     std::vector<int> i_expected {-1, -1, 0, -1, 0};
//     EXPECT_EQ(i_vector, i_expected);
// }

// TEST(s_parsing_ST, Case8) {
//     std::string word = "aabaabaab$";
//     std::vector<int> s_vector, i_vector;
//     ST_parsing(word, s_vector, i_vector);
//     std::vector<int> s_expected {-1, 0, 1, 2, 8, 9};
//     EXPECT_EQ(s_vector, s_expected);
//     std::vector<int> i_expected {-1, -1, 0, -1, 0, -1};
//     EXPECT_EQ(i_vector, i_expected);
// }

TEST(s_parsing_SA, Case1) {
    std::string word = "a";
    std::vector<int> s_vector, i_vector;
    SA_parsing(word, s_vector, i_vector);
    std::vector<int> s_expected{-1, 0};
    EXPECT_EQ(s_vector, s_expected);
    std::vector<int> i_expected{-1, -1};
    EXPECT_EQ(i_vector, i_expected);
}

TEST(s_parsing_SA, Case2) {
    std::string word = "aaaa";
    std::vector<int> s_vector, i_vector;
    SA_parsing(word, s_vector, i_vector);
    std::vector<int> s_expected{-1, 0, 3};
    EXPECT_EQ(s_vector, s_expected);
    std::vector<int> i_expected{-1, -1, 0};
    EXPECT_EQ(i_vector, i_expected);
}

TEST(s_parsing_SA, Case3) {
    std::string word = "abaababa";
    std::vector<int> s_vector, i_vector;
    SA_parsing(word, s_vector, i_vector);
    std::vector<int> s_expected{-1, 0, 1, 2, 5, 7};
    EXPECT_EQ(s_vector, s_expected);
    std::vector<int> i_expected{-1, -1, -1, 0, 0, 1};
    EXPECT_EQ(i_vector, i_expected);
}

TEST(s_parsing_SA, Case4) {
    std::string word = "abcbcbbcbaba";
    std::vector<int> s_vector, i_vector;
    SA_parsing(word, s_vector, i_vector);
    std::vector<int> s_expected{-1, 0, 1, 2, 5, 8, 10, 11};
    EXPECT_EQ(s_vector, s_expected);
    std::vector<int> i_expected{-1, -1, -1, -1, 1, 1, 0, 0};
    EXPECT_EQ(i_vector, i_expected);
}

TEST(s_parsing_SA, Case5) {
    std::string word = "abcdbabdcadbcbdbabcabcb";
    std::vector<int> s_vector, i_vector;
    SA_parsing(word, s_vector, i_vector);
    std::vector<int> s_expected{-1, 0, 1, 2, 3, 4, 6, 7, 8, 9, 11, 12, 14, 17, 19, 22};
    EXPECT_EQ(s_vector, s_expected);
    std::vector<int> i_expected{-1, -1, -1, -1, -1, 1, 0, 3, 2, 0, 3, 2, 6, 4, 8, 11};
    EXPECT_EQ(i_vector, i_expected);
}

TEST(s_parsing_SA, Case6) {
    std::string word = "1011010110110";
    std::vector<int> s_vector, i_vector;
    SA_parsing(word, s_vector, i_vector);
    std::vector<int> s_expected{-1, 0, 1, 2, 5, 10, 12};
    EXPECT_EQ(s_vector, s_expected);
    std::vector<int> i_expected{-1, -1, -1, 0, 0, 1, 0};
    EXPECT_EQ(i_vector, i_expected);
}

TEST(s_parsing_SA, Case7) {
    std::string word = "aaba";
    std::vector<int> s_vector, i_vector;
    SA_parsing(word, s_vector, i_vector);
    std::vector<int> s_expected{-1, 0, 1, 2, 3};
    EXPECT_EQ(s_vector, s_expected);
    std::vector<int> i_expected{-1, -1, 0, -1, 0};
    EXPECT_EQ(i_vector, i_expected);
}

TEST(s_parsing_SA, Case8) {
    std::string word = "aabaabaab$";
    std::vector<int> s_vector, i_vector;
    SA_parsing(word, s_vector, i_vector);
    std::vector<int> s_expected{-1, 0, 1, 2, 8, 9};
    EXPECT_EQ(s_vector, s_expected);
    std::vector<int> i_expected{-1, -1, 0, -1, 0, -1};
    EXPECT_EQ(i_vector, i_expected);
}

TEST(s_parsing_SA, Case9) {
    std::string word = "abacbabdbabacbabdb$";
    std::vector<int> s_vector, i_vector;
    SA_parsing(word, s_vector, i_vector);
    std::vector<int> s_expected{-1, 0, 1, 2, 3, 5, 6, 7, 10, 17, 18};
    EXPECT_EQ(s_vector, s_expected);
    std::vector<int> i_expected{-1, -1, -1, 0, -1, 1, 1, -1, 4, 2, -1};
    EXPECT_EQ(i_vector, i_expected);
}

TEST(s_parsing_SA, NoLcpMatchesGreedyFactorLengthsAndValidSources) {
    // Exhaust every ternary word through length 8.  Different longest matches
    // may tie on their source position, so factor boundaries must match the
    // established parser while each selected source is checked independently.
    for (int length = 1; length <= 8; ++length) {
        int word_count = 1;
        for (int i = 0; i < length; ++i)
            word_count *= 3;
        for (int encoded = 0; encoded < word_count; ++encoded) {
            std::string word(length, 'a');
            int value = encoded;
            for (int i = length - 1; i >= 0; --i) {
                word[i] = static_cast<char>('a' + value % 3);
                value /= 3;
            }

            std::vector<int> expected_boundaries, expected_sources;
            std::vector<int> actual_boundaries, actual_sources;
            SA_parsing(word, expected_boundaries, expected_sources);
            SA_parsing_no_lcp(word, actual_boundaries, actual_sources);
            ASSERT_EQ(expected_boundaries, actual_boundaries)
                << "factor boundary mismatch for " << word;
            ASSERT_EQ(actual_boundaries.size(), actual_sources.size());

            for (std::size_t factor = 1; factor < actual_boundaries.size(); ++factor) {
                const int begin = actual_boundaries[factor - 1] + 1;
                const int end = actual_boundaries[factor];
                const int source = actual_sources[factor];
                if (source == -1) {
                    EXPECT_EQ(begin, end) << "literal is not one character for " << word;
                    continue;
                }
                ASSERT_LT(source, begin) << "source is not previous for " << word;
                for (int offset = 0; offset <= end - begin; ++offset) {
                    ASSERT_LT(source + offset, length);
                    EXPECT_EQ(word[begin + offset], word[source + offset])
                        << "invalid source for " << word;
                }
            }
        }
    }
}

TEST(s_parsing_SA, Kkp3StackMatchesReverseDeletionAndHasValidSources) {
    // Exhaust every ternary word through length 8.  The two constructions may
    // choose different sources when longest matches tie, but they must produce
    // the same greedy factor boundaries and every selected source must be a
    // valid previous occurrence.
    for (int length = 1; length <= 8; ++length) {
        int word_count = 1;
        for (int i = 0; i < length; ++i)
            word_count *= 3;
        for (int encoded = 0; encoded < word_count; ++encoded) {
            std::string word(length, 'a');
            int value = encoded;
            for (int i = length - 1; i >= 0; --i) {
                word[i] = static_cast<char>('a' + value % 3);
                value /= 3;
            }

            std::vector<int> reverse_boundaries, reverse_sources;
            std::vector<int> stack_boundaries, stack_sources;
            SA_parsing_no_lcp(word, reverse_boundaries, reverse_sources);
            SA_parsing_no_lcp_stack(word, stack_boundaries, stack_sources);
            ASSERT_EQ(reverse_boundaries, stack_boundaries)
                << "factor boundary mismatch for " << word;
            ASSERT_EQ(stack_boundaries.size(), stack_sources.size());

            for (std::size_t factor = 1; factor < stack_boundaries.size(); ++factor) {
                const int begin = stack_boundaries[factor - 1] + 1;
                const int end = stack_boundaries[factor];
                const int source = stack_sources[factor];
                if (source == -1) {
                    EXPECT_EQ(begin, end) << "literal is not one character for " << word;
                    continue;
                }
                ASSERT_LT(source, begin) << "source is not previous for " << word;
                for (int offset = 0; offset <= end - begin; ++offset) {
                    ASSERT_LT(source + offset, length);
                    EXPECT_EQ(word[begin + offset], word[source + offset])
                        << "invalid source for " << word;
                }
            }
        }
    }
}
