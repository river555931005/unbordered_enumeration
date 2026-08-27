#pragma once
#include <cstdint>
#include <string>
#include <vector>

struct SaLcpPhaseProfile {
    std::int64_t sa_build_ns = 0;
    std::int64_t plcp_build_ns = 0;
    std::int64_t lcp_build_ns = 0;
};

void sa_lcp_construction(const std::string &text, std::vector<int> &sa, std::vector<int> &lcp,
                         SaLcpPhaseProfile *profile = nullptr);
void sa_construction(const std::string &text, std::vector<int> &sa);
void sa_lcp_construction_small(const std::string &text, std::vector<int> &sa,
                               std::vector<int> &lcp);
