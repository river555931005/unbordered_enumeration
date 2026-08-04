#pragma once
#include <string>
#include <vector>
#include <tuple>
#include "../string_utils/KMP_LP.h"
#include "../string_utils/suffix_tree.h"

enum class RepetitionBackend {
    OriginalLibsais,
    OriginalLibsaisReusableContext,
    OriginalDivsufsort,
    LyndonTree,
};

void find_right_repetition(const int offset, const std::string &left, const std::string &right, std::vector<std::tuple<int, int, int>> &results);
void find_left_repetition(const int offset, const std::string &left, const std::string &right, std::vector<std::tuple<int, int, int>> &results);
void find_all_repetition(const std::string text, std::vector<std::tuple<int, int, int>> &results);
void find_all_repetition(const std::string &text,
                         std::vector<std::tuple<int, int, int>> &results,
                         RepetitionBackend backend);
void find_all_repetition_sa(const std::string &text,
                            std::vector<std::tuple<int, int, int>> &results,
                            SuffixArrayBackend backend);
void find_all_repetition_lyndon(const std::string &text,
                                std::vector<std::tuple<int, int, int>> &results);
