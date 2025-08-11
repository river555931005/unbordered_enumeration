#pragma once
#include <string>
#include <vector>
#include <tuple>

void find_right_repetition(const int offset, const std::vector<int> &LS, const std::vector<int> &LP, std::vector<std::tuple<int, int, int>> &results);
void find_left_repetition(const int offset, const std::vector<int> &LS, const std::vector<int> &LP, std::vector<std::tuple<int, int, int>> &results);