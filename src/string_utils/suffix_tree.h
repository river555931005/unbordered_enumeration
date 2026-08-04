#pragma once
#include <string>
#include <vector>
#include <memory>
#include <map>
#include "sa_construction.h"

 // each two adjacent numbers in s_vector represent (start, end]
 // each number in i_vector represent the idx of the preceding occurrences, or -1 for the new character
void ST_parsing(const std::string &text, std::vector<int> &s_vector, std::vector<int> &i_vector);

void SA_parsing(const std::string &text, std::vector<int> &s_vector, std::vector<int> &i_vector);
void SA_parsing(const std::string &text, std::vector<int> &s_vector,
                std::vector<int> &i_vector, SuffixArrayBackend backend);
