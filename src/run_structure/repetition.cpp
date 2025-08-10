#include "repetition.h"
// #include <iostream>

void find_right_repetition(const int offset, const std::vector<int> &LS, const std::vector<int> &LP, std::vector<std::tuple<int, int, int>> &results) {
    int n = LP.size();
    for (int i = 0; i+1 < n; i++) {
        // std::cout << "[i, LS[i], LP[i+1]]: " << i << ", " << LS[i] << ", " << LP[i+1] << "\n";
        if (LS[i]+LP[i+1] >= i+1) {
            results.push_back({offset-LS[i], offset+i+LP[i+1], i+1}); // {begin, end, period}
        }
    }
    if (LS[n-1] >= n) {
        results.push_back({offset-LS[n-1], offset+n-1, n}); // {begin, end, period}
    }
}