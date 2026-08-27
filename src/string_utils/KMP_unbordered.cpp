#include "KMP_unbordered.h"

bool KMP_is_unbordered(const std::string &word) {
    std::vector<int> FF{0, 0};

    int n = word.size();
    for (int i = 1, j = 0; i < n; i++) {
        while (j > 0 && word[i] != word[j]) {
            j = FF[j];
        }
        if (word[i] == word[j]) {
            j++;
        }
        FF.push_back(j);
    }

    return FF.back() == 0;
}