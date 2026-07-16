#include "enumeration.h"
#include <cstdint>
#include <iostream>
#include <cmath>

namespace {

uint64_t packed_indicator(const std::string &word) {
    const int m = static_cast<int>(word.size());
    if (m > 64) {
        return 0;
    }

    std::string concated = word + word + '$';
    const int n = static_cast<int>(concated.size());
    std::vector<std::tuple<int, int, int>> runs;
    find_all_repetition(concated, runs);

    std::vector<int> cnts(n, 0);
    for (const auto &r : runs) {
        const int s = std::get<0>(r);
        const int e = std::get<1>(r);
        const int p = std::get<2>(r);
        if (p <= m / 2 && s + p <= e - p + 1 && s + p < 3 * m / 2
            && e - p + 1 >= m / 2) {
            int w_s = std::max(s + p, m / 2);
            int w_e = std::min(e - p + 1, 3 * m / 2 - 1);
            ++cnts[w_s];
            --cnts[w_e + 1];
        }
    }

    uint64_t indicator = 0;
    for (int i = m / 2, cnt = 0, end = 3 * m / 2; i < end; ++i) {
        cnt += cnts[i];
        if (cnt == 0) {
            indicator |= uint64_t{1} << (i % m);
        }
    }
    return indicator;
}

} // namespace

void KMP_enumeration(std::vector<std::string> &LyndonWords, std::vector<std::string> &results) {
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

void implicit_enumeration(std::vector<std::string> &LyndonWords, std::vector<std::string> &results, std::vector<std::vector<bool>> &indicators) {
    for (const auto &word : LyndonWords) {
        implicit_enumeration_single_word(word, results, indicators);
    }
}

void implicit_enumeration_packed(const std::vector<std::string> &LyndonWords,
                                 std::vector<uint64_t> &indicators) {
    indicators.clear();
    indicators.reserve(LyndonWords.size());
    for (const auto &word : LyndonWords) {
        indicators.push_back(packed_indicator(word));
    }
}

// indicators = 0 -- border; 1 -- unbordered
void implicit_enumeration_single_word(const std::string &word, std::vector<std::string> &results, std::vector<std::vector<bool>> &indicators) {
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
    
    results.push_back(word);

    std::vector<bool> indicator(m, 0); // 0: bordered; 1: unbordered
    for (int i = m/2, cnt = 0, end = 3*m/2; i < end; i++) {
        cnt += cnts[i];
        if (cnt == 0) {
            indicator[i%m] = 1;
        }
    }

    indicators.push_back(indicator);
}

void nielsen_enumeration(int length, int alphabetSize, std::vector<std::string> &LyndonWords) {
    std::string alphabets = "abcdefghijklmnopqrstuvwxyz";
    
    if (length == 1) {
        for (int i = 0; i < alphabetSize; i++) { LyndonWords.push_back(std::string(1, alphabets[i])); }
    } else {
        for (int i = 0; i < alphabetSize; i++) { LyndonWords.push_back(std::string(1, alphabets[i])); }
        for (int i = 0; i < alphabetSize; i++) {
            for (int j = 0; j < alphabetSize; j++) {
                if (i != j) {
                    LyndonWords.push_back(std::string(1, alphabets[i]) + std::string(1, alphabets[j]));
                }
            }
        }

        int p1 = alphabetSize, p2 = LyndonWords.size(), last; // [p1, p2-1]: last even range
        int curLen = 3;
        while (curLen <= length) {
            // std::cout << curLen << "\n";
            last = LyndonWords.size();
            if (curLen % 2) {
                for (int i = p1; i < p2; i++) {
                    for (int j = 0; j < alphabetSize; j++) {
                        LyndonWords.push_back(LyndonWords[i].substr(0, (curLen-1)/2) + alphabets[j] + LyndonWords[i].substr((curLen-1)/2, (curLen-1)/2));
                        // std::cout << LyndonWords[i] << "\n";
                    }
                }
            } else {
                int p3 = LyndonWords.size();
                for (int i = p1; i < p2; i++) {
                    for (int j = 0; j < alphabetSize; j++) {
                        for (int k = 0; k < alphabetSize; k++) {
                            if (alphabets[j] != LyndonWords[i][curLen-3] ||
                                alphabets[k] != LyndonWords[i][0] ||
                                LyndonWords[i].substr(1, ((curLen-2)/2)-1) != LyndonWords[i].substr((curLen-2)/2, (curLen-2)/2-1)
                            ) {
                                LyndonWords.push_back(LyndonWords[i].substr(0, (curLen-2)/2) + alphabets[j] + alphabets[k] + LyndonWords[i].substr((curLen-2)/2, (curLen-2)/2));
                                // std::cout << LyndonWords.back() << "\n";
                            }
                        }
                    }
                }
                p1 = p3;
                p2 = LyndonWords.size();
            }
            curLen++;
        }
        if (length > 2) {
            // LyndonWords.erase(LyndonWords.begin(), LyndonWords.begin() + last);
        }
    }
}

bool enumerateLyndonWords(int length, int alphabetSize, std::vector<std::string> &LyndonWords, bool include_shorter_length, int maxCnt) {
    std::string alphabets = "abcdefghijklmnopqrstuvwxyz";
    
    // To store the indices of the characters
    std::vector<int> w = {-1};

    while (w.size() > 0 && (maxCnt == 0 || LyndonWords.size() < maxCnt)) {
        int m = w.size();
        w.back() += 1;
        std::string word = "";

        if (!include_shorter_length) {
            if (m == length) {
                for (auto i : w) {
                    word += alphabets[i];
                }
            }
        } else {
            for (auto i : w) {
                word += alphabets[i];
            }
        }
        
        if (!word.empty()) {
            LyndonWords.push_back(word);
        }

        while (w.size() < length) {
            w.push_back(w[w.size() - m]);
        }

        while (w.size() && (w.back() == alphabetSize - 1)) {
            w.pop_back();
        }
    }

    return LyndonWords.size() == maxCnt;
}
