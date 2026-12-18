#pragma once
#include "cr_local_delta.h"

namespace cr_delta {
// Head-only state for one certified P. See benchmarks/cr_delta/head_crossing_intervals.md.
// Positions and centers are zero-based. The sentinel 0 is outside the input alphabet.
class HeadIntervals {
    struct Range {
        int d, upper;
    };
    std::vector<Range> ranges;
    std::vector<int> candidates;
    std::vector<std::uint8_t> text, possible;
    std::vector<std::int32_t> z, diff;
    int span = 0;

  public:
    int size() const { return static_cast<int>(candidates.size()); }
    void prepare(Word w, const Plan &p) {
        const int h = p.h();
        candidates.clear();
        ranges.clear();
        span = 0;
        const auto *s = reinterpret_cast<const std::uint8_t *>(w.data());
        circular_runs::detail::z_array(s, 2 * h, z);
        possible.assign(h, 0);
        for (int d = 2; d < h; ++d) {
            const int upper = std::min(d - 1, int(z[d]));
            // The final symbol of a Lyndon word is strictly above its first.
            if (!upper || s[d - 1] <= s[0])
                continue;
            bool used = false;
            for (int c = 1; c <= upper; ++c) {
                const int q = d - c;
                // w[n-q:n] must equal P[c:d]. Check its fixed part immediately.
                if (q > p.t && std::memcmp(s + p.n - q, s + c, q - p.t))
                    continue;
                // A proper suffix of a Lyndon word is strictly greater than
                // the prefix of the same length (a tie would be a border).
                if (z[c] >= q || s[c + z[c]] < s[z[c]])
                    continue;
                possible[c] = 1;
                used = true;
            }
            if (used)
                ranges.push_back({d, upper});
        }
        for (int c = 1; c < h; ++c) {
            if (!possible[c])
                continue;
            bool fixed = false;
            for (int d = 1; d <= c; ++d)
                if (!std::memcmp(s + c - d, s + c, d)) {
                    fixed = true;
                    break;
                }
            if (!fixed)
                candidates.push_back(c);
        }
        if (candidates.empty())
            return;
        // The largest surviving half-length suffices on both sides of zero.
        span = ranges.back().d;
        text.resize(2 * span + 1);
        text[span] = 0;
        for (int i = 0; i < span; ++i)
            text[span + 1 + i] = s[span - 1 - i];
    }

    // Only used when the tail uses a local patch. Root EF already writes both ends.
    int repair(Word w, Bits &bits) {
        if (!span)
            return 0;
        for (int i = 0; i < span; ++i)
            text[i] = static_cast<std::uint8_t>(w[w.size() - 1 - i]);
        circular_runs::detail::z_array(text.data(), 2 * span + 1, z);
        diff.assign(span + 1, 0);
        for (auto [d, upper] : ranges) {
            const int lower = std::max(1, d - int(z[2 * span + 1 - d]));
            if (lower <= upper) {
                ++diff[lower];
                --diff[upper + 1];
            }
        }
        int delta = 0, active = 0, j = 1;
        for (int c : candidates) {
            while (j <= c)
                active += diff[j++];
            auto &block = bits[c >> 6];
            const auto mask = std::uint64_t{1} << (c & 63);
            bool good = active == 0;
            delta += int(good) - int(bool(block & mask));
            block = good ? block | mask : block & ~mask;
        }
        return delta;
    }
};
} // namespace cr_delta
