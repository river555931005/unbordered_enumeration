#pragma once
#include <string>
#include <vector>
#include <tuple>
#include "../string_utils/KMP_LP.h"
#include "../string_utils/suffix_tree.h"

void find_right_repetition(const int offset, const std::string &left, const std::string &right, std::vector<std::tuple<int, int, int>> &results);
void find_left_repetition(const int offset, const std::string &left, const std::string &right, std::vector<std::tuple<int, int, int>> &results);
void find_all_repetition(const std::string text, std::vector<std::tuple<int, int, int>> &results);

// Marks every square center in text whose half-length is at most max_period.
// Unlike find_all_repetition, this propagates one minimum half-length per
// center through copied s-factors instead of copying complete run tuples.
void find_square_centers(const std::string &text, int max_period,
                         std::vector<bool> &bordered_centers);
