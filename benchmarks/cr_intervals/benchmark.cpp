#include "run_structure/cr_hierarchy.h"

#include <array>
#include <chrono>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>
using namespace cr_delta;
namespace cr = circular_runs;
using Clock = std::chrono::steady_clock;
using U = std::uint64_t;
constexpr U basis = 1469598103934665603ULL;
constexpr Word alphabet = "abcdefghijklmnopqrstuvwxyz";
static void require(bool ok, const char *msg) {
    if (!ok)
        throw std::runtime_error(msg);
}
static std::string start_word(int n, int sigma, unsigned seed) {
    std::mt19937_64 g(seed * 6364136223846793005ULL + 1442695040888963407ULL);
    std::string w(n, 'a');
    const U b = sigma;
    for (;;) {
        for (auto &c : w) {
            unsigned __int128 x;
            do {
                x = static_cast<unsigned __int128>(g()) * b;
            } while (static_cast<U>(x) < (U(0) - b) % b);
            c = static_cast<char>('a' + static_cast<int>(x >> 64));
        }
        int q = cr::detail::least_rotation(w, [](char c) { return unsigned(c); });
        if (q < 0)
            continue;
        std::rotate(w.begin(), w.begin() + q, w.end());
        return w;
    }
}
static U ns(Clock::duration d) {
    return static_cast<U>(std::chrono::duration_cast<std::chrono::nanoseconds>(d).count());
}

struct Audit {
    U intervals = 0, head_cuts = 0, nonzero = 0;
    U full = 0, head = 0, no_head = 0, checks = 0, failed = 0, head_ef = 0, root_ef = 0;
    U parent = 0, leaf = 0, cuts = 0, width = 0;
    void operator()(Stage s, int x = 0, int y = 0) {
        switch (s) {
        case Stage::interval:
            ++intervals;
            head_cuts += x;
            cuts += x;
            nonzero += y != 0;
            break;
        case Stage::full:
            ++full;
            break;
        case Stage::head:
            head += x;
            no_head += y;
            break;
        case Stage::certify:
            checks += x;
            failed += y;
            break;
        case Stage::head_ef:
            ++head_ef;
            cuts += x;
            break;
        case Stage::root_ef:
            ++root_ef;
            cuts += x;
            break;
        case Stage::parent:
            ++parent;
            cuts += x;
            width += y;
            break;
        case Stage::leaf:
            ++leaf;
            cuts += x;
            width += y;
            break;
        default:
            break;
        }
    }
};
struct Timer : Audit {
    Clock::time_point last;
    U stage[9] = {}, first = 0, gen = 0, plain = 0;
    U tick() {
        auto now = Clock::now();
        U dt = ns(now - last);
        last = now;
        return dt;
    }
    void operator()(Stage s, int x = 0, int y = 0) {
        U dt = tick();
        if (s == Stage::full && !full)
            first = dt;
        else
            stage[int(s)] += dt;
        Audit::operator()(s, x, y);
    }
};

template <int id, bool profile> static void measure(int n, int sigma, unsigned seed, int wanted) {
    const auto start = start_word(n, sigma, seed);
    U input = basis;
    for (unsigned char c : start)
        input = (input ^ c) * 1099511628211ULL;
    int parents = 0;
    U total = 0, digest = basis, changed = 0, first_count = 0;
    Clock::time_point after_first;
    Timer clock;
    auto begin = Clock::now();
    clock.last = begin;
    auto cfg = plan(n, sigma, Parameters::Log);
    auto processor = [&]() {
        if constexpr (id == 9)
            return IntervalHierarchy(cfg);
        else if constexpr (id >= 8)
            return Hierarchy(cfg, sigma, 'a');
        else
            return Engine(cfg);
    }();
    auto &engine = [&]() -> Engine & {
        if constexpr (id >= 8)
            return processor.state;
        else
            return processor;
    }();
    cr::detail::visit_lyndon_words(n, alphabet.substr(0, sigma), start, [&](Word w, unsigned same) {
        if constexpr (profile)
            clock.gen += clock.tick();
        int cnt;
        if constexpr (id >= 8) {
            if constexpr (profile)
                cnt = processor.update(w, same, clock);
            else
                cnt = processor.update(w, same);
        } else {
            auto full = engine.full;
            constexpr Patch kind = id == 5 ? Patch::Brute : Patch::EF;
            cnt = engine.template update<Parameters::Log, kind, Output::Incremental>(w, same);
            if constexpr (profile) {
                if (engine.full != full)
                    clock(Stage::full);
                else {
                    clock.plain += clock.tick();
                    clock.cuts += cfg.cuts();
                }
            }
        }
        asm volatile("" : : "r"(w.data()), "r"(engine.scratch.indicator.data()) : "memory");
        digest = (digest ^ static_cast<U>(cnt)) * 1099511628211ULL;
        total += cnt;
        changed += n - same;
        if (parents == 0) {
            first_count = cnt;
            after_first = Clock::now();
        }
        return ++parents == wanted;
    });
    auto end = Clock::now();
    require(parents == wanted && total > 0, "short generator stream");
    if constexpr (profile) {
        require(clock.full == engine.full, "wrong stage counts");
        if constexpr (id >= 8)
            require(clock.head_ef + clock.root_ef + clock.parent + clock.leaf == engine.patches,
                    "lost patch");
    }
    std::cout << n << ',' << sigma << ',' << seed << ',' << id << ',' << parents << ',' << input
              << ',' << changed << ',' << cfg.t << ',' << cfg.k << ',' << engine.fresh << ','
              << engine.full << ',' << engine.fallback << ',' << engine.patches << ',' << total
              << ',' << digest << ',' << first_count << ',' << ns(end - after_first) << ','
              << ns(end - begin) << ',' << clock.gen << ',' << clock.first << ',' << clock.plain;
    for (U x : clock.stage)
        std::cout << ',' << x;
    std::cout << ',' << clock.head << ',' << clock.no_head << ',' << clock.checks << ','
              << clock.failed << ',' << clock.head_ef << ',' << clock.root_ef << ',' << clock.parent
              << ',' << clock.leaf << ',' << clock.cuts << ',' << clock.width << ','
              << clock.intervals << ',' << clock.head_cuts << ',' << clock.nonzero << '\n';
}

static Bits oracle(Word w) {
    int n = static_cast<int>(w.size());
    std::string x = std::string(w) + std::string(w);
    Bits u((n + 63) / 64, 0);
    for (int i = 0; i < n; ++i) {
        bool good = true;
        for (int d = 1; d < n; ++d)
            if (x.compare(i, d, x, i + n - d, d) == 0) {
                good = false;
                break;
            }
        if (good)
            u[i / 64] |= U(1) << (i % 64);
    }
    return u;
}
struct Tests {
    U words = 0, cuts = 0, direct_words = 0, guarded = 0, forced = 0, fresh = 0, bad = 0;
    Audit all, interval_trace;
    void stream(int n, int sigma, int limit, Word start, bool direct, int t = 0, int k = 0,
                int r = 0) {
        const Plan p = t ? Plan{n, t, k} : plan(n, sigma, Parameters::Log);
        Hierarchy h(p, sigma, 'a', r);
        IntervalHierarchy hi(p);
        Engine brute(p), ef(p);
        cr::Scratch ref;
        std::string prev;
        int seen = 0;
        cr::detail::visit_lyndon_words(
            n, alphabet.substr(0, sigma), start, [&](Word w, unsigned pre) {
                if (seen) {
                    unsigned l = 0;
                    while (l < w.size() && w[l] == prev[l])
                        ++l;
                    require(l == pre, "generator LCP");
                }
                prev = w;
                if (direct) {
                    ref.indicator = oracle(w);
                    ++direct_words;
                } else
                    cr::unbordered_rotations(w, ref);
                int cnt = 0;
                for (auto bits : ref.indicator)
                    cnt += __builtin_popcountll(bits);
                auto check = [&](int got, Engine &e, const char *name) {
                    if (cnt != got || e.scratch.indicator != ref.indicator) {
                        std::cerr << name << " n=" << n << " s=" << sigma << " idx=" << seen
                                  << " prefix=" << pre << " t=" << p.t << " k=" << p.k << "\n";
                        throw std::runtime_error("indicator mismatch");
                    }
                };
                check(brute.update<Parameters::Log, Patch::Brute, Output::Incremental>(w, pre),
                      brute, "brute");
                check(ef.update<Parameters::Log, Patch::EF, Output::Incremental>(w, pre), ef, "ef");
                auto before = all.checks;
                check(h.update(w, pre, all), h.state, "hierarchy");
                check(hi.update(w, pre, interval_trace), hi.state, "intervals");
                guarded += all.checks != before;
                if (t && seen && n - pre > 1 && n - pre <= unsigned(t))
                    ++forced;
                ++words;
                cuts += n;
                return ++seen == limit;
            });
        if (limit)
            require(seen == limit, "short test stream");
        fresh += h.state.fresh;
        bad += h.state.fallback;
    }
    void test() {
        for (int s : {2, 3, 4}) {
            for (int n = 1; n <= (s == 2 ? 16 : s == 3 ? 10 : 8); ++n)
                stream(n, s, 0, "a", true);
            // Smaller t,k,r make certificates and group changes exhaustible.
            for (int t : {1, 2}) {
                int n = 3 * t + 4;
                if (s == 4 && n > 9)
                    continue;
                stream(n, s, 0, "a", true, t, 1, 1);
            }
        }
        stream(18, 2, 0, "a", true, 2, 3, 2);
        stream(20, 2, 0, "a", true, 4, 2, 2);
        std::cout << "exhaustive words=" << words << " cuts=" << cuts << "\n";
        for (int s : {2, 3, 4, 8, 16, 26}) {
            for (int n : {27, 31, 37, 61, 63, 64, 65, 96, 127, 128, 129, 191, 192, 255, 256, 257})
                stream(n, s, 16, start_word(n, s, 99817), true);
            for (int n : {41, 64, 83}) {
                stream(n, s, 240, start_word(n, s, 291032), true, 5, 5, 2);
                stream(n, s, 320, start_word(n, s, 291035), true, 4, 6, 1);
            }
            for (unsigned seed : {291031, 291034, 291038}) {
                for (int n : {256, 512, 1024, 4096, 16384, 65536, 262144})
                    stream(n, s,
                           n <= 1024   ? 160
                           : n <= 4096 ? 40
                                       : 5,
                           start_word(n, s, seed), false);
            }
        }
        std::string w(256, 'a');
        w.back() = 'b';
        stream(256, 3, 100, w, true);
        for (int s : {2, 3, 8})
            stream(512, s, 4096, start_word(512, s, 291037), false);
        require(bad && forced && guarded && all.failed && all.head_ef && all.leaf && all.parent,
                "missing path coverage");
        std::cout << "fresh=" << fresh << " bad=" << bad << " child_changes=" << forced
                  << " checks=" << all.checks << " fails=" << all.failed
                  << " head_EF=" << all.head_ef << " root_EF=" << all.root_ef
                  << " parent=" << all.parent << " leaf=" << all.leaf << "\n";
        std::cout << "interval updates=" << interval_trace.intervals
                  << " head_cuts=" << interval_trace.head_cuts
                  << " nonzero=" << interval_trace.nonzero << " rootEF=" << interval_trace.root_ef
                  << "\n";
        require(interval_trace.intervals && interval_trace.nonzero && interval_trace.leaf &&
                    interval_trace.root_ef,
                "interval coverage");
        std::cout << "PASS 4 variants words=" << words << " cuts=" << cuts
                  << " direct_words=" << direct_words << "\n";
    }
};
#ifndef CR_HIERARCHY_CHECK_STREAMS
int main(int argc, char **argv) try {
    if (argc == 2 && Word(argv[1]) == "--test") {
        Tests t;
        t.test();
        return 0;
    }
    if (argc != 7)
        throw std::invalid_argument("policy n sigma seed parents profile");
    int method = std::stoi(argv[1]), n = std::stoi(argv[2]), s = std::stoi(argv[3]);
    unsigned seed = std::stoul(argv[4]);
    int b = std::stoi(argv[5]);
    if (n < 2 || n > 100000000 || s < 2 || s > 26 || b < 1)
        throw std::invalid_argument("case bounds");
    auto run = [&](auto id) {
        if (std::stoi(argv[6]))
            measure<decltype(id)::value, true>(n, s, seed, b);
        else
            measure<decltype(id)::value, false>(n, s, seed, b);
    };
    if (method == 5)
        run(std::integral_constant<int, 5>{});
    else if (method == 7)
        run(std::integral_constant<int, 7>{});
    else if (method == 8)
        run(std::integral_constant<int, 8>{});
    else if (method == 9)
        run(std::integral_constant<int, 9>{});
    else
        throw std::invalid_argument("policy");
} catch (const std::exception &ex) {
    std::cerr << ex.what() << "\n";
    return 1;
}
#endif
