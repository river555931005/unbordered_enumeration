#pragma once

#include "sa_construction.h"

#include <cstdint>
#include <string>
#include <vector>

// Adjacent entries in s_vector represent (start, end]. Each i_vector entry is
// the index of a preceding occurrence, or -1 for a new character.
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
