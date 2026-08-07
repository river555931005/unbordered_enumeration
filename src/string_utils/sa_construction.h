#pragma once
#include <vector>
#include <string>

void sa_lcp_construction(const std::string &text, std::vector<int> &sa, std::vector<int> &lcp);
void sa_construction(const std::string &text, std::vector<int> &sa);
void sa_lcp_construction_small(const std::string &text, std::vector<int> &sa, std::vector<int> &lcp);
