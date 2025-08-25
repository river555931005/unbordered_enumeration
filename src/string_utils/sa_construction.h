#pragma once
#include <vector>
#include <string>
#include <sdsl/qsufsort.hpp>
#include <sdsl/int_vector.hpp>

// std::vector<int> suffix_array(const std::string& str);
// std::vector<int> suffix_array(const std::vector<int>& a, int K);
// std::vector<int> lcp_kasai(const std::string& s, const std::vector<int>& sa);
// std::vector<int> lcp_kasai(const std::vector<int>& s, const std::vector<int>& sa);
void sa_lcp_construction(const std::string &text, std::vector<int> &sa, std::vector<int> &lcp);
void sa_lcp_construction_small(const std::string &text, std::vector<int> &sa, std::vector<int> &lcp);