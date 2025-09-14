#include "enumeration.h"
#include <iostream>

void naive_method(std::vector<std::string> &LyndonWords, std::vector<std::string> &results) {
    for (const auto &word : LyndonWords) {
        int n = word.size();
        for (int i = 0; i < n; i++) {
            std::string shift = word.substr(i, n-i) + word.substr(0, i);
            if (KMP_is_unbordered(shift)) {
                results.push_back(shift);
            }
        }
    }
}

void improved_method(std::vector<std::string> &LyndonWords, std::vector<std::string> &results) {
    for (const auto &word : LyndonWords) {
        improved_method_single_word(word, results);
    }
}

void improved_method_single_word(const std::string &word, std::vector<std::string> &results) {
    std::string concated = word + word + '$';
    int m = word.size(), n = concated.size();

    std::vector<std::tuple<int, int, int>> runs;
    find_all_repetition(concated, runs);

    std::vector<int> cnts(n, 0); // [start, end)
    for (const auto & r : runs) {
        int s = std::get<0>(r), e = std::get<1>(r), p = std::get<2>(r);
        // std::cout << s << ", " << e << ", " << p << "\n";
        if (p <= m/2 && (s+p <= e-p+1) && s+p < 3*m/2 && e-p+1 >= m/2) {
            int w_s = s+p, w_e = e-p+1;
            if (w_s < m/2) { w_s = m/2; }
            if (w_e >= 3*m/2) { w_e = 3*m/2-1; }
            cnts[w_s]++;
            cnts[w_e+1]--;
        }
    }

    // for (auto i : cnts) std::cout << i << " ";
    // std::cout << "\n";

    for (int i = m/2, cnt = 0, end = 3*m/2; i < end; i++) {
        cnt += cnts[i];
        if (cnt == 0) {
            if (i >= m) {
                results.push_back(concated.substr(i, 2*m-i) + word.substr(0, i-m));
            } else {
                results.push_back(concated.substr(i, m));
            }
        }
    }
}