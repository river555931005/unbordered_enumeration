#include "repetition.h"
// #include <iostream>

// for the concatenation of two strings tu, offset = |t|
void find_right_repetition(const int offset, const std::vector<int> &LS, const std::vector<int> &LP, std::vector<std::tuple<int, int, int>> &results) {
    int n = LP.size();
    for (int i = 0; i+1 < n; i++) {
        if (LS[i]+LP[i+1] >= i+1 && LS[i] > 0) { // LS[i] > 0 to ensure one character occurs in t
            results.push_back({offset-LS[i], offset+i+LP[i+1], i+1}); // {begin, end, period}
        }
    }
    if (LS[n-1] >= n) {
        results.push_back({offset-LS[n-1], offset+n-1, n}); // {begin, end, period}
    }
}

void find_left_repetition(const int offset, const std::vector<int> &LS, const std::vector<int> &LP, std::vector<std::tuple<int, int, int>> &results) {
    // std::cout << "[LS]: ";
    // for (auto i : LS) { std::cout << i << "\t"; }
    // std::cout << "\n";
    // std::cout << "[LP]: ";
    // for (auto i : LP) { std::cout << i << "\t"; }
    // std::cout << "\n";
    int n = LS.size();
    if (LP[0] >= n) {
        results.push_back({offset-n, offset+LP[0]-1, n}); // {begin, end, period}
    }
    for (int i = 1; i < n; i++) {
        if (LS[i-1]+LP[i] >= n-i && LP[i] > 0) { // LP[i] > 0 to ensure one character occurs in u
            results.push_back({offset-LS[i-1]-n+i, offset+LP[i]-1, n-i}); // {begin, end, period}
        }
    }
}