// Included once at the end of repetition.cpp, after crossing_adaptive_impl.h.
// Uses that translation unit's private RotationCoverage, RepetitionBuckets,
// find_both_repetitions_shared_impl, cd_boundary, cc_boundary, cc_load and
// CaTimer.  Nothing here is reachable from Auto or the existing enum values.
#include "crossing_batch.h"

#include <algorithm>
#include <climits>
#include <memory>
#include <numeric>

namespace {
namespace cb = crossing_batch;

constexpr int kCbInf = INT_MAX;
// A witness whose centre interval has at most this many cells is applied to
// M directly; longer ones are painted in increasing period order (see paint).
constexpr int kCbShortSpan = 32;
// Window length from which a boundary is routed to the T/B code (see
// cb_boundary).  Uniform text has phrases of about log_sigma N symbols, so its
// windows (at most 2*previous+2*current phrase) stay well below this.
constexpr int kCbRouteWindow = cb::kRouteWindow;

#if defined(__GNUC__) || defined(__clang__)
#define CB_HOT inline __attribute__((always_inline))
#define CB_COLD __attribute__((noinline, cold))
#else
#define CB_HOT inline
#define CB_COLD
#endif

// Literal bounded comparisons; exhaustion requests the exact table fallback.
// Identical semantics to CaBudget, counting into crossing_batch::Profile.
template <bool Counters> class CbBudget {
    std::uint64_t remaining_, initial_;
    cb::Profile &p_;

  public:
    CbBudget(std::uint64_t remaining, cb::Profile &p)
        : remaining_(remaining), initial_(remaining), p_(p) {}
    ~CbBudget() {
        if constexpr (Counters) p_.counts[cb::CharacterComparisons] += initial_ - remaining_;
    }
    template <bool Backward> CB_HOT bool match(const char *a, const char *b, int limit, int &length) {
        const int allowed = static_cast<int>(std::min<std::uint64_t>(remaining_, limit));
        length = 0;
        while (length < allowed) {
            const bool equal = Backward ? a[-length] == b[-length] : a[length] == b[length];
            if (!equal) break;
            ++length;
        }
        remaining_ -= static_cast<unsigned>(length + (length < allowed));
        return length != allowed || allowed == limit;
    }
};

// Fixed anchors of a boundary: q-byte prefix of R and q-byte suffix of L.
struct CbBlocks {
    const char *L, *R;
    int a, b;
    std::uint64_t pre2 = 0, pre4 = 0, suf2 = 0, suf4 = 0;
    CbBlocks(const char *left, const char *right, int a_, int b_) : L(left), R(right), a(a_), b(b_) {
        if (a >= 2) suf2 = cc_load<2>(L + a - 2);
        if (b >= 2) pre2 = cc_load<2>(R);
        if (a >= 4) suf4 = cc_load<4>(L + a - 4);
        if (b >= 4) pre4 = cc_load<4>(R);
    }
};

// Candidate certificate.  LP compares R[j] with lp_text[j] (j < lp_limit);
// LS compares L[a-1-j] with ls_end[-1-j] (j < ls_limit).  Every rejection is
// implied by LP+LS < p for the exact clipped LP, LS of the original rules:
//   sieve4:  p >= 2q-1, LP < q and LS < q            =>  LP+LS <= 2q-2 < p.
//   T:       if exactly one near block matched, the other side is < q.  It is
//            computed exactly with at most q-1 literal comparisons (x, say),
//            and a witness then needs the matching side >= m = p-x >= p-q+1
//            >= q, i.e. at most its limit and with its q-block ending at m
//            equal.  Both tests are implied by LP+LS >= p.
// T's rare path: exactly one near block matched.  Kept out of line so the hot
// candidate loop compiles to the same shape as the sieve4 check.
template <unsigned Q, bool Counters>
CB_COLD bool cb_far_check(const CbBlocks &c, const char *lp_text, int lp_limit,
                          const char *ls_end, int ls_limit, int p, bool near_lp,
                          cb::Profile &profile) {
    bool far = false;
    if (near_lp) {
        // LS < q: exact value, at most q-1 comparisons.
        const int bound = std::min(static_cast<int>(Q) - 1, ls_limit);
        int ls = 0;
        while (ls < bound && c.L[c.a - 1 - ls] == ls_end[-1 - ls]) ++ls;
        if constexpr (Counters) profile.counts[cb::ShortSideCharacters] += ls + (ls < bound);
        const int m = p - ls;
        if (lp_limit >= m) {
            if constexpr (Counters) profile.counts[cb::FarLoads] += 2;
            far = cc_load<Q>(lp_text + m - Q) == cc_load<Q>(c.R + m - Q);
        }
    } else {
        // LP < q: exact value, at most q-1 comparisons.
        const int bound = std::min(static_cast<int>(Q) - 1, lp_limit);
        int lp = 0;
        while (lp < bound && c.R[lp] == lp_text[lp]) ++lp;
        if constexpr (Counters) profile.counts[cb::ShortSideCharacters] += lp + (lp < bound);
        const int m = p - lp;
        if (ls_limit >= m) {
            if constexpr (Counters) profile.counts[cb::FarLoads] += 2;
            far = cc_load<Q>(ls_end - m) == cc_load<Q>(c.L + c.a - m);
        }
    }
    if constexpr (Counters)
        if (!far) ++profile.counts[cb::FarRejected];
    return far;
}

// Same evaluation order as CcCertificate::check (LP block first, early
// accept); T only adds work on candidates where some near block matched.
template <unsigned Q, bool T, bool Counters>
CB_HOT bool cb_keep_q(const CbBlocks &c, const char *lp_text, int lp_limit, const char *ls_end,
                      int ls_limit, int p, cb::Profile &profile) {
    const std::uint64_t pre = Q == 2 ? c.pre2 : c.pre4, suf = Q == 2 ? c.suf2 : c.suf4;
    if (lp_limit >= static_cast<int>(Q)) {
        if constexpr (Counters) ++profile.counts[cb::NearLoads];
        if (cc_load<Q>(lp_text) == pre) {
            if constexpr (!T) return true;
            else {
                if (ls_limit >= static_cast<int>(Q)) {
                    if constexpr (Counters) ++profile.counts[cb::NearLoads];
                    if (cc_load<Q>(ls_end - Q) == suf) return true;
                }
                return cb_far_check<Q, Counters>(c, lp_text, lp_limit, ls_end, ls_limit, p, true, profile);
            }
        }
    }
    if (ls_limit >= static_cast<int>(Q)) {
        if constexpr (Counters) ++profile.counts[cb::NearLoads];
        if (cc_load<Q>(ls_end - Q) == suf) {
            if constexpr (!T) return true;
            else return cb_far_check<Q, Counters>(c, lp_text, lp_limit, ls_end, ls_limit, p, false, profile);
        }
    }
    return false;
}

template <bool T, bool Counters>
CB_HOT bool cb_keep(const CbBlocks &c, const char *lp_text, int lp_limit, const char *ls_end,
             int ls_limit, int p, cb::Profile &profile) {
    if constexpr (Counters) ++profile.counts[cb::Candidates];
    bool keep = true;
    if (p >= 7) keep = cb_keep_q<4, T, Counters>(c, lp_text, lp_limit, ls_end, ls_limit, p, profile);
    else if (p >= 3)
        keep = cb_keep_q<2, T, Counters>(c, lp_text, lp_limit, ls_end, ls_limit, p, profile);
    if constexpr (Counters) ++profile.counts[keep ? cb::ExactCandidates : cb::Rejected];
    return keep;
}

// One LZ boundary.  Window text = L R, boundary at a = |L|, global offset t.
// Left pass: i = left_begin..a-1, period p = a-i (decreasing).
// Right pass: p = 1..right_end (increasing).  Output order = original order.
//
// Batch (B).  The probe runs the right pass up to its first witness (s,e,r),
// before the left pass, and reports it only after the left pass.  Let
// [s,e] = [t-LS(r), t+r+LP(r)-1].  r is the least period of T[s..e]: any
// smaller period rho divides r (Fine-Wilf, |[s,e]| >= 2r) and would itself be
// an earlier right-crossing witness.  Hence the root T[s..s+r) is primitive
// and distinct offsets mod r give distinct rotations, so for p != 0 mod r any
// r consecutive comparisons T[x] vs T[x+p] inside [s,e] contain a mismatch.
//   Lemma B1 (right, needs LS(r) >= r): for 2r-1 <= p <= LP(r) with r!|p,
//     LP(p) < r and LS(p) < r, hence LP+LS <= 2r-2 < p: no witness.
//   Lemma B2 (right): for p = kr <= r+LP(r), LS(p) = LS(r) and
//     LP(p) = r+LP(r)-p exactly (the run's end mismatches, or the window clips
//     both identically), so the witness is (s,e,p) iff e-s+1 >= 2p.
//   Lemma B3 (left, i >= 2): for 2r-1 <= p <= LS(r)-r with r!|p: no witness.
//   Lemma B4 (left, i >= 2): for p = kr <= LS(r): ls = LS(r)-p and
//     lp = min(r+LP(r), p); witness (s, min(e,t+p-1), p) iff ls+lp >= p.
// Skip (only legal under P): every B2/B4 witness has period >= r and centre
// interval inside [s+r, e-r+1], the centres of (s,e,r), so it cannot lower
// any M[c]; it is skipped instead of emitted.
template <bool T, bool B, bool Skip, bool Counters, typename Reporter, typename Stop>
void cb_boundary(int t, std::string_view left, std::string_view right, std::string_view text,
                 int cap, CrossingWorkspace &w, Reporter &report, Stop &stop,
                 cb::Profile &profile, ca::Profile &legacy, unsigned factor,
                 int route_window = kCbRouteWindow) {
    static_assert(B || !Skip, "dominated skipping is part of B");
    const int a = static_cast<int>(left.size()), b = static_cast<int>(right.size());
    if (!cap) return;
    if constexpr (T || B) {
        // Route: T and B only pay when matches can be long, which needs a long
        // window, i.e. long LZ phrases.  Short windows take the plain sieve4
        // path.  Exactness does not depend on the route.
        if (a + b < route_window) {
            // The unchanged sieve4 boundary code itself, so short windows of
            // every T/B combination run exactly the baseline instructions.
            if constexpr (Counters) ++profile.counts[cb::ShortRouted];
            cc_boundary<4, Counters, false>(t, left, right, text, cap, w, report, stop, legacy, factor);
            return;
        }
    }
    const int left_begin = a - std::min({a, (a + b) / 2, cap});
    const int right_end = std::min({b, (a + b) / 2, cap});
    const char *L = left.data(), *R = right.data(), *X = text.data();
    const CbBlocks blocks(L, R, a, b);
    CbBudget<Counters> budget(static_cast<std::uint64_t>(factor) * (a + b), profile);
    auto keep_right = [&](int p) {
        return cb_keep<T, Counters>(blocks, R + p, b - p, X + a + p, a, p, profile);
    };
    auto keep_left = [&](int i) {
        const int p = a - i;
        return cb_keep<T, Counters>(blocks, X + i, i < 2 ? b : std::min(b, p), L + i, i, p, profile);
    };

    int probe_next = 1;
    bool have_run = false, probe_fallback = false;
    int r = 1, run_ls = 0, run_lp = 0;
    if constexpr (B) {
        for (; probe_next <= right_end; ++probe_next) {
            const int p = probe_next;
            if (!keep_right(p)) continue;
            int ls, lp;
            if (!budget.template match<true>(L + a - 1, X + a + p - 1, a, ls) ||
                !budget.template match<false>(R, R + p, b - p, lp)) {
                probe_fallback = true;
                break;
            }
            if (ls + lp >= p) {
                have_run = true;
                r = p;
                run_ls = ls;
                run_lp = lp;
                break;
            }
        }
    }
    // Batch only runs of length >= 4r: shorter runs offer at most one
    // multiple and an empty Lemma B1/B3 range, so their checks cannot pay.
    const bool batch = have_run && run_ls + r + run_lp >= 4 * r;
    if constexpr (Counters)
        if (batch) ++profile.counts[cb::BatchRuns];

    int pending_left = a, cached_lp1 = -1;
    if (probe_fallback) {
        pending_left = left_begin; // nothing reported yet; exact tables for all
    } else {
        // Legacy LP_text invariant: if LP_text[1] <= a-1 the initial Z box ends
        // within a, and for i >= 2 LP_text[i] == min(LCP(R,T[i:]), a-i).
        bool ready = true;
        if (a >= 3 && b >= a) {
            if (!budget.template match<false>(R, X + 1, a, cached_lp1) || cached_lp1 == a)
                ready = false;
        }
        if (!ready) pending_left = left_begin;
        else {
            // B, left side (periods visited in decreasing order).  Lemma B4
            // closed forms apply to multiples of r up to top_closed; Lemma B3
            // excludes every non-multiple of [seg_lo, seg_top] in one step.
            // Both stay at i >= 2 (p <= a-2).  0 is a sentinel period.
            int next_mult = 0, seg_top = 0, zone_top = 0;
            const int seg_lo = 2 * r - 1;
            auto closed_left = [&](int q) CB_COLD { // Lemma B4 for period q = kr
                const int lp = std::min(r + run_lp, q), ls = run_ls - q;
                if (ls + lp >= q) report(t - ls - q, t + lp - 1, q);
            };
            if constexpr (B) {
                if (batch) {
                    const int p_start = a - left_begin;
                    const int top_closed = std::min({run_ls, a - 2, p_start});
                    if (top_closed >= r) next_mult = (top_closed / r) * r;
                    const int top = std::min({run_ls - r, a - 2, p_start});
                    if (top >= seg_lo) seg_top = top;
                    zone_top = std::max(next_mult, seg_top);
                }
            }
            for (int i = left_begin; i < a; ++i) {
                const int p = a - i;
                if constexpr (B) if (p <= zone_top) {
                    if (p == seg_top) {
                        // Multiples here are <= top_closed and were not yet visited.
                        const int multiples = seg_top / r - (seg_lo - 1) / r;
                        if constexpr (Counters) {
                            profile.counts[cb::BatchExcluded] +=
                                static_cast<std::uint64_t>(seg_top - seg_lo + 1 - multiples);
                            profile.counts[cb::BatchClosedForm] += static_cast<std::uint64_t>(multiples);
                        }
                        if constexpr (!Skip) {
                            for (int q = next_mult; q >= seg_lo; q -= r) {
                                closed_left(q);
                                if (stop()) return;
                            }
                        }
                        next_mult = ((seg_lo - 1) / r) * r;
                        i = a - seg_lo; // next period: seg_lo - 1
                        continue;
                    }
                    if (p == next_mult) {
                        if constexpr (Counters) ++profile.counts[cb::BatchClosedForm];
                        if constexpr (!Skip) {
                            closed_left(p);
                            if (stop()) return;
                        }
                        next_mult -= r;
                        continue;
                    }
                }
                if (!keep_left(i)) continue;
                int lp, ls = 0;
                if (i == 1 && cached_lp1 >= 0) lp = cached_lp1;
                else if (!budget.template match<false>(R, X + i, i < 2 ? b : std::min(b, p), lp)) {
                    pending_left = i;
                    break;
                }
                if (lp + i < p) continue;
                if (i && !budget.template match<true>(L + a - 1, L + i - 1, i, ls)) {
                    pending_left = i;
                    break;
                }
                if (ls + lp >= p) {
                    report(t - ls - p, t + lp - 1, p);
                    if (stop()) return;
                }
            }
        }
    }
    if (pending_left != a) {
        // No right witness has been reported; resume the left side at the first
        // unfinished candidate and redo the right side from p = 1, both from the
        // original exact tables.
        if constexpr (Counters) {
            ++profile.counts[cb::LeftFallbacks];
            profile.counts[cb::TableEntries] += 2ULL * (a + b);
        }
        w.pattern.resize(b);
        KMP_LP_pattern(w.pattern, right);
        w.lp.resize(a);
        KMP_LP_text_preprocessed(w.lp, right, text, w.pattern);
        w.ls.resize(a);
        KMP_LS_pattern(w.ls, left);
        for (int i = pending_left; i < a; ++i) {
            const int ls = i ? w.ls[i - 1] : 0;
            if (ls + w.lp[i] >= a - i) {
                report(t - ls - a + i, t + w.lp[i] - 1, a - i);
                if (stop()) return;
            }
        }
        w.lp.resize(b);
        KMP_LS_text_preprocessed(w.lp, left, text, w.ls);
        for (int p = 1; p <= right_end; ++p) {
            const int lp = p == b ? 0 : w.pattern[p];
            if (w.lp[p - 1] + lp >= p) {
                report(t - w.lp[p - 1], t + p + lp - 1, p);
                if (stop()) return;
            }
        }
        return;
    }

    int pending_right = right_end + 1;
    int p = 1;
    if constexpr (B) {
        if (!have_run) p = right_end + 1; // probe finished the right pass: no witness
        else {
            report(t - run_ls, t + r + run_lp - 1, r);
            if (stop()) return;
            p = r + 1;
        }
    }
    // B, right side (increasing periods).  Lemma B2 closed forms for multiples
    // of r up to mult_hi; Lemma B1 excludes the non-multiples of
    // [seg_lo, seg_hi] in one step.  INT_MAX is a sentinel period.
    int next_mult = INT_MAX, seg_lo = INT_MAX, seg_hi = 0, zone_hi = 0;
    const int mult_hi = r + run_lp;
    auto closed_right = [&](int q) CB_COLD { // Lemma B2 for period q = kr
        if (2 * q <= run_ls + r + run_lp) report(t - run_ls, t + r + run_lp - 1, q);
    };
    if constexpr (B) {
        if (batch) {
            if (2 * r <= mult_hi) next_mult = 2 * r;
            seg_hi = std::min(run_lp, right_end);
            if (run_ls >= r && std::max(2 * r - 1, r + 1) <= seg_hi) seg_lo = std::max(2 * r - 1, r + 1);
            zone_hi = mult_hi;
        }
    }
    for (; p <= right_end; ++p) {
        if constexpr (B) if (p <= zone_hi) {
            if (p == seg_lo) {
                const int multiples = seg_hi / r - (seg_lo - 1) / r;
                if constexpr (Counters) {
                    profile.counts[cb::BatchExcluded] +=
                        static_cast<std::uint64_t>(seg_hi - seg_lo + 1 - multiples);
                    profile.counts[cb::BatchClosedForm] += static_cast<std::uint64_t>(multiples);
                }
                if constexpr (!Skip) {
                    for (int q = next_mult; q <= seg_hi; q += r) {
                        closed_right(q);
                        if (stop()) return;
                    }
                }
                next_mult = (seg_hi / r + 1) * r;
                if (next_mult > mult_hi) next_mult = INT_MAX;
                p = seg_hi; // next period: seg_hi + 1
                continue;
            }
            if (p == next_mult) {
                if constexpr (Counters) ++profile.counts[cb::BatchClosedForm];
                if constexpr (!Skip) {
                    closed_right(p);
                    if (stop()) return;
                }
                next_mult = p + r <= mult_hi ? p + r : INT_MAX;
                continue;
            }
        }
        if (!keep_right(p)) continue;
        int ls, lp;
        if (!budget.template match<true>(L + a - 1, X + a + p - 1, a, ls) ||
            !budget.template match<false>(R, R + p, b - p, lp)) {
            pending_right = p;
            break;
        }
        if (ls + lp >= p) {
            report(t - ls, t + p + lp - 1, p);
            if (stop()) return;
        }
    }
    if (pending_right <= right_end) {
        if constexpr (Counters) {
            ++profile.counts[cb::RightFallbacks];
            profile.counts[cb::TableEntries] += static_cast<std::uint64_t>(a) + 2ULL * b;
        }
        w.pattern.resize(b);
        KMP_LP_pattern(w.pattern, right);
        w.ls.resize(a);
        KMP_LS_pattern(w.ls, left);
        w.lp.resize(b);
        KMP_LS_text_preprocessed(w.lp, left, text, w.ls);
        for (int q = pending_right; q <= right_end; ++q) {
            const int lp = q == b ? 0 : w.pattern[q];
            if (w.lp[q - 1] + lp >= q) {
                report(t - w.lp[q - 1], t + q + lp - 1, q);
                if (stop()) return;
            }
        }
    }
}

// ---- P: centre-minimum representation ----------------------------------
//
// An atom (c,p) is the square T[c-p..c+p-1]; a witness (s,e,p) stands for the
// atoms c in [s+p, e-p+1].  M[c] = least p over the atoms known at c.
// The square of least half-length at c is contained in every interval that
// contains any square at c, so it alone decides (i) whether c is a bordered
// cut and (ii) whether some square at c is copied by a phrase whose source is
// [src, src+len-1]:  M[c] <= min(c-src, src+len-c).
struct CbLong {
    int lo, hi, period;
};

// Witnesses with long centre intervals, applied after the crossing pass in
// increasing period: the first long witness to reach a cell is the least, so
// a cell needs at most one write; union-find skips finished cells.
// x dominates y: no larger period and a superset of centres, so y cannot
// lower any M[c] once x is applied.
inline bool cb_dominates(const CbLong &x, const CbLong &y) {
    return x.period <= y.period && x.lo <= y.lo && y.hi <= x.hi;
}

// Append with a monotone filter against the most recent long witnesses.
// Removing a dominated witness never changes the final M (min is unchanged).
inline void cb_push_long(std::vector<CbLong> &longs, const CbLong &x, std::uint64_t *dropped) {
    if (!longs.empty() && cb_dominates(longs.back(), x)) {
        if (dropped) ++*dropped;
        return;
    }
    while (!longs.empty() && cb_dominates(x, longs.back())) {
        longs.pop_back();
        if (dropped) ++*dropped;
    }
    longs.push_back(x);
}

void cb_paint(std::vector<CbLong> &longs, std::vector<int> &M, std::uint64_t *writes) {
    if (longs.empty()) return;
    int base = INT_MAX, top = INT_MIN;
    std::uint64_t cells = 0;
    for (const auto &x : longs) {
        base = std::min(base, x.lo);
        top = std::max(top, x.hi);
        cells += static_cast<std::uint64_t>(x.hi - x.lo + 1);
    }
    if (cells <= 2ULL * (static_cast<std::uint64_t>(top - base) + 1)) {
        // Few overlapping cells: plain minimum writes, order-free, O(cells).
        std::uint64_t count = 0;
        for (const auto &x : longs)
            for (int c = x.lo; c <= x.hi; ++c)
                if (M[c] > x.period) {
                    M[c] = x.period;
                    ++count;
                }
        if (writes) *writes += count;
        return;
    }
    if (longs.size() > 1) {
        // LSD radix sort on the period (< 2^31), 2 x 16 bits; stable.
        std::vector<CbLong> buffer(longs.size());
        std::vector<std::size_t> count(65537);
        for (int shift = 0; shift < 32; shift += 16) {
            std::fill(count.begin(), count.end(), 0);
            for (const auto &x : longs) ++count[((static_cast<unsigned>(x.period) >> shift) & 0xFFFF) + 1];
            for (std::size_t k = 1; k < count.size(); ++k) count[k] += count[k - 1];
            for (const auto &x : longs)
                buffer[count[(static_cast<unsigned>(x.period) >> shift) & 0xFFFF]++] = x;
            longs.swap(buffer);
        }
    }
    std::vector<int> next(static_cast<std::size_t>(top - base) + 2);
    std::iota(next.begin(), next.end(), 0);
    auto find = [&next](int x) {
        while (next[x] != x) {
            next[x] = next[next[x]];
            x = next[x];
        }
        return x;
    };
    std::uint64_t count = 0;
    for (const auto &x : longs) {
        const int hi = x.hi - base;
        for (int c = find(x.lo - base); c <= hi; c = find(c + 1)) {
            int &cell = M[static_cast<std::size_t>(c) + base];
            if (cell > x.period) {
                cell = x.period;
                ++count;
            }
            next[c] = c + 1;
        }
    }
    if (writes) *writes += count;
}

// Kind: 0 shared, 1 demand, 2 sieve4 (legacy boundary code), 3 combo.
template <unsigned Kind, bool P, bool T, bool B, unsigned Mode>
void cb_run(std::string_view word, RotationScratch &s, cb::Profile &prof, unsigned budget) {
    static_assert(Kind == 3 || (!P && !T && !B), "legacy boundaries run without factors");
    constexpr bool Timers = Mode == cb::Timers || Mode == cb::CoreOnly;
    constexpr bool Counters = Mode == cb::Counters;
    constexpr bool Core = Mode == cb::CoreOnly;
    const int n = static_cast<int>(word.size());
    {
        CaTimer<Timers> timer(&prof.ns[cb::Reset]);
        s.reset(n);
    }
    if (!n) {
        s.indicator_.clear();
        return;
    }
    {
        CaTimer<Timers> timer(&prof.ns[cb::Doubled]);
        s.doubled.assign(word);
        s.doubled.append(word);
        s.doubled.push_back('$');
    }
    const int N = static_cast<int>(s.doubled.size());
    const int cap = n / 2;
    std::unique_ptr<RotationCoverage> coverage;
    std::vector<int> M;
    std::vector<CbLong> longs;
    if constexpr (!Core) {
        CaTimer<Timers> timer(&prof.ns[cb::Init]);
        if constexpr (P) M.assign(static_cast<std::size_t>(N), kCbInf);
        else coverage = std::make_unique<RotationCoverage>(n, s.bordered, s.next_uncovered);
    }
    std::vector<int> factors, sources;
    {
        SAParsingPhaseProfile parse;
        SA_parsing_no_lcp_stack(s.doubled, factors, sources, Timers ? &parse : nullptr);
        if constexpr (Timers) {
            prof.ns[cb::SA] += parse.suffix.sa_build_ns;
            prof.ns[cb::PostSA] += parse.factor_postprocess_ns;
        }
        if constexpr (Counters) prof.counts[cb::Factors] += factors.size();
    }
    std::unique_ptr<RepetitionBuckets> buckets;
    if constexpr (!P && !Core) {
        CaTimer<Timers> timer(&prof.ns[cb::BucketsInit]);
        buckets = std::make_unique<RepetitionBuckets>(N);
    }
    std::uint64_t sink = 0;
    auto store = [&](int start, int end, int period) {
        if constexpr (Core) {
            sink += static_cast<std::uint64_t>(start) * 3 + static_cast<std::uint64_t>(end) * 5 +
                    static_cast<std::uint64_t>(period);
        } else {
            if (period > cap) return;
            if constexpr (Counters) ++prof.counts[cb::CrossEmitted];
            if constexpr (P) {
                const int lo = start + period, hi = end - period + 1;
                if (hi - lo < kCbShortSpan) {
                    if constexpr (Counters) ++prof.counts[cb::ShortWitnesses];
                    for (int c = lo; c <= hi; ++c) {
                        if (M[c] > period) {
                            M[c] = period;
                            if constexpr (Counters) ++prof.counts[cb::CenterWrites];
                        }
                    }
                } else {
                    if constexpr (Counters) ++prof.counts[cb::LongWitnesses];
                    cb_push_long(longs, {lo, hi, period},
                                 Counters ? &prof.counts[cb::LongDominated] : nullptr);
                }
            } else {
                buckets->add(start, end, period);
                coverage->add(start, end, period);
            }
        }
    };
    auto stop = [&] {
        if constexpr (P || Core) return false;
        else return coverage->complete();
    };
    ca::Profile legacy;
    {
        CaTimer<Timers> timer(&prof.ns[cb::Crossing]);
        CrossingWorkspace w;
        const std::string_view text(s.doubled);
        for (int i = 2; i < static_cast<int>(factors.size()); ++i) {
            const int length = 2 * (factors[i - 1] - factors[i - 2]) + (factors[i] - factors[i - 1]);
            const int begin = std::max(factors[i - 1] - length + 1, 0), boundary = factors[i - 1] + 1;
            const auto left = text.substr(begin, boundary - begin);
            const auto right = text.substr(boundary, factors[i] - factors[i - 1]);
            const auto view = text.substr(begin, left.size() + right.size());
            if constexpr (Counters) {
                ++prof.counts[cb::Boundaries];
                prof.counts[cb::WindowCharacters] += left.size() + right.size();
            }
            if constexpr (Kind == 0) {
                if constexpr (Counters) prof.counts[cb::TableEntries] += 2 * (left.size() + right.size());
                find_both_repetitions_shared_impl(boundary, left, right, view, w, store, stop);
            } else if constexpr (Kind == 1) {
                cd_boundary<Counters, false>(boundary, left, right, view, cap, w, store, stop, legacy, budget);
            } else if constexpr (Kind == 2) {
                cc_boundary<4, Counters, false>(boundary, left, right, view, cap, w, store, stop, legacy, budget);
            } else if constexpr (!T && !B) {
                // c000 / c100: the unchanged sieve4 boundary code.
                cc_boundary<4, Counters, false>(boundary, left, right, view, cap, w, store, stop, legacy, budget);
            } else {
                cb_boundary<T, B, B && P, Counters>(boundary, left, right, view, cap, w, store, stop,
                                                    prof, legacy, budget);
            }
            if (stop()) break;
        }
    }
    if constexpr (Counters) {
        prof.counts[cb::CharacterComparisons] += legacy.counts[ca::CharacterComparisons];
        prof.counts[cb::LeftFallbacks] += legacy.counts[ca::LeftFallbacks];
        prof.counts[cb::RightFallbacks] += legacy.counts[ca::RightFallbacks];
        prof.counts[cb::TableEntries] += legacy.counts[ca::TableEntries];
        prof.counts[cb::Candidates] += legacy.counts[ca::Candidates];
        prof.counts[cb::Rejected] += legacy.counts[ca::RejectedCandidates];
        prof.counts[cb::ExactCandidates] += legacy.counts[ca::ExactCandidates];
        prof.counts[cb::NearLoads] += legacy.counts[ca::CertificateLoads];
    }
    if constexpr (Core) {
        // Keep the null reporter's work observable; the indicator is invalid.
        volatile std::uint64_t keep = sink;
        (void)keep;
        s.indicator_.clear();
        return;
    }
    if constexpr (P) {
        CaTimer<Timers> timer(&prof.ns[cb::Paint]);
        cb_paint(longs, M, Counters ? &prof.counts[cb::PaintWrites] : nullptr);
    }
    {
        CaTimer<Timers> timer(&prof.ns[cb::Propagation]);
        if constexpr (P) {
            // Phrases left to right, centres left to right.  The source centre
            // c < c+off, and every contribution to M[c] (crossing, or the phrase
            // containing c, which is this one or an earlier one) is already in
            // place, so each read sees its final value.
            int *cell = M.data();
            for (int i = 1; i < static_cast<int>(factors.size()); ++i) {
                const int src = sources[i];
                if (src < 0) continue;
                const int len = factors[i] - factors[i - 1];
                const int off = factors[i - 1] + 1 - src;
                const int last = src + len - 1;
                if constexpr (Counters) prof.counts[cb::PropScanned] += len > 1 ? len - 1 : 0;
                for (int c = src + 1; c <= last; ++c) {
                    const int m = cell[c];
                    // m <= c-src and m <= last+1-c, i.e. the square fits the source.
                    if (m <= c - src && m <= last + 1 - c && cell[c + off] > m) {
                        cell[c + off] = m;
                        if constexpr (Counters) ++prof.counts[cb::PropImproved];
                    }
                }
            }
        } else {
            if (!stop())
                for (int i = 1; i < static_cast<int>(factors.size()); ++i) {
                    if (sources[i] == -1) continue;
                    const int end = sources[i] + factors[i] - factors[i - 1] - 1;
                    const int offset = factors[i - 1] + 1 - sources[i];
                    for (int source = sources[i]; source < end; ++source) {
                        buckets->for_each_at(source, [&](const RepetitionNode &node) {
                            if (stop() || node.end > end) return;
                            const int start = node.start + offset, finish = node.end + offset;
                            buckets->add(start, finish, node.period);
                            coverage->add(start, finish, node.period);
                            if constexpr (Counters) ++prof.counts[cb::PropStored];
                        });
                        if (stop()) break;
                    }
                    if (stop()) break;
                }
        }
    }
    {
        CaTimer<Timers> timer(&prof.ns[cb::Finish]);
        if constexpr (P) {
            const std::size_t words = (static_cast<std::size_t>(n) + 63) / 64;
            s.indicator_.assign(words, 0);
            const int first = n / 2;
            for (int i = 0; i < n; ++i) {
                if (M[first + i] == kCbInf) {
                    int rotation = first + i;
                    if (rotation >= n) rotation -= n;
                    s.indicator_[static_cast<std::size_t>(rotation) >> 6] |= 1ULL << (rotation & 63);
                }
            }
        } else {
            coverage->finish(s.indicator_);
        }
    }
    {
        CaTimer<Timers> timer(&prof.ns[cb::Release]);
        buckets.reset();
        coverage.reset();
        std::vector<int>().swap(M);
        std::vector<CbLong>().swap(longs);
    }
}

template <unsigned Kind, bool P, bool T, bool B>
void cb_modes(std::string_view word, RotationScratch &s, cb::Profile &p, unsigned mode,
              unsigned budget) {
    switch (mode) {
    case cb::Plain: cb_run<Kind, P, T, B, cb::Plain>(word, s, p, budget); break;
    case cb::Timers: cb_run<Kind, P, T, B, cb::Timers>(word, s, p, budget); break;
    case cb::Counters: cb_run<Kind, P, T, B, cb::Counters>(word, s, p, budget); break;
    case cb::CoreOnly: cb_run<Kind, P, T, B, cb::CoreOnly>(word, s, p, budget); break;
    default: throw std::invalid_argument("crossing_batch mode");
    }
}

template <bool T, bool B, bool Skip>
void cb_boundary_dispatch(std::string_view left, std::string_view right, int cap,
                          std::vector<std::tuple<int, int, int>> &out, unsigned budget,
                          std::size_t limit, cb::Profile *profile, int route) {
    std::string text(left);
    text.append(right);
    CrossingWorkspace w;
    cb::Profile dummy;
    auto report = [&](int x, int y, int period) { out.emplace_back(x, y, period); };
    auto stop = [&] { return out.size() >= limit; };
    ca::Profile legacy;
    if (profile) {
        cb_boundary<T, B, Skip, true>(static_cast<int>(left.size()), left, right, text, cap, w,
                                      report, stop, *profile, legacy, budget, route);
        profile->counts[cb::CharacterComparisons] += legacy.counts[ca::CharacterComparisons];
        profile->counts[cb::LeftFallbacks] += legacy.counts[ca::LeftFallbacks];
        profile->counts[cb::RightFallbacks] += legacy.counts[ca::RightFallbacks];
        profile->counts[cb::Candidates] += legacy.counts[ca::Candidates];
        profile->counts[cb::Rejected] += legacy.counts[ca::RejectedCandidates];
        profile->counts[cb::ExactCandidates] += legacy.counts[ca::ExactCandidates];
    } else {
        cb_boundary<T, B, Skip, false>(static_cast<int>(left.size()), left, right, text, cap, w,
                                       report, stop, dummy, legacy, budget, route);
    }
}

// Bucket-world streams for tests: identical crossing loop and propagation to
// cb_run<.., P=false, ..>, without stop-on-complete, recording every witness.
template <unsigned Kind, bool T, bool B>
void cb_streams(std::string_view word, std::vector<std::tuple<int, int, int>> &crossing,
                std::vector<std::tuple<int, int, int>> &propagated, unsigned budget, int route) {
    const int n = static_cast<int>(word.size());
    crossing.clear();
    propagated.clear();
    if (!n) return;
    std::string doubled(word);
    doubled.append(word);
    doubled.push_back('$');
    const int cap = n / 2;
    std::vector<int> factors, sources;
    SA_parsing_no_lcp_stack(doubled, factors, sources, nullptr);
    RepetitionBuckets buckets(static_cast<int>(doubled.size()));
    auto store = [&](int start, int end, int period) {
        if (period > cap) return;
        buckets.add(start, end, period);
        crossing.emplace_back(start, end, period);
    };
    auto stop = [] { return false; };
    ca::Profile legacy;
    cb::Profile prof;
    CrossingWorkspace w;
    const std::string_view text(doubled);
    for (int i = 2; i < static_cast<int>(factors.size()); ++i) {
        const int length = 2 * (factors[i - 1] - factors[i - 2]) + (factors[i] - factors[i - 1]);
        const int begin = std::max(factors[i - 1] - length + 1, 0), boundary = factors[i - 1] + 1;
        const auto left = text.substr(begin, boundary - begin);
        const auto right = text.substr(boundary, factors[i] - factors[i - 1]);
        const auto view = text.substr(begin, left.size() + right.size());
        if constexpr (Kind == 0) find_both_repetitions_shared_impl(boundary, left, right, view, w, store, stop);
        else if constexpr (Kind == 1) cd_boundary<false, false>(boundary, left, right, view, cap, w, store, stop, legacy, budget);
        else if constexpr (Kind == 2) cc_boundary<4, false, false>(boundary, left, right, view, cap, w, store, stop, legacy, budget);
        else cb_boundary<T, B, false, false>(boundary, left, right, view, cap, w, store, stop, prof, legacy, budget, route);
    }
    for (int i = 1; i < static_cast<int>(factors.size()); ++i) {
        if (sources[i] == -1) continue;
        const int end = sources[i] + factors[i] - factors[i - 1] - 1;
        const int offset = factors[i - 1] + 1 - sources[i];
        for (int source = sources[i]; source < end; ++source) {
            buckets.for_each_at(source, [&](const RepetitionNode &node) {
                if (node.end > end) return;
                buckets.add(node.start + offset, node.end + offset, node.period);
                propagated.emplace_back(node.start + offset, node.end + offset, node.period);
            });
        }
    }
}

// P-world M array for tests (same code path as cb_run with P).
template <bool T, bool B>
void cb_center_minimum(std::string_view word, std::vector<int> &M, unsigned budget, int route) {
    const int n = static_cast<int>(word.size());
    M.clear();
    if (!n) return;
    std::string doubled(word);
    doubled.append(word);
    doubled.push_back('$');
    const int N = static_cast<int>(doubled.size()), cap = n / 2;
    M.assign(static_cast<std::size_t>(N), kCbInf);
    std::vector<CbLong> longs;
    std::vector<int> factors, sources;
    SA_parsing_no_lcp_stack(doubled, factors, sources, nullptr);
    auto store = [&](int start, int end, int period) {
        if (period > cap) return;
        const int lo = start + period, hi = end - period + 1;
        if (hi - lo < kCbShortSpan) {
            for (int c = lo; c <= hi; ++c) M[c] = std::min(M[c], period);
        } else {
            cb_push_long(longs, {lo, hi, period}, nullptr);
        }
    };
    auto stop = [] { return false; };
    cb::Profile prof;
    ca::Profile legacy;
    CrossingWorkspace w;
    const std::string_view text(doubled);
    for (int i = 2; i < static_cast<int>(factors.size()); ++i) {
        const int length = 2 * (factors[i - 1] - factors[i - 2]) + (factors[i] - factors[i - 1]);
        const int begin = std::max(factors[i - 1] - length + 1, 0), boundary = factors[i - 1] + 1;
        const auto left = text.substr(begin, boundary - begin);
        const auto right = text.substr(boundary, factors[i] - factors[i - 1]);
        const auto view = text.substr(begin, left.size() + right.size());
        if constexpr (!T && !B) cc_boundary<4, false, false>(boundary, left, right, view, cap, w, store, stop, legacy, budget);
        else cb_boundary<T, B, B, false>(boundary, left, right, view, cap, w, store, stop, prof, legacy, budget, route);
    }
    cb_paint(longs, M, nullptr);
    for (int i = 1; i < static_cast<int>(factors.size()); ++i) {
        const int src = sources[i];
        if (src < 0) continue;
        const int len = factors[i] - factors[i - 1];
        const int off = factors[i - 1] + 1 - src, last = src + len - 1;
        for (int c = src + 1; c <= last; ++c) {
            const int m = M[c];
            if (m <= c - src && m <= last + 1 - c && M[c + off] > m) M[c + off] = m;
        }
    }
}

void cb_check_word(std::string_view word, unsigned budget) {
    if (word.size() > (static_cast<std::size_t>(std::numeric_limits<int>::max()) - 2) / 4 ||
        budget > 1024)
        throw std::length_error("crossing_batch index/budget limit");
}
} // namespace

bool crossing_batch::parse_method(const std::string &name, Config &out) {
    Config c;
    if (name == "shared") c.method = Method::Shared;
    else if (name == "demand") c.method = Method::Demand;
    else if (name == "sieve4") c.method = Method::Sieve4;
    else if (name.size() == 4 && name[0] == 'c' &&
             name.find_first_not_of("01", 1) == std::string::npos) {
        c.method = Method::Combo;
        c.P = name[1] == '1';
        c.T = name[2] == '1';
        c.B = name[3] == '1';
    } else return false;
    out = c;
    return true;
}

std::string crossing_batch::method_name(const Config &c) {
    switch (c.method) {
    case Method::Shared: return "shared";
    case Method::Demand: return "demand";
    case Method::Sieve4: return "sieve4";
    case Method::Combo: break;
    }
    return std::string("c") + (c.P ? '1' : '0') + (c.T ? '1' : '0') + (c.B ? '1' : '0');
}

void crossing_batch::find(std::string_view word, const Config &c, RotationScratch &s,
                          Profile *profile, unsigned mode, unsigned budget) {
    cb_check_word(word, budget);
    Profile dummy;
    Profile &p = profile ? *profile : dummy;
    switch (c.method) {
    case Method::Shared: cb_modes<0, false, false, false>(word, s, p, mode, budget); return;
    case Method::Demand: cb_modes<1, false, false, false>(word, s, p, mode, budget); return;
    case Method::Sieve4: cb_modes<2, false, false, false>(word, s, p, mode, budget); return;
    case Method::Combo: break;
    }
    switch ((c.P ? 4 : 0) | (c.T ? 2 : 0) | (c.B ? 1 : 0)) {
    case 0: cb_modes<3, false, false, false>(word, s, p, mode, budget); break;
    case 1: cb_modes<3, false, false, true>(word, s, p, mode, budget); break;
    case 2: cb_modes<3, false, true, false>(word, s, p, mode, budget); break;
    case 3: cb_modes<3, false, true, true>(word, s, p, mode, budget); break;
    case 4: cb_modes<3, true, false, false>(word, s, p, mode, budget); break;
    case 5: cb_modes<3, true, false, true>(word, s, p, mode, budget); break;
    case 6: cb_modes<3, true, true, false>(word, s, p, mode, budget); break;
    case 7: cb_modes<3, true, true, true>(word, s, p, mode, budget); break;
    }
}

void crossing_batch::boundary_witnesses(std::string_view left, std::string_view right, int cap,
                                        bool T, bool B, bool skip,
                                        std::vector<std::tuple<int, int, int>> &out,
                                        unsigned budget, std::size_t limit, Profile *profile,
                                        int route) {
    if (left.empty() || right.empty() || cap < 0 ||
        left.size() + right.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()) ||
        budget > 1024 || (skip && !B))
        throw std::invalid_argument("crossing_batch boundary arguments");
    out.clear();
    if (!limit) return;
    const int key = (T ? 4 : 0) | (B ? 2 : 0) | (skip ? 1 : 0);
    switch (key) {
    case 0: cb_boundary_dispatch<false, false, false>(left, right, cap, out, budget, limit, profile, route); break;
    case 2: cb_boundary_dispatch<false, true, false>(left, right, cap, out, budget, limit, profile, route); break;
    case 3: cb_boundary_dispatch<false, true, true>(left, right, cap, out, budget, limit, profile, route); break;
    case 4: cb_boundary_dispatch<true, false, false>(left, right, cap, out, budget, limit, profile, route); break;
    case 6: cb_boundary_dispatch<true, true, false>(left, right, cap, out, budget, limit, profile, route); break;
    case 7: cb_boundary_dispatch<true, true, true>(left, right, cap, out, budget, limit, profile, route); break;
    }
}

void crossing_batch::witness_streams(std::string_view word, const Config &c,
                                     std::vector<std::tuple<int, int, int>> &crossing,
                                     std::vector<std::tuple<int, int, int>> &propagated,
                                     unsigned budget, int route) {
    cb_check_word(word, budget);
    switch (c.method) {
    case Method::Shared: cb_streams<0, false, false>(word, crossing, propagated, budget, route); return;
    case Method::Demand: cb_streams<1, false, false>(word, crossing, propagated, budget, route); return;
    case Method::Sieve4: cb_streams<2, false, false>(word, crossing, propagated, budget, route); return;
    case Method::Combo: break;
    }
    if (c.P) throw std::invalid_argument("witness_streams is the bucket (non-P) world");
    switch ((c.T ? 2 : 0) | (c.B ? 1 : 0)) {
    case 0: cb_streams<3, false, false>(word, crossing, propagated, budget, route); break;
    case 1: cb_streams<3, false, true>(word, crossing, propagated, budget, route); break;
    case 2: cb_streams<3, true, false>(word, crossing, propagated, budget, route); break;
    case 3: cb_streams<3, true, true>(word, crossing, propagated, budget, route); break;
    }
}

void crossing_batch::center_minimum(std::string_view word, bool T, bool B, std::vector<int> &M,
                                    unsigned budget, int route) {
    cb_check_word(word, budget);
    switch ((T ? 2 : 0) | (B ? 1 : 0)) {
    case 0: cb_center_minimum<false, false>(word, M, budget, route); break;
    case 1: cb_center_minimum<false, true>(word, M, budget, route); break;
    case 2: cb_center_minimum<true, false>(word, M, budget, route); break;
    case 3: cb_center_minimum<true, true>(word, M, budget, route); break;
    }
}
