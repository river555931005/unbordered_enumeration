#pragma once
#include <string>
#include <vector>

void enumerateLyndonWords(int length, int alphabetSize, std::vector<std::string> &LyndonWords) {
    std::string alphabets = "abcdefghijklmnopqrstuvwxyz";
    
    // To store the indices of the characters
    std::vector<int> w = {-1};

    while (w.size() > 0) {
        int m = w.size();
        w.back() += 1;
        std::string word = "";

        if (m == length) {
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
}