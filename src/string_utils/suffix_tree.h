#pragma once
#include "sa_construction.h"

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

// each two adjacent numbers in s_vector represent (start, end]
// each number in i_vector represent the idx of the preceding occurrences, or -1 for the new
// character
void ST_parsing(const std::string &text, std::vector<int> &s_vector, std::vector<int> &i_vector);

struct SAParsingPhaseProfile {
    SaLcpPhaseProfile suffix;
    std::int64_t factor_postprocess_ns = 0;
};

void SA_parsing(const std::string &text, std::vector<int> &s_vector, std::vector<int> &i_vector,
                SAParsingPhaseProfile *profile = nullptr);

// Goto-Bannai / KKP-style LZ parsing.  It keeps the suffix array, but avoids
// constructing PLCP, LCP, and LPF arrays: PSV/NSV candidates are derived by
// deleting suffixes in decreasing text order, and only the two candidates at
// each actual phrase boundary are compared.
void SA_parsing_no_lcp(const std::string &text, std::vector<int> &s_vector,
                       std::vector<int> &i_vector, SAParsingPhaseProfile *profile = nullptr);
