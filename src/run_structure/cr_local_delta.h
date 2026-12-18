#pragma once
#include "circular_runs.h"
#include "third_party/ellert_fischer/runs.hpp"

#include <cstring>

// A stream borrows the generator's Lyndon word. Each call publishes the current
// bitset in place; clients may read it until the next call. No per-word copy.
namespace cr_delta {
using Word = std::string_view;
using Bits = std::vector<std::uint64_t>;
enum class Patch { Brute, EF };
enum class Output { Scan, Incremental };
enum class Parameters { Fixed, Log };

struct Plan {
    int n, t, k;
    int prefix() const { return n - t; }
    int h() const { return t + 2 * k; }
    int cuts() const { return 2 * h() + t - 1; }
    bool fits() const { return prefix() >= 2 * h(); }
};

// Smallest q with sigma^q >= n^power. No floating point rounding at exact powers.
inline int exponent(int n, int sigma, int power) {
    using Wide = unsigned __int128;
    Wide target = 1, cap = 1;
    for (int i = 0; i < power; ++i)
        target *= static_cast<unsigned>(n);
    int q = 0;
    while (cap < target) {
        cap *= static_cast<unsigned>(sigma);
        ++q;
    }
    return std::max(q, 1);
}
inline Plan plan(int n, int sigma, Parameters type) {
    if (n < 1 || n > std::numeric_limits<int>::max() / 4 || sigma < 2 || sigma > 255)
        throw std::invalid_argument("CR delta dimensions out of range");
    if (type == Parameters::Fixed)
        return {n, 8, 32};
    return {n, exponent(n, sigma, 2), exponent(n, sigma, 3)};
}

inline bool fixed_unique(Word p) {
    // The fixed-parameter CR local prototype prefilters the two 32-byte anchors.
    const char *s = p.data();
    int last = static_cast<int>(p.size()) - 32;
    auto load = [](const char *a) {
        std::uint64_t v;
        std::memcpy(&v, a, 8);
        return v;
    };
    auto a = load(s), b = load(s + last);
    for (int i = 0; i <= last; ++i) {
        auto x = load(s + i);
        if (i && x == a && !std::memcmp(s + i, s, 32))
            return false;
        if (i != last && x == b && !std::memcmp(s + i, s + last, 32))
            return false;
    }
    return true;
}

struct IgnoreBlock {
    void operator()(std::uint64_t) const {}
};

class Engine {
    friend class Hierarchy; // The layered variant shares this bitmap and its live count.
    std::vector<std::int32_t> z, diff;
    std::vector<std::uint8_t> reverse, window;
    bool valid = false, initialized = false;
    int count = 0;

    bool first_unique(const std::uint8_t *data) {
        circular_runs::detail::z_array(data, cfg.prefix(), z);
        return std::none_of(z.begin() + 1, z.end(), [&](int v) { return v >= cfg.k; });
    }
    template <Output out> void put(int j, bool good) {
        int r = j + cfg.prefix() - 2 * cfg.h();
        if (r >= cfg.n)
            r -= cfg.n;
        auto &b = scratch.indicator[r >> 6];
        std::uint64_t mask = std::uint64_t{1} << (r & 63);
        if constexpr (out == Output::Incremental)
            count += int(good) - int((b & mask) != 0);
        b = good ? b | mask : b & ~mask;
    }
    template <Patch algorithm, Output out> void repair(Word w) {
        const int m = cfg.prefix(), h = cfg.h(), t = cfg.t, length = 4 * h + t;
        // W = suffix(2h,P) + T + prefix(2h,P). EF uses two zero sentinels.
        window.resize(length + 2);
        auto *x = window.data() + 1;
        x[-1] = x[length] = 0;
        std::memcpy(x, w.data() + m - 2 * h, 2 * h + t);
        std::memcpy(x + 2 * h + t, w.data(), 2 * h);
        if constexpr (algorithm == Patch::Brute) {
            for (int j = h + 1; j < 3 * h + t; ++j) {
                bool good = true;
                for (int d = 1; d < h; ++d) {
                    if (!std::memcmp(x + j - d, x + j, d)) {
                        good = false;
                        break;
                    }
                }
                put<out>(j, good);
            }
        } else {
            diff.assign(length + 2, 0);
            // For [a,b) mark all centers [a+p,b-p], including BOTH endpoints.
            for (auto run :
                 linear_time_runs::compute_all_runs_fused(window.data(), window.size())) {
                int p = static_cast<int>(run.period);
                if (p >= h)
                    continue;
                int a = static_cast<int>(run.start) - 1, b = a + static_cast<int>(run.length);
                ++diff[a + p];
                --diff[b - p + 1];
            }
            int cover = 0;
            for (int j = 0; j < 3 * h + t; ++j) {
                cover += diff[j];
                if (j > h)
                    put<out>(j, cover == 0);
            }
        }
    }

  public:
    const Plan cfg;
    circular_runs::Scratch scratch;
    std::uint64_t fresh = 0, full = 0, fallback = 0, patches = 0;
    explicit Engine(Plan p) : cfg(p) {
        if (p.n <= 0 || p.n > std::numeric_limits<int>::max() / 4 || p.k <= 0 || p.t <= 0 ||
            p.k > std::numeric_limits<int>::max() / 16 ||
            p.t > std::numeric_limits<int>::max() / 16)
            throw std::invalid_argument("invalid patch plan");
    }
    bool certified(Word w, Parameters type) {
        if (!cfg.fits())
            return false;
        auto p = w.substr(0, cfg.prefix());
        if (type == Parameters::Fixed && cfg.k == 32)
            return fixed_unique(p);
        if (!first_unique(reinterpret_cast<const std::uint8_t *>(p.data())))
            return false;
        reverse.assign(p.rbegin(), p.rend());
        return first_unique(reverse.data());
    }
    // unchanged is the exact length of the common prefix from Duval.
    // A caller may underestimate it, causing a conservative full rebuild.
    // For tests on arbitrary positive-byte words use known_lyndon=false.
    template <Parameters params, Patch algorithm, Output out, bool known_lyndon = true,
              typename Sink = IgnoreBlock>
    int update(Word w, std::uint32_t unchanged, Sink sink = {}) {
        if (w.size() != static_cast<std::size_t>(cfg.n))
            throw std::invalid_argument("length changed");
        const bool reset =
            !initialized || !cfg.fits() || static_cast<int>(unchanged) < cfg.prefix();
        if (reset) {
            valid = certified(w, params);
            initialized = true;
            ++fresh;
        }
        const bool local = !reset && valid;
        if (local) {
            repair<algorithm, out>(w);
            ++patches;
        } else {
            ++full;
            if (!reset)
                ++fallback;
            circular_runs::detail::compute_rotations(w, scratch, nullptr, nullptr, known_lyndon);
        }
        if (!local || out == Output::Scan) {
            count = 0;
            for (auto x : scratch.indicator) {
                count += __builtin_popcountll(x);
                if constexpr (out == Output::Scan)
                    sink(x);
            }
        }
        return count;
    }
};
} // namespace cr_delta
