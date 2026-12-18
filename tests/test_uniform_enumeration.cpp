#include "nielsen_enumeration.h"
#include "run_structure/repetition.h"
#include "string_utils/KMP_unbordered.h"
#include "uniform_enumeration.h"

#include <algorithm>
#include <gtest/gtest.h>
#include <string>
#include <vector>

namespace {

template <bool Count> bool matches_oracle(const UniformUnborderedEnumerator<Count> &state) {
    const std::string word(state.word());
    for (int cut = 0; cut < state.length(); ++cut) {
        const auto &bits = state.indicator();
        const bool actual = (bits[static_cast<std::size_t>(cut) >> 6] >> (cut & 63)) & 1;
        if (actual != KMP_is_unbordered(word.substr(cut) + word.substr(0, cut)))
            return false;
    }
    return state.validate();
}

} // namespace

TEST(UniformEnumeration, EveryIntermediateStateAndExactOutputSet) {
    // Includes odd/even lengths and alphabets through sigma=26. No randomized
    // parent sampling: each case traverses the complete ordered enumeration.
    for (const auto &[sigma, limit] : std::vector<std::pair<int, int>>{
             {2, 14}, {3, 9}, {4, 7}, {5, 6}, {8, 5}, {12, 4}, {16, 4}, {26, 4}}) {
        for (int n = 1; n <= limit; ++n) {
            UniformUnborderedEnumerator<true> state(n, sigma);
            std::vector<std::string> implicit_words, nielsen_words;
            std::string previous_parent;
            RotationScratch shared, stack;
            do {
                ASSERT_TRUE(matches_oracle(state))
                    << "sigma=" << sigma << " n=" << n << " state=" << state.word();
                if (!state.is_output_parent())
                    continue;
                const std::string word(state.word());
                ASSERT_TRUE(previous_parent.empty() || previous_parent < word);
                previous_parent = word;
                find_unbordered_rotations(word, RepetitionAlgorithm::LzNoLcpSharedCrossing, shared);
                find_unbordered_rotations(word, RepetitionAlgorithm::LzNoLcpStackSharedCrossing,
                                          stack);
                ASSERT_EQ(state.indicator(), shared.indicator_);
                ASSERT_EQ(state.indicator(), stack.indicator_);
                for (int cut = 0; cut < n; ++cut) {
                    const std::string rotation = word.substr(cut) + word.substr(0, cut);
                    ASSERT_TRUE(cut == 0 || word < rotation);
                    if ((state.indicator()[static_cast<std::size_t>(cut) >> 6] >> (cut & 63)) & 1)
                        implicit_words.push_back(rotation);
                }
            } while (state.advance());
            enumerate_nielsen_exact(
                n, sigma, [&](std::string_view word) { nielsen_words.emplace_back(word); });
            std::sort(implicit_words.begin(), implicit_words.end());
            std::sort(nielsen_words.begin(), nielsen_words.end());
            ASSERT_EQ(implicit_words, nielsen_words) << "sigma=" << sigma << " n=" << n;
            ASSERT_EQ(std::adjacent_find(implicit_words.begin(), implicit_words.end()),
                      implicit_words.end());
        }
    }
}

TEST(UniformEnumeration, CircularDependenciesAndMultipleIndicatorWords) {
    for (int sigma : {2, 5, 26}) {
        for (int n : {33, 64, 65, 129}) {
            UniformUnborderedEnumerator<> state(n, sigma);
            for (int step = 0; step < 80; ++step) {
                ASSERT_TRUE(matches_oracle(state))
                    << "sigma=" << sigma << " n=" << n << " step=" << step;
                ASSERT_TRUE(state.advance());
            }
        }
    }
}

TEST(UniformEnumeration, FourLetterExampleAndInputValidation) {
    UniformUnborderedEnumerator<true> state(4, 2);
    std::vector<std::string> states, records;
    do {
        states.emplace_back(state.word());
        if (state.is_output_parent()) {
            std::string bits;
            for (int cut = 0; cut < 4; ++cut)
                bits += ((state.indicator()[0] >> cut) & 1) ? '1' : '0';
            records.push_back(std::string(state.word()) + ":" + bits);
        }
    } while (state.advance());
    EXPECT_EQ(states, (std::vector<std::string>{"aaaa", "aaab", "aaba", "aabb", "abab", "abba",
                                                "abbb", "bbbb"}));
    EXPECT_EQ(records, (std::vector<std::string>{"aaab:1001", "aabb:1010", "abbb:1100"}));
    EXPECT_EQ(state.counters().states, 8u);
    EXPECT_THROW(UniformUnborderedEnumerator<>(0, 2), std::invalid_argument);
    EXPECT_THROW(UniformUnborderedEnumerator<>(4, 1), std::invalid_argument);
    EXPECT_THROW(UniformUnborderedEnumerator<>(4, 27), std::invalid_argument);
}
