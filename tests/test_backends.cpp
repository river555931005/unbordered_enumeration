#include <gtest/gtest.h>

#include "../src/run_structure/repetition.h"
#include "../src/string_utils/KMP_unbordered.h"
#include "../src/string_utils/sa_construction.h"

#include <algorithm>
#include <string>
#include <tuple>
#include <vector>

namespace {

std::vector<bool> indicator_from_runs(
    const std::string &word,
    const std::vector<std::tuple<int, int, int>> &runs) {
    const int length = static_cast<int>(word.size());
    std::vector<int> difference(2 * length + 2, 0);
    for (const auto &[begin, end, period] : runs) {
        if (period > length / 2 || begin + period > end - period + 1 ||
            begin + period >= 3 * length / 2 ||
            end - period + 1 < length / 2) continue;
        const int first = std::max(begin + period, length / 2);
        const int last = std::min(end - period + 1, 3 * length / 2 - 1);
        ++difference[first];
        --difference[last + 1];
    }
    std::vector<bool> indicator(length, false);
    int active = 0;
    for (int i = length / 2; i < 3 * length / 2; ++i) {
        active += difference[i];
        indicator[i % length] = active == 0;
    }
    return indicator;
}

void check_word(const std::string &word) {
    std::vector<std::tuple<int, int, int>> runs;
    find_all_repetition_lyndon(word + word + '$', runs);
    const std::vector<bool> actual = indicator_from_runs(word, runs);
    for (int shift = 0; shift < static_cast<int>(word.size()); ++shift) {
        const std::string rotation = word.substr(shift) + word.substr(0, shift);
        EXPECT_EQ(actual[shift], KMP_is_unbordered(rotation)) << word << ' '
                                                              << shift;
    }
}

} // namespace

TEST(SuffixArrayBackends, DivsufsortMatchesLibsais) {
    for (const std::string &text : {"a", "aa", "abbaac", "abcabcabc$"}) {
        std::vector<int> first_sa, first_lcp, second_sa, second_lcp;
        sa_lcp_construction(text, first_sa, first_lcp,
                            SuffixArrayBackend::Libsais);
        sa_lcp_construction(text, second_sa, second_lcp,
                            SuffixArrayBackend::Divsufsort);
        EXPECT_EQ(first_sa, second_sa);
        EXPECT_EQ(first_lcp, second_lcp);
        sa_lcp_construction(text, second_sa, second_lcp,
                            SuffixArrayBackend::LibsaisReusableContext);
        EXPECT_EQ(first_sa, second_sa);
        EXPECT_EQ(first_lcp, second_lcp);
    }
}

TEST(LyndonTreeRuns, KnownRunSet) {
    std::vector<std::tuple<int, int, int>> runs;
    find_all_repetition_lyndon("aabaabaab$", runs);
    const std::vector<std::tuple<int, int, int>> expected = {
        {0, 1, 1}, {0, 8, 3}, {3, 4, 1}, {6, 7, 1}};
    EXPECT_EQ(runs, expected);
}

TEST(LyndonTreeRuns, AllBinaryWordsThroughLengthEight) {
    for (int length = 1; length <= 8; ++length) {
        const int count = 1 << length;
        for (int bits = 0; bits < count; ++bits) {
            std::string word(length, 'a');
            for (int i = 0; i < length; ++i) {
                word[i] = static_cast<char>('a' + ((bits >> i) & 1));
            }
            check_word(word);
        }
    }
}
