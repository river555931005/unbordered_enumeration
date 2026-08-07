#pragma once
#include <string>
#include <vector>
#include <tuple>
#include "../string_utils/KMP_LP.h"
#include "../string_utils/suffix_tree.h"

enum class RepetitionAlgorithm {
    Auto,
    LzFactorization,
    MainLorentz,
    LyndonTree,
};

void find_right_repetition(const int offset, const std::string &left, const std::string &right, std::vector<std::tuple<int, int, int>> &results);
void find_left_repetition(const int offset, const std::string &left, const std::string &right, std::vector<std::tuple<int, int, int>> &results);
void find_all_repetition(const std::string &text, std::vector<std::tuple<int, int, int>> &results);
void find_all_repetition_main_lorentz(const std::string &text, std::vector<std::tuple<int, int, int>> &results);

// Builds the existing unbordered-rotation indicator without materializing the
// final flattened repetition list. 0 means bordered and 1 means unbordered.
void find_unbordered_rotation_indicators(
    const std::string &text,
    int word_length,
    RepetitionAlgorithm algorithm,
    std::vector<bool> &indicator
);
