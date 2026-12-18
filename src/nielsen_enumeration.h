#pragma once

#include <cstring>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

// Exact-length Nielsen center insertion, streamed depth first. Reuses one
// complete character buffer per even depth instead of retaining exponentially
// many words. The visitor must consume/copy a view before returning. The native
// explicit-output benchmark copies every final n-character word to its sink.
template <typename Visitor> void enumerate_nielsen_exact(int n, int sigma, Visitor &&visitor) {
    if (n < 1 || sigma < 2 || sigma > 26)
        throw std::invalid_argument("require n >= 1 and 2 <= sigma <= 26");
    if (n == 1) {
        for (int x = 0; x < sigma; ++x) {
            const char letter = static_cast<char>('a' + x);
            visitor(std::string_view(&letter, 1));
        }
        return;
    }
    std::vector<std::string> buffers(static_cast<std::size_t>(n) + 1);
    for (int m = 2; m <= n; m += 2)
        buffers[m].resize(m);
    if (n & 1)
        buffers[n].resize(n);
    const int even_target = n & ~1;
    auto visit_even = [&](auto &&self, int m) -> void {
        const std::string &parent = buffers[m];
        const int half = m / 2;
        if (m == even_target) {
            if (!(n & 1)) {
                visitor(std::string_view(parent));
            } else {
                std::string &child = buffers[n];
                std::memcpy(child.data(), parent.data(), half);
                std::memcpy(child.data() + half + 1, parent.data() + half, half);
                for (int x = 0; x < sigma; ++x) {
                    child[half] = static_cast<char>('a' + x);
                    visitor(std::string_view(child));
                }
            }
            return;
        }
        std::string &child = buffers[m + 2];
        std::memcpy(child.data(), parent.data(), half);
        std::memcpy(child.data() + half + 2, parent.data() + half, half);
        // At most one inserted pair is forbidden. Test the invariant interiors
        // once per parent, rather than allocating substrings per child.
        const bool forbidden_pair = std::memcmp(parent.data() + 1, parent.data() + half,
                                                static_cast<std::size_t>(half - 1)) == 0;
        for (int x = 0; x < sigma; ++x) {
            child[half] = static_cast<char>('a' + x);
            for (int y = 0; y < sigma; ++y) {
                child[half + 1] = static_cast<char>('a' + y);
                if (forbidden_pair && child[half] == parent.back() &&
                    child[half + 1] == parent.front())
                    continue;
                self(self, m + 2);
            }
        }
    };
    for (int x = 0; x < sigma; ++x) {
        buffers[2][0] = static_cast<char>('a' + x);
        for (int y = 0; y < sigma; ++y) {
            if (x == y)
                continue;
            buffers[2][1] = static_cast<char>('a' + y);
            visit_even(visit_even, 2);
        }
    }
}
