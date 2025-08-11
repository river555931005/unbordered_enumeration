#pragma once
#include <string>
#include <vector>
#include <tuple>
#include "../string_utils/KMP_LP.h"
#include "../string_utils/suffix_tree.h"

void find_right_repetition(const int offset, const std::string &left, const std::string &right, std::vector<std::tuple<int, int, int>> &results);
void find_left_repetition(const int offset, const std::string &left, const std::string &right, std::vector<std::tuple<int, int, int>> &results);
// void find_all_repetition(const std::string text, std::vector<std::tuple<int, int, int>> &results);