#include "KMP_unbordered.h"

#include <cstddef>
#include <vector>

bool KMP_is_unbordered(const std::string &word) {
    if (word.empty()) {
        return true;
    }

    std::vector<int> prefix(word.size(), 0);
    for (std::size_t i = 1; i < word.size(); ++i) {
        int border = prefix[i - 1];
        while (border > 0 && word[i] != word[static_cast<std::size_t>(border)]) {
            border = prefix[static_cast<std::size_t>(border - 1)];
        }
        if (word[i] == word[static_cast<std::size_t>(border)]) {
            ++border;
        }
        prefix[i] = border;
    }

    return prefix.back() == 0;
}
