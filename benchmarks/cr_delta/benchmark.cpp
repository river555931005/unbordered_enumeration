#include "run_structure/cr_local_delta.h"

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
static U fnv(U h, U x) {
    for (int i = 0; i < 8; ++i) {
        h ^= x & 255u;
        h *= 1099511628211ULL;
        x >>= 8;
    }
    return h;
}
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
// One callback per representative. Policy bits are log parameters, EF and incremental output.
template <int id, bool profile> void measure(int n, int sigma, unsigned seed, int wanted) {
    constexpr auto param = (id & 4) ? Parameters::Log : Parameters::Fixed;
    constexpr auto patch = (id & 2) ? Patch::EF : Patch::Brute;
    constexpr auto out = (id & 1) ? Output::Incremental : Output::Scan;
    std::string start = start_word(n, sigma, seed);
    U input = basis;
    for (unsigned char c : start)
        input = (input ^ c) * 1099511628211ULL;
    int parents = 0;
    U total = 0, digest = basis, scan = basis, changed = 0, init = 0, rebuild = 0, local = 0,
      gen = 0;
    auto begin = Clock::now();
    Engine engine(plan(n, sigma, param));
    auto last = begin;
    cr::detail::visit_lyndon_words(
        n, alphabet.substr(0, sigma), start, [&](Word word, std::uint32_t unchanged) {
            const auto old_full = engine.full;
            if constexpr (profile) {
                auto now = Clock::now();
                gen += ns(now - last);
                last = now;
            }
            auto count = engine.update<param, patch, out>(word, unchanged,
                                                          [&](U bits) { scan = fnv(scan, bits); });
            // Publish the in-place state. Prevent dead stores without traversing its contents.
            asm volatile("" : : "r"(word.data()), "r"(engine.scratch.indicator.data()) : "memory");
            if constexpr (profile) {
                auto now = Clock::now();
                (parents == 0 ? init : (engine.full != old_full ? rebuild : local)) +=
                    ns(now - last);
                last = now;
            }
            digest = (digest ^ static_cast<U>(count)) * 1099511628211ULL;
            total += count;
            changed += n - unchanged;
            return ++parents == wanted;
        });
    auto end = Clock::now();
    require(parents == wanted && total > 0, "short generator stream");
    std::cout << n << ',' << sigma << ',' << seed << ',' << id << ',' << parents << ',' << input
              << ',' << changed << ',' << engine.cfg.t << ',' << engine.cfg.k << ','
              << engine.cfg.cuts() << ',' << engine.fresh << ',' << engine.full << ','
              << engine.fallback << ',' << engine.patches << ',' << total << ',' << digest << ','
              << scan << ',' << ns(end - begin) << ',' << gen << ',' << init << ',' << rebuild
              << ',' << local << '\n';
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
    U words = 0, cuts = 0, patched = 0, fallbacks = 0;
    template <int id = 0>
    void one(std::vector<Engine> &e, Word w, unsigned prefix, const Bits &expected, int count,
             bool lyndon) {
        constexpr auto par = (id & 4) ? Parameters::Log : Parameters::Fixed;
        constexpr auto pa = (id & 2) ? Patch::EF : Patch::Brute;
        constexpr auto op = (id & 1) ? Output::Incremental : Output::Scan;
        auto &state = e[id];
        auto old = state.patches;
        auto bad = state.fallback;
        int got = lyndon ? state.update<par, pa, op>(w, prefix)
                         : state.update<par, pa, op, false>(w, prefix);
        if (got != count || state.scratch.indicator != expected) {
            std::cerr << "id " << id << " n " << w.size() << " prefix " << prefix << " instance "
                      << words << "\n";
            throw std::runtime_error("bit or count mismatch");
        }
        if (id == 7) {
            patched += state.patches - old;
            fallbacks += state.fallback - bad;
        }
        if constexpr (id < 7)
            one<id + 1>(e, w, prefix, expected, count, lyndon);
    }
    void stream(int n, int sigma, int limit, Word start, bool all, bool direct,
                Plan override_plan = {0, 0, 0}) {
        std::vector<Engine> states;
        for (int i = 0; i < 8; i++)
            states.emplace_back(
                override_plan.n ? override_plan
                                : plan(n, sigma, (i & 4) ? Parameters::Log : Parameters::Fixed));
        cr::Scratch ref;
        std::string prev;
        int seen = 0;
        auto check = [&](Word w, std::uint32_t pre) {
            if (!prev.empty()) {
                std::size_t l = 0;
                while (l < w.size() && w[l] == prev[l])
                    ++l;
                require(l == pre, "generator prefix");
            }
            prev = w;
            if (direct)
                ref.indicator = oracle(w);
            else
                cr::unbordered_rotations(w, ref);
            int cnt = 0;
            for (auto bits : ref.indicator)
                cnt += __builtin_popcountll(bits);
            one(states, w, pre, ref.indicator, cnt, !all);
            words++;
            cuts += n;
            return ++seen == limit;
        };
        if (all) {
            std::string w(n, 'a');
            int at = 0;
            for (;;) {
                check(w, at);
                at = n - 1;
                while (at >= 0 && w[at] == 'a' + sigma - 1)
                    w[at--] = 'a';
                if (at < 0)
                    break;
                ++w[at];
            }
        } else {
            cr::detail::visit_lyndon_words(n, alphabet.substr(0, sigma), start, check);
            if (limit > 0)
                require(seen == limit, "short verification stream");
        }
    }
    void test() {
        require(exponent(256, 2, 2) == 16 && exponent(81, 3, 3) == 12 && exponent(257, 2, 2) == 17,
                "log");
        for (int s : {2, 3, 4}) {
            for (int n = 1; n <= (s == 2 ? 16 : s == 3 ? 10 : 8); ++n)
                stream(n, s, 0, "a", false, true);
            // Use small anchors to exercise actual patches and failed certification exhaustively.
            for (int t : {1, 2})
                for (int k : {1, 2, 3}) {
                    int n = 3 * t + 4 * k;
                    if (n <= (s == 2 ? 16 : s == 3 ? 11 : 9))
                        stream(n, s, 0, "", true, true, {n, t, k});
                }
        }
        require(patched > 0 && fallbacks > 0, "both patch and fallback required");
        std::cout << "small incl. boundary cases: words=" << words << " cuts=" << cuts
                  << " log_EF_patches=" << patched << " fallbacks=" << fallbacks << "\n";
        U small = words;
        for (int s : {2, 3, 4, 8, 16, 26}) {
            for (int n :
                 {61, 64, 79, 96, 127, 128, 129, 150, 151, 152, 153, 191, 192, 255, 256, 257})
                stream(n, s, 24, start_word(n, s, 99817), false, true);
            for (int n : {512, 2048, 16384, 65536, 262144})
                stream(n, s, 6, start_word(n, s, 291031), false, false);
        }
        std::string bad(256, 'a');
        bad.back() = 'b';
        U before = fallbacks;
        stream(256, 3, 20, bad, false, true);
        require(fallbacks > before && words > small, "bad anchors did not exercise fallback");
        std::cout << "PASS 8 policies: words=" << words << " cuts=" << cuts
                  << " log_EF_patches=" << patched << " fallbacks=" << fallbacks << "\n";
    }
};
template <int id = 0> void choose(int method, int n, int s, unsigned seed, int b, bool profile) {
    if (method == id) {
        if (profile)
            measure<id, true>(n, s, seed, b);
        else
            measure<id, false>(n, s, seed, b);
    } else if constexpr (id < 7)
        choose<id + 1>(method, n, s, seed, b, profile);
    else
        throw std::invalid_argument("unknown method");
}
int main(int argc, char **argv) try {
    if (argc == 2 && Word(argv[1]) == "--test") {
        Tests x;
        x.test();
        return 0;
    }
    if (argc != 7)
        throw std::invalid_argument("method n sigma seed parents profile");
    int n = std::stoi(argv[2]), s = std::stoi(argv[3]), b = std::stoi(argv[5]);
    if (n < 2 || n > 100000000 || s < 2 || s > 26 || b < 1)
        throw std::invalid_argument("case bounds");
    choose(std::stoi(argv[1]), n, s, std::stoul(argv[4]), b, std::stoi(argv[6]) != 0);
    return 0;
} catch (const std::exception &e) {
    std::cerr << e.what() << "\n";
    return 1;
}
