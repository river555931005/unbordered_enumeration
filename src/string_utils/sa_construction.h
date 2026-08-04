#pragma once
#include <vector>
#include <string>

enum class SuffixArrayBackend {
    Libsais,
    LibsaisReusableContext,
    Divsufsort,
};

void sa_lcp_construction(const std::string &text, std::vector<int> &sa, std::vector<int> &lcp);
void sa_lcp_construction(const std::string &text, std::vector<int> &sa,
                         std::vector<int> &lcp, SuffixArrayBackend backend);
void sa_lcp_construction_small(const std::string &text, std::vector<int> &sa, std::vector<int> &lcp);
