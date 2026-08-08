#include "../src/string_utils/KMP_unbordered.h"
#include "../src/string_utils/nielsen_unbordered.h"

#include <gtest/gtest.h>

#include <random>
#include <string>

namespace {

void compare_exhaustively(std::string &word, int position, int alphabet_size) {
    if (position == static_cast<int>(word.size())) {
        ASSERT_EQ(nielsen_is_unbordered(word), KMP_is_unbordered(word)) << word;
        return;
    }
    for (int letter = 0; letter < alphabet_size; ++letter) {
        word[position] = static_cast<char>('a' + letter);
        compare_exhaustively(word, position + 1, alphabet_size);
    }
}

}  // namespace

TEST(NielsenUnborderedTest, MatchesKmpExhaustivelyThroughLengthEleven) {
    for (int length = 1; length <= 11; ++length) {
        std::string word(length, 'a');
        compare_exhaustively(word, 0, 3);
    }
}

TEST(NielsenUnborderedTest, MatchesKmpOnRandomLongerWords) {
    std::mt19937 generator(104729);
    std::uniform_int_distribution<int> letter(0, 2);
    for (int length : {12, 17, 32, 63, 128, 255}) {
        for (int sample = 0; sample < 2000; ++sample) {
            std::string word(length, 'a');
            for (char &value : word) value = static_cast<char>('a' + letter(generator));
            ASSERT_EQ(nielsen_is_unbordered(word), KMP_is_unbordered(word));
        }
    }
}

TEST(NielsenUnborderedTest, HandlesArbitraryByteValues) {
    const std::string word{"\0\x7f\xff\x01\x7f", 5};
    EXPECT_EQ(nielsen_is_unbordered(word), KMP_is_unbordered(word));
}

TEST(NielsenUnborderedTest, RotationViewMatchesMaterializedRotations) {
    std::mt19937 generator(206369);
    std::uniform_int_distribution<int> letter(0, 2);
    for (int length : {2, 3, 16, 31, 64, 127}) {
        for (int sample = 0; sample < 100; ++sample) {
            std::string word(length, 'a');
            for (char &value : word) value = static_cast<char>('a' + letter(generator));
            for (int rotation = 0; rotation < length; ++rotation) {
                const std::string shifted =
                    word.substr(rotation) + word.substr(0, rotation);
                ASSERT_EQ(
                    nielsen_is_unbordered_rotation(word, rotation),
                    KMP_is_unbordered(shifted)
                );
            }
        }
    }
}
