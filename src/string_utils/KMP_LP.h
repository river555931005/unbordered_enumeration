#pragma once
#include <string>
#include <vector>

// An O(n log n) algorithm for finding all repetitions in a string
// doi: 10.1016/0196-6774(84)90021-X, section_2 (algorithm_1 and 2)
// LP[i] is the length of the LCP of pattern and text[1...n] (n = |LP|)
void KMP_LP_pattern(std::vector<int> &LP, const std::string &pattern);
void KMP_LP_text(std::vector<int> &LP, const std::string &pattern, const std::string &text);
void KMP_LS_pattern(std::vector<int> &LS, const std::string &pattern);
void KMP_LS_text(std::vector<int> &LS, const std::string &pattern, const std::string &text);