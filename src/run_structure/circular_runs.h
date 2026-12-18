// Circular runs: unbordered-rotation indicator straight from the Lyndon
// structure of the circular word, on n characters instead of the doubled text.
//
// Rotation r of w (|w| = n) is bordered iff some square of half-length
// p <= n/2 is centred at r in the circular word, i.e. w[r-p..r) = w[r..r+p)
// (indices mod n).  This header computes exactly that set; see
// benchmarks/CIRCULAR_RUNS_ALGORITHM.md for the proofs.  Summary:
//   * w = v^k (k >= 2): every rotation is bordered.  Otherwise w is primitive.
//   * Every square of minimal half-length at a centre has a primitive root and
//     lies in a run (s, e, p) of the infinite word w^omega, which is finite
//     because w is primitive and p < n.
//   * For each of the two letter orders let w' be the Lyndon rotation of w
//     under that order.  The Lyndon array of w'^omega is the Lyndon array of
//     the finite word w' repeated (Lemma 1), so the Ellert-Fischer pass over
//     0 w' 0 (n+2 symbols) yields lambda[i] together with the forward/backward
//     LCEs of (i, i+lambda[i]) truncated at the sentinels.
//   * A truncated LCE is completed in O(1) from the Z array of w' (forward)
//     or of its reverse (backward) because the comparison continues at a
//     position that depends only on d = lambda[i] (Lemma 2).
//   * By the Lyndon-root theorem every run of period p is reported by some
//     i, under one of the two orders, with lambda[i] = p (Lemma 3).
// Coverage is a circular difference array: O(1) per candidate run.
//
// The pass below is adapted from Jonas Ellert's MIT-licensed
// linear_time_runs::internal::unidirectional_runs (third_party/ellert_fischer);
// only the decreasing (standard order, sentinel smallest) variant is used,
// the opposite order is obtained by complementing the alphabet.
#pragma once

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace circular_runs {

struct Scratch {
    std::vector<std::uint8_t> text;          // 0 w' 0
    std::vector<std::uint8_t> text_rev;      // reverse(w'), only if Z tables are built
    std::vector<std::uint32_t> first_edge;   // EF pass
    std::vector<std::uint64_t> edges;        // (distance, lce) packed
    std::vector<std::uint32_t> stack_j, stack_lce;
    std::vector<std::uint32_t> nss_distance, nss_rlce, nss_llce;
    std::vector<std::int32_t> z, zr;         // Z arrays of w' and reverse(w')
    std::vector<std::int32_t> diff;          // circular coverage, original coordinates
    std::vector<std::uint64_t> indicator;    // bit r = rotation r is unbordered
    std::uint64_t runs = 0, wraps = 0, wrap_chars = 0, z_tables = 0; // work counters
    long long wrap_budget = -1;              // test hook: <0 = n, 0 = build Z tables up front
};

// Valid during the generator's callback. Indices are zero-based; size is the
// next-smaller-suffix sentinel when there is no smaller nonempty suffix.
struct LyndonNssView {
    const std::uint32_t *lengths;
    std::uint32_t size;

    std::uint32_t longest_lyndon_prefix(std::uint32_t i) const { return lengths[i]; }
    std::uint32_t next_smaller_suffix(std::uint32_t i) const { return i + lengths[i]; }
};

namespace detail {

struct GeneratedNss {
    // CR uses one-based text indices, with a sentinel on each side.
    std::vector<std::uint8_t> text;
    std::vector<std::uint32_t> distance, right_lce;
};

struct PrefixNss {
    struct Unresolved {
        std::uint32_t position, period;
    };
    std::vector<Unresolved> unresolved;
    std::uint32_t length = 0;
};

// Least rotation of w under the order induced by key() (two-pointer scan,
// O(n) comparisons).  Returns -1 iff two distinct rotations are equal, i.e.
// w = v^k with k >= 2.
template <typename Key>
inline int least_rotation(std::string_view w, Key key) {
    const int n = static_cast<int>(w.size());
    const char *c = w.data();
    int i = 0, j = 1, k = 0;
    while (i < n && j < n && k < n) {
        int a = i + k, b = j + k;
        if (a >= n) a -= n;
        if (b >= n) b -= n;
        const unsigned x = key(c[a]), y = key(c[b]);
        if (x == y) {
            ++k;
            continue;
        }
        if (x > y) i += k + 1;
        else j += k + 1;
        if (i == j) ++j;
        k = 0;
    }
    if (k == n) return -1;
    return std::min(i, j);
}

inline void z_array(const std::uint8_t *s, int n, std::vector<std::int32_t> &z) {
    z.assign(n, 0);
    if (n == 0) return;
    z[0] = n;
    int l = 0, r = 0;
    for (int i = 1; i < n; ++i) {
        int v = 0;
        if (i < r) v = std::min(r - i, z[i - l]);
        while (i + v < n && s[v] == s[i + v]) ++v;
        z[i] = v;
        if (i + v > r) l = i, r = i + v;
    }
}

// Ellert-Fischer forward pass on positive symbols with a zero on each side.
// distance[i] is NSS(i) - i; right_lce[i] compares i and NSS(i) up to the sentinel.
inline void ef_forward(Scratch &s, std::uint32_t m, std::vector<std::uint32_t> &distance_out,
                       std::vector<std::uint32_t> &right_lce) {
    const std::uint8_t *text = s.text.data();
    using idx = std::uint32_t;
    auto get_rlce = [&](idx i, idx j, idx lce) {
        while (text[i + lce] == text[j + lce]) ++lce;
        return lce;
    };

    auto pack = [](idx distance, idx lce) { return static_cast<std::uint64_t>(distance) | static_cast<std::uint64_t>(lce) << 32; };
    auto dist = [](std::uint64_t e) { return static_cast<idx>(e); };
    auto elce = [](std::uint64_t e) { return static_cast<idx>(e >> 32); };

    auto &sj = s.stack_j;
    auto &sl = s.stack_lce;
    sj.clear(); sl.clear();
    sj.push_back(0); sl.push_back(0);
    sj.push_back(1); sl.push_back(0);
    s.first_edge.assign(m + 1, 0);
    auto &edges = s.edges;
    edges.clear();
    edges.reserve(2 * static_cast<std::size_t>(m));
    distance_out.resize(m);
    right_lce.resize(m);
    std::uint32_t *nd = distance_out.data(), *nr = right_lce.data();
    // Every edge of node i is an NSS edge of i-d except the last (the PSS
    // edge).  Writing every edge at emission time is equivalent to EF's
    // separate scatter pass: edges are emitted in increasing i, a PSS edge of i
    // targets a position still on the stack, and that position's NSS edge is
    // emitted later, so the last write for every position is its NSS edge.
    auto emit = [&](idx i, std::uint64_t edge) {
        edges.push_back(edge);
        const idx d = dist(edge);
        nd[i - d] = d;
        nr[i - d] = elce(edge);
    };
    s.first_edge[1] = 0;
    edges.push_back(pack(1, 0));

    idx distance = 1, rhs = 1;
    for (idx i = 2; i < m - 1; ++i) {
        s.first_edge[i] = static_cast<idx>(edges.size());
        const idx copy_from = i - distance;
        const idx stop_edge = s.first_edge[copy_from + 1];
        idx e = s.first_edge[copy_from];
        for (; e < stop_edge; ++e) {
            if (i + elce(edges[e]) < rhs) emit(i, edges[e]);
            else break;
        }
        if (e == stop_edge) {
            const idx target = i - dist(edges.back());
            while (sj.back() > target) { sj.pop_back(); sl.pop_back(); }
            sj.push_back(i); sl.push_back(elce(edges.back()));
            continue;
        }
        idx j = i - dist(edges[e]);
        idx lce = get_rlce(i, j, rhs > i ? rhs - i : 0);
        rhs = i + lce;
        distance = i - j;
        emit(i, pack(distance, lce));
        while (sj.back() > j) { sj.pop_back(); sl.pop_back(); }
        while (text[i + lce] < text[j + lce]) {
            if (sl.back() < lce) {
                lce = sl.back();
                sj.pop_back(); sl.pop_back();
                emit(i, pack(i - sj.back(), lce));
                break;
            }
            sj.pop_back(); sl.pop_back();
            j = sj.back();
            lce = get_rlce(i, j, lce);
            rhs = i + lce;
            distance = i - j;
            emit(i, pack(distance, lce));
        }
        sj.push_back(i); sl.push_back(lce);
    }
    s.first_edge[m - 1] = static_cast<idx>(edges.size());
    while (sj.back() > 0) {
        emit(m - 1, pack(m - 1 - sj.back(), 0));
        sj.pop_back(); sl.pop_back();
    }
    s.first_edge[m] = static_cast<idx>(edges.size() + 1);
}

inline bool extend_nss_edge(const std::uint8_t *text, std::uint32_t end, std::uint32_t i,
                            std::uint32_t t, std::uint32_t d, std::uint32_t &remaining,
                            GeneratedNss &nss) {
    for (; t < end; ++t) {
        if (remaining == 0)
            return false;
        --remaining;
        const auto expected = text[t - d];
        if (text[t] < expected)
            break;
        if (text[t] > expected)
            d = t - i + 1;
    }
    nss.distance[i] = d;
    nss.right_lce[i] = t - i - d;
    return true;
}

// The per-suffix extension rule follows Sawada and Ruskey, Generating Lyndon
// brackets (2003). The Lyndon prefix of length d repeats until the first mismatch. A larger
// symbol makes the whole prefix Lyndon; a smaller symbol fixes the NSS edge.
// An old edge with its mismatch in the unchanged prefix stays valid. If just
// its root fits, it still gives the period at the first changed symbol.
// Return false on budget exhaustion; ef_forward then replaces all entries.
inline bool update_generated_nss(const std::uint8_t *text, std::uint32_t n,
                                 std::uint32_t unchanged, GeneratedNss &nss) {
    nss.distance.resize(static_cast<std::size_t>(n) + 2);
    nss.right_lce.resize(static_cast<std::size_t>(n) + 2);
    const std::uint32_t end = n + 1;
    const std::uint32_t changed = unchanged + 1;
    nss.distance[1] = n;
    nss.right_lce[1] = 0;
    std::uint32_t remaining = n;
    for (std::uint32_t i = 2; i <= n; ++i) {
        std::uint32_t d = 1;
        std::uint32_t t = i + 1;
        if (i <= unchanged) {
            const std::uint32_t old_d = nss.distance[i];
            const std::uint32_t old_j = i + old_d;
            if (old_j + nss.right_lce[i] < changed)
                continue;
            if (old_j <= changed) {
                d = old_d;
                t = changed;
            }
        }
        if (!extend_nss_edge(text, end, i, t, d, remaining, nss))
            return false;
    }
    return true;
}

template <typename OnCandidate>
inline void ef_backward(Scratch &s, std::uint32_t m, const std::vector<std::uint32_t> &nd,
                        const std::vector<std::uint32_t> &nr, OnCandidate &&on) {
    using idx = std::uint32_t;
    const std::uint8_t *text = s.text.data();
    auto get_llce = [&](idx i, idx j, idx llce) {
        while (text[i - llce] == text[j - llce]) ++llce;
        return llce;
    };
    s.nss_llce.resize(m);

    s.nss_llce[m - 2] = 0;
    on(m - 2, nd[m - 2], nr[m - 2], 0u);
    idx lhs = m - 2;
    idx distance = 1;
    for (idx i = m - 3; i > 0; --i) {
        if (i > lhs + s.nss_llce[i + distance]) {
            s.nss_llce[i] = s.nss_llce[i + distance];
        } else {
            s.nss_llce[i] = get_llce(i, i + nd[i], lhs < i ? i - lhs : 0);
            lhs = i - s.nss_llce[i];
            distance = nd[i];
        }
        on(i, nd[i], nr[i], s.nss_llce[i]);
    }
}

// One letter order; q is the least rotation under it.  key maps a byte to a
// positive symbol (identity or complement); the order on keys is standard.
template <typename Key>
inline void one_order(std::string_view w, int q, Scratch &s, Key key,
                      const GeneratedNss *generated = nullptr) {
    const int n = static_cast<int>(w.size());
    if (!generated) {
        s.text.resize(static_cast<std::size_t>(n) + 2);
        s.text[0] = s.text[n + 1] = 0;
        std::uint8_t *t = s.text.data() + 1;
        for (int k = q; k < n; ++k) *t++ = static_cast<std::uint8_t>(key(w[k]));
        for (int k = 0; k < q; ++k) *t++ = static_cast<std::uint8_t>(key(w[k]));
    }
    const std::uint8_t *wp = s.text.data() + 1;
    // Wrap-around LCEs (Lemma 2) are needed only when a comparison reaches a
    // sentinel.  Each is answered by direct comparison (< d characters, since
    // w' is unbordered); once the compared characters exceed n (checked after
    // a query, so the last direct query may overshoot by O(n)), the two Z
    // arrays are built once and answer the rest.  Exact either way.
    long long budget = s.wrap_budget < 0 ? n : s.wrap_budget;
    bool tables = false;
    auto build_tables = [&] {
        z_array(wp, n, s.z);
        s.text_rev.assign(wp, wp + n);
        std::reverse(s.text_rev.begin(), s.text_rev.end());
        z_array(s.text_rev.data(), n, s.zr);
        tables = true;
        ++s.z_tables;
    };
    auto fwd = [&](int x) -> int { // LCE(w'[x..n), w')
        if (tables) return s.z[x];
        int v = 0;
        while (x + v < n && wp[v] == wp[x + v]) ++v;
        s.wrap_chars += v + 1;
        if ((budget -= v + 1) < 0) build_tables();
        return v;
    };
    auto bwd = [&](int len) -> int { // common suffix of w' and w'[0..len)
        if (tables) return s.zr[n - len];
        int v = 0;
        while (v < len && wp[n - 1 - v] == wp[len - 1 - v]) ++v;
        s.wrap_chars += v + 1;
        if ((budget -= v + 1) < 0) build_tables();
        return v;
    };
    if (budget == 0) build_tables();
    const int half = n / 2;
    const auto m = static_cast<std::uint32_t>(n) + 2;
    if (!generated)
        ef_forward(s, m, s.nss_distance, s.nss_rlce);
    const auto &nd = generated ? generated->distance : s.nss_distance;
    const auto &nr = generated ? generated->right_lce : s.nss_rlce;
    ef_backward(s, m, nd, nr,
                [&](std::uint32_t i, std::uint32_t du, std::uint32_t ru, std::uint32_t lu) {
        const int d = static_cast<int>(du);
        if (d > half) return;
        const int i0 = static_cast<int>(i) - 1; // 0-based in w'
        long long r = ru, l = lu;
        if (i0 + d == n) {
            // The root is a suffix of w': both comparisons start against the
            // end sentinel.  Forward: LCE(n-d, 0).  Backward (counting position
            // i0 itself): w'[i0] vs w'[0], then the common suffix of w'[0..i0)
            // and w', which is < i0 because w' is unbordered.
            r = fwd(n - d);
            l = wp[i0] == wp[0] ? 1 + bwd(i0) : 0;
            ++s.wraps;
        } else {
            if (i0 + d + r == n) { // forward comparison hit the end: continue at (n-d, 0)
                r += fwd(n - d);
                ++s.wraps;
            }
            if (l == i0 + 1) { // backward comparison hit the start: continue at (n-1, d-1)
                l += bwd(d);
                ++s.wraps;
            }
        }
        if (l + r <= d) return;
        ++s.runs;
        const long long length = l + r - d; // number of centres
        if (length >= n) {
            s.diff[0] += 1; s.diff[n] -= 1;
            return;
        }
        long long a = static_cast<long long>(i0) - l + 1 + d + q;
        a %= n;
        if (a < 0) a += n;
        const long long b = a + length; // exclusive
        if (b <= n) {
            s.diff[a] += 1; s.diff[b] -= 1;
        } else {
            s.diff[a] += 1; s.diff[n] -= 1;
            s.diff[0] += 1; s.diff[b - n] -= 1;
        }
    });
}

} // namespace detail

enum Phase { Init, Rotation, Order0, Order1, Finish, PhaseCount };
inline constexpr const char *phase_names[PhaseCount] = {"init", "rotation", "order0", "order1", "finish"};
struct Profile {
    std::int64_t ns[PhaseCount] = {};
};

namespace detail {
struct Stopwatch {
    Profile *p;
    std::chrono::steady_clock::time_point t;
    explicit Stopwatch(Profile *profile) : p(profile) {
        if (p) t = std::chrono::steady_clock::now();
    }
    void lap(Phase phase) { // mutually exclusive, consecutive phases
        if (!p) return;
        const auto now = std::chrono::steady_clock::now();
        p->ns[phase] += std::chrono::duration_cast<std::chrono::nanoseconds>(now - t).count();
        t = now;
    }
};
} // namespace detail

namespace detail {

inline bool prepare_generated_nss(std::string_view w, Scratch &s,
                                  std::uint32_t unchanged, GeneratedNss &generated) {
    const auto n = static_cast<std::uint32_t>(w.size());
    auto &text = generated.text;
    text.resize(static_cast<std::size_t>(n) + 2);
    text.front() = text.back() = 0;
    std::copy(w.begin() + unchanged, w.end(), text.begin() + 1 + unchanged);
    if (update_generated_nss(text.data(), n, unchanged, generated))
        return false;
    s.text.swap(text);
    ef_forward(s, n + 2, generated.distance, generated.right_lce);
    s.text.swap(text);
    return true;
}

inline void prepare_prefix_nss(std::string_view w, Scratch &s, std::uint32_t unchanged,
                               std::uint32_t tail_length, PrefixNss &prefix, GeneratedNss &nss,
                               bool &rebuilt, bool &fallback) {
    const auto n = static_cast<std::uint32_t>(w.size());
    auto &text = nss.text;
    text.resize(static_cast<std::size_t>(n) + 2);
    text.front() = text.back() = 0;
    std::copy(w.begin() + unchanged, w.end(), text.begin() + 1 + unchanged);
    const auto cut = n > tail_length ? n - tail_length : 1u;
    const auto sentinel = cut + 1;
    rebuilt = prefix.length != cut || unchanged < cut;
    fallback = false;
    if (rebuilt) {
        const auto restored = text[sentinel];
        text[sentinel] = 0;
        s.text.swap(text);
        ef_forward(s, cut + 2, nss.distance, nss.right_lce);
        s.text.swap(text);
        text[sentinel] = restored;
        prefix.length = cut;
        prefix.unresolved.clear();
        for (std::uint32_t i = 2; i <= cut; ++i) {
            const auto d = nss.distance[i];
            if (i + d + nss.right_lce[i] == sentinel)
                prefix.unresolved.push_back({i, d});
        }
        nss.distance.resize(static_cast<std::size_t>(n) + 2);
        nss.right_lce.resize(static_cast<std::size_t>(n) + 2);
    }

    // Every other prefix edge ended at a mismatch before the cut. Its NSS
    // and LCE survive any completion of this prefix, even after a fallback.
    nss.distance[1] = n;
    nss.right_lce[1] = 0;
    std::uint32_t remaining = n;
    for (const auto &edge : prefix.unresolved) {
        if (!extend_nss_edge(text.data(), n + 1, edge.position, sentinel,
                             edge.period, remaining, nss)) {
            fallback = true;
            break;
        }
    }
    for (auto i = sentinel; !fallback && i <= n; ++i) {
        fallback = !extend_nss_edge(text.data(), n + 1, i, i + 1, 1, remaining, nss);
    }
    if (fallback) {
        s.text.swap(text);
        ef_forward(s, n + 2, nss.distance, nss.right_lce);
        s.text.swap(text);
    }
}

inline void compute_rotations(std::string_view w, Scratch &s, Profile *profile,
                              GeneratedNss *generated, bool known_lyndon = false) {
    detail::Stopwatch clock(profile);
    const int n = static_cast<int>(w.size());
    s.indicator.assign((static_cast<std::size_t>(n) + 63) / 64, 0);
    s.runs = s.wraps = s.wrap_chars = s.z_tables = 0;
    if (n == 0) return;
    if (!known_lyndon) {
        for (char c : w)
            if (c == 0) throw std::invalid_argument("circular runs require a positive-byte alphabet");
    }
    if (n == 1) {
        s.indicator[0] = 1;
        return;
    }
    clock.lap(Init);
    auto ident = [](char c) { return static_cast<unsigned>(static_cast<unsigned char>(c)); };
    auto complement = [](char c) { return 256u - static_cast<unsigned char>(c); };
    const int q0 = known_lyndon ? 0 : detail::least_rotation(w, ident);
    if (q0 < 0) { // w = v^k, k >= 2: every rotation is bordered
        clock.lap(Rotation);
        return;
    }
    const int q1 = detail::least_rotation(w, complement);
    clock.lap(Rotation);
    s.diff.assign(static_cast<std::size_t>(n) + 1, 0);
    clock.lap(Init);
    if (generated) s.text.swap(generated->text);
    detail::one_order(w, q0, s, ident, generated);
    if (generated) s.text.swap(generated->text);
    clock.lap(Order0);
    detail::one_order(w, q1, s, complement);
    clock.lap(Order1);
    std::int32_t cover = 0;
    for (int r = 0; r < n; ++r) {
        cover += s.diff[r];
        if (cover == 0) s.indicator[static_cast<std::size_t>(r) >> 6] |= 1ULL << (r & 63);
    }
    clock.lap(Finish);
}

} // namespace detail

// Fills s.indicator (bit r set iff rotation r is unbordered).  `profile`
// (optional) receives exclusive phase times.
inline void unbordered_rotations(std::string_view w, Scratch &s, Profile *profile = nullptr) {
    detail::compute_rotations(w, s, profile, nullptr);
}

namespace detail {

// initial is a Lyndon word of length <= length over alphabet.
template <typename Fn>
inline void visit_lyndon_words(int length, std::string_view alphabet, std::string_view initial,
                               Fn &&fn) {
    if (length <= 0 || length > std::numeric_limits<int>::max() - 2 || alphabet.empty())
        throw std::invalid_argument("invalid Lyndon enumeration length or alphabet");
    std::array<char, 256> successor{};
    for (std::size_t i = 0; i < alphabet.size(); ++i) {
        const auto c = static_cast<unsigned char>(alphabet[i]);
        if (c == 0 || (i != 0 && static_cast<unsigned char>(alphabet[i - 1]) >= c))
            throw std::invalid_argument("alphabet must contain increasing nonzero bytes");
        if (i + 1 < alphabet.size())
            successor[c] = alphabet[i + 1];
    }
    const auto n = static_cast<std::uint32_t>(length);
    std::string word(initial);
    std::uint32_t unchanged = 0;
    while (!word.empty()) {
        const auto period = static_cast<std::uint32_t>(word.size());
        if (period == n) {
            if (fn(std::string_view(word), unchanged))
                return;
            unchanged = n;
        }
        word.resize(n);
        for (std::uint32_t i = period; i < n; ++i)
            word[i] = word[i - period];
        while (!word.empty() && word.back() == alphabet.back())
            word.pop_back();
        if (!word.empty()) {
            unchanged = std::min(unchanged, static_cast<std::uint32_t>(word.size() - 1));
            word.back() = successor[static_cast<unsigned char>(word.back())];
        }
    }
}

} // namespace detail

// Duval traversal over a strictly increasing alphabet of nonzero bytes.
// Consume the word, its forward-order NSS and s.indicator in the callback.
// The comparison budget and EF fallback bound work per emitted word to O(length)
// beyond the generator's traversal. NSS and right LCE reuse O(length) space.
// Return true from the callback to stop enumeration early.
template <typename Fn>
inline void for_each_lyndon_with_nss(int length, std::string_view alphabet, Scratch &s, Fn &&fn) {
    detail::GeneratedNss nss;
    detail::visit_lyndon_words(length, alphabet, alphabet.substr(0, 1),
                              [&](std::string_view word, std::uint32_t unchanged) {
        detail::prepare_generated_nss(word, s, unchanged, nss);
        detail::compute_rotations(word, s, nullptr, &nss, true);
        return fn(word, LyndonNssView{nss.distance.data() + 1, static_cast<std::uint32_t>(word.size())});
    });
}

inline bool is_unbordered(const Scratch &s, int r) {
    return (s.indicator[static_cast<std::size_t>(r) >> 6] >> (r & 63)) & 1ULL;
}

} // namespace circular_runs
