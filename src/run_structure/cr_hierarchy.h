#pragma once
#include "cr_head_intervals.h"
#include "cr_local_delta.h"

namespace cr_delta {
// See benchmarks/cr_delta/hierarchical_patch.md. Input is a generator stream
// of Lyndon words. The borrowed bitmap and count are current until next update.
enum class Stage { full, head, navigate, certify, head_ef, root_ef, parent, leaf, interval };
struct NoTrace {
    void operator()(Stage, int = 0, int = 0) const {}
};

class Hierarchy {
    struct Level {
        int b;
        bool safe;
    };
    std::vector<Level> path;
    const char minimum;
    const int r;
    bool head_safe = false;

    static int threshold(int n, int sigma) {
        if (sigma < 2 || sigma > 255)
            throw std::invalid_argument("alphabet");
        return (exponent(n, sigma, 3) + 3) / 4;
    }
    bool head_ok(Word w) const {
        const int h = state.cfg.h();
        if (h < 2 * state.cfg.t || r < 1 || r >= h)
            return false;
        for (int j = 0; j < r; ++j)
            if (w[j] != minimum)
                return false;
        // Reject a second a^r starting in [r,h). Only read the fixed prefix.
        int run = 0;
        for (int j = r; j < h + r - 1; ++j) {
            run = w[j] == minimum ? run + 1 : 0;
            if (run == r)
                return false;
        }
        return true;
    }

    // Centers n-x, half-length d. The second half may cross position zero.
    // A single fixed mismatch rules out this square for the WHOLE b-group.
    static bool certify(Word w, int b, int upper) {
        const int n = static_cast<int>(w.size()), fixed = n - b;
        const char *s = w.data();
        for (int d = 2 * b; d < upper; ++d) {
            for (int x = 1; x < b + d; ++x) {
                const int c = n - x;
                // Second half before the wildcard, then its wrapped prefix.
                if (x > b && std::memcmp(s + c - d, s + c, x - b))
                    continue;
                // After wrapping, the first half is fixed up to n-b.
                if (d > x && std::memcmp(s + n - d, s, std::min(d - x, fixed - (n - d))))
                    continue;
                return false;
            }
        }
        return true;
    }

    void repair(Word w, int b) {
        const int n = state.cfg.n;
        const char *s = w.data();
        for (int x = 1; x < 3 * b; ++x) {
            const int c = n - x;
            bool good = true;
            for (int d = 1; d < 2 * b; ++d) {
                if (std::memcmp(s + c - d, s + c, std::min(x, d)))
                    continue;
                if (d > x && std::memcmp(s + n - d, s, d - x))
                    continue;
                good = false;
                break;
            }
            auto &block = state.scratch.indicator[c >> 6];
            const auto mask = std::uint64_t{1} << (c & 63);
            state.count += int(good) - int(bool(block & mask));
            block = good ? block | mask : block & ~mask;
        }
    }

    template <class Trace> void descend(Word w, Trace &trace) {
        if (!path.empty() && !path.back().safe)
            return;
        int upper = path.empty() ? state.cfg.h() : 2 * path.back().b;
        int b = path.empty() ? state.cfg.t : path.back().b / 2;
        if (!b)
            return;
        int entries = 0, failed = 0;
        for (; b; b /= 2) {
            bool ok = certify(w, b, upper);
            path.push_back({b, ok});
            ++entries;
            if (!ok) {
                failed = 1;
                break;
            }
            upper = 2 * b;
        }
        trace(Stage::certify, entries, failed);
    }

  public:
    Engine state;
    Hierarchy(Plan p, int sigma, char first, int override_r = 0)
        : minimum(first), r(override_r ? override_r : threshold(p.n, sigma)), state(p) {}
    template <class Trace = NoTrace>
    int update(Word w, std::uint32_t unchanged, Trace &&trace = Trace{}) {
        return advance<false>(w, unchanged, trace, nullptr);
    }

  private:
    friend class IntervalHierarchy;
    explicit Hierarchy(Plan p) : minimum(0), r(0), state(p) {}
    template <bool intervals, class Trace>
    int advance(Word w, std::uint32_t unchanged, Trace &trace, HeadIntervals *head) {
        const Plan &p = state.cfg;
        if (w.size() != static_cast<std::size_t>(p.n) || unchanged > w.size())
            throw std::invalid_argument("hierarchy input dimensions");
        if (!state.initialized || !p.fits() || unchanged < unsigned(p.prefix()) || !state.valid) {
            const bool reset = !state.initialized || !p.fits() || unchanged < unsigned(p.prefix());
            const int count =
                state.update<Parameters::Log, Patch::EF, Output::Incremental>(w, unchanged);
            trace(Stage::full);
            if (reset) {
                path.clear();
                if constexpr (intervals) {
                    head_safe = state.valid && p.h() >= 2 * p.t;
                    if (head_safe)
                        head->prepare(w, p);
                } else
                    head_safe = state.valid && head_ok(w);
                trace(Stage::head, int(state.valid), int(state.valid && !head_safe));
                if (head_safe)
                    descend(w, trace);
            }
            return count;
        }
        if (!head_safe) {
            int count = state.update<Parameters::Log, Patch::EF, Output::Incremental>(w, unchanged);
            trace(Stage::head_ef, p.cuts());
            return count;
        }
        const int changed = p.n - static_cast<int>(unchanged);
        while (!path.empty() && path.back().b < changed)
            path.pop_back();
        // Jump out of an invalid child without forgetting its cached failure.
        auto valid = path.size();
        if (valid && !path.back().safe)
            --valid;
        const int b = valid ? path[valid - 1].b : 0;
        trace(Stage::navigate);
        if (!b) {
            state.update<Parameters::Log, Patch::EF, Output::Incremental>(w, unchanged);
            trace(Stage::root_ef, p.cuts());
        } else {
            ++state.patches;
            if constexpr (intervals) {
                if (head->size()) {
                    const int delta = head->repair(w, state.scratch.indicator);
                    state.count += delta;
                    trace(Stage::interval, head->size(), delta);
                }
            }
            repair(w, b);
            trace(b == 1 ? Stage::leaf : Stage::parent, 3 * b - 1, b);
        }
        // Never use certificates for the NEW child on the transition into it.
        descend(w, trace);
        return state.count;
    }
};

// A separate type prevents changing head policy mid-stream. No r threshold.
class IntervalHierarchy : private Hierarchy {
    HeadIntervals head;

  public:
    using Hierarchy::state;
    explicit IntervalHierarchy(Plan p) : Hierarchy(p) {}
    template <class Trace = NoTrace>
    int update(Word w, std::uint32_t unchanged, Trace &&trace = Trace{}) {
        return advance<true>(w, unchanged, trace, &head);
    }
};
} // namespace cr_delta
