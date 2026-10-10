// Cost of the indicator computation per Lyndon word, in an enumeration loop.
//
// This is the quantity that decides the comparison against Nielsen: total
// enumeration time is (number of Lyndon words of length n) x (this), and the
// amortized cost per *output* word is this divided by u(n)/L(n).
//
// It has to be measured across many words with one reusable context, because
// that is how an enumerator runs.  A benchmark that times a single word can
// never show the difference between allocating per word and not.

#include "bench_common.h"
#include "enumeration.h"

#include <cstdint>
#include <cstring>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

#ifdef BENCH_ABLATE
extern int bench_ablate_level;
#endif

namespace {

using bench::Clock;

// Duval / FKM generation, streamed.  A real enumerator mutates one small
// buffer per word, so the word is always hot in L1.  Reading words back from a
// pre-built array instead adds a cold stream that the real algorithm never
// pays, and at small n that dominates everything else.
template <typename Fn> long long for_each_lyndon(int length, int sigma, long long limit, Fn &&fn) {
    std::vector<int> w = {-1};
    std::string word(length, 'a');
    long long count = 0;
    while (!w.empty() && count < limit) {
        w.back() += 1;
        const int m = static_cast<int>(w.size());
        if (m == length) {
            for (int i = 0; i < length; ++i) {
                word[i] = static_cast<char>('a' + w[i]);
            }
            fn(word);
            ++count;
        }
        while (static_cast<int>(w.size()) < length) {
            w.push_back(w[w.size() - m]);
        }
        while (!w.empty() && w.back() == sigma - 1)
            w.pop_back();
    }
    return count;
}

// Old path: a fresh doubled string, a fresh coverage, a fresh vector<bool>,
// plus a copy of the word and of the indicator, for every word.
std::uint64_t run_alloc(int n, int sigma, long long limit, RepetitionAlgorithm algorithm,
                        std::uint64_t &accepted, long long &words) {
    std::uint64_t checksum = 0;
    std::uint64_t local = 0;
    words = for_each_lyndon(n, sigma, limit, [&](const std::string &word) {
        std::vector<std::string> results;
        std::vector<std::vector<bool>> indicators;
        implicit_enumeration_single_word(word, results, indicators, algorithm);
        const std::vector<bool> &indicator = indicators.back();
        for (std::size_t i = 0; i < indicator.size(); ++i) {
            if (indicator[i]) {
                ++local;
                checksum += i + 1;
            }
        }
    });
    accepted = local;
    return checksum;
}

// New path: one context, reused for every word.
std::uint64_t run_reuse(int n, int sigma, long long limit, RepetitionAlgorithm algorithm,
                        std::uint64_t &accepted, long long &words) {
    RotationScratch scratch;
    std::uint64_t checksum = 0;
    std::uint64_t local = 0;
    words = for_each_lyndon(n, sigma, limit, [&](const std::string &word) {
        implicit_enumeration_single_word(word, scratch, algorithm);
        for (int i = 0; i < n; ++i) {
            if (scratch.is_unbordered(i)) {
                ++local;
                checksum += i + 1;
            }
        }
    });
    accepted = local;
    return checksum;
}

// Reference point: test each rotation independently with a prefix function.
// O(n^2) per word instead of O(n), but with no machinery at all.
std::uint64_t run_kmp(int n, int sigma, long long limit, std::uint64_t &accepted,
                      long long &words) {
    std::string doubled(static_cast<std::size_t>(n) * 2, 'a');
    std::vector<int> prefix(n);
    std::uint64_t checksum = 0;
    std::uint64_t local = 0;
    words = for_each_lyndon(n, sigma, limit, [&](const std::string &word) {
        std::memcpy(&doubled[0], word.data(), n);
        std::memcpy(&doubled[n], word.data(), n);
        for (int r = 0; r < n; ++r) {
            const char *s = doubled.data() + r;
            prefix[0] = 0;
            for (int i = 1; i < n; ++i) {
                int b = prefix[i - 1];
                while (b > 0 && s[i] != s[b])
                    b = prefix[b - 1];
                if (s[i] == s[b])
                    ++b;
                prefix[i] = b;
            }
            if (prefix[n - 1] == 0) {
                ++local;
                checksum += r + 1;
            }
        }
    });
    accepted = local;
    return checksum;
}

// Sampled mode: uniform Lyndon words instead of a complete Duval enumeration,
// so the same per-output cost can be measured at lengths where enumerating
// every word is impossible.  A uniform primitive word canonicalised to its
// least rotation is a uniform Lyndon word, because every primitive conjugacy
// class has exactly n distinct rotations.
//
// The estimator is the ratio of sums -- total batch time over total accepted
// rotations -- not the average of each word's own cost/output ratio.  Those
// two differ, and only the first is the quantity a real enumeration would pay.
// Samples live in one contiguous buffer, not a vector<std::string>.  A real
// enumerator writes each word into a small buffer with Duval and processes it
// hot; walking a vector of separately allocated strings instead adds a pointer
// chase to scattered heap blocks that the real algorithm never pays, and at
// these lengths that was worth about 10%.  A flat array keeps the access
// sequential and prefetchable, which is as close as sampling can get.
std::uint64_t run_sampled(const std::vector<char> &flat, int length, int count,
                          RepetitionAlgorithm algorithm, std::uint64_t &accepted) {
    RotationScratch scratch;
    std::uint64_t checksum = 0;
    std::uint64_t local = 0;
    const char *base = flat.data();
    for (int index = 0; index < count; ++index) {
        implicit_enumeration_single_word(
            std::string_view(base + static_cast<std::size_t>(index) * length,
                             static_cast<std::size_t>(length)),
            scratch, algorithm);
        for (int i = 0; i < length; ++i) {
            if (scratch.is_unbordered(i)) {
                ++local;
                checksum += i + 1;
            }
        }
    }
    accepted = local;
    return checksum;
}

// Ablation: the enumeration loop with no indicator work at all, so the rest of
// the numbers can be read net of Duval generation and the output scan.
std::uint64_t run_duval_only(int n, int sigma, long long limit, std::uint64_t &accepted,
                             long long &words) {
    std::uint64_t checksum = 0;
    std::uint64_t local = 0;
    words = for_each_lyndon(n, sigma, limit, [&](const std::string &word) {
        checksum += static_cast<unsigned char>(word[0]);
        local += static_cast<unsigned char>(word[n - 1]);
    });
    accepted = local;
    return checksum;
}

} // namespace

int main(int argc, char **argv) {
    int sigma = 3;
    long long count = 3000000; // cap on Lyndon words per length
    int repeats = 5;
    std::vector<int> lengths = {8, 10, 12, 14, 16, 18, 20, 24, 28, 32, 48, 64};
    std::string algorithm_name = "auto";
    int sample_count = 0;
    int pin_core = 2;

    for (int i = 1; i + 1 < argc; i += 2) {
        const std::string key = argv[i], value = argv[i + 1];
        if (key == "--sigma")
            sigma = std::stoi(value);
        else if (key == "--pin-core")
            pin_core = std::stoi(value);
        else if (key == "--count")
            count = std::stoll(value);
        else if (key == "--repeats")
            repeats = std::stoi(value);
        else if (key == "--algorithm")
            algorithm_name = value;
        else if (key == "--sample")
            sample_count = std::stoi(value);
        else if (key == "--lengths") {
            lengths.clear();
            std::size_t start = 0;
            while (start < value.size()) {
                std::size_t comma = value.find(',', start);
                if (comma == std::string::npos)
                    comma = value.size();
                lengths.push_back(std::stoi(value.substr(start, comma - start)));
                start = comma + 1;
            }
        } else {
            std::cerr << "usage: enum_throughput [--sigma S] [--count N]"
                         " [--repeats R] [--algorithm "
                         "auto|lz|no_lcp|master_shared|main_lorentz|lyndon_tree|nss]"
                         " [--lengths 8,16,32]\n";
            return 2;
        }
    }

    if (!bench::pin_to_core(pin_core)) {
        return 5;
    }

    if (sample_count > 0) {
        std::cout << "sigma,n,words,ns_per_word,accepted_per_word,ns_per_output\n";
        RepetitionAlgorithm sampled_algorithm = RepetitionAlgorithm::Auto;
        if (algorithm_name == "lz")
            sampled_algorithm = RepetitionAlgorithm::LzFactorization;
        else if (algorithm_name == "no_lcp")
            sampled_algorithm = RepetitionAlgorithm::LzNoLcp;
        else if (algorithm_name == "master_shared")
            sampled_algorithm = RepetitionAlgorithm::LzNoLcpSharedCrossing;
        else if (algorithm_name == "main_lorentz")
            sampled_algorithm = RepetitionAlgorithm::MainLorentz;
        else if (algorithm_name == "lyndon_tree")
            sampled_algorithm = RepetitionAlgorithm::LyndonTree;
        else if (algorithm_name == "nss")
            sampled_algorithm = RepetitionAlgorithm::NssRuns;

        for (int length : lengths) {
            std::vector<char> flat;
            flat.reserve(static_cast<std::size_t>(sample_count) * length);
            for (int i = 0; i < sample_count; ++i) {
                const std::string word =
                    bench::make_workload(bench::Family::Uniform, sigma, length,
                                         401017u + static_cast<unsigned>(i) * 7919u)
                        .word;
                flat.insert(flat.end(), word.begin(), word.end());
            }
            double best = 1e300;
            std::uint64_t accepted = 0, checksum = 0;
            for (int repeat = 0; repeat < repeats + 1; ++repeat) {
                std::uint64_t local = 0;
                const auto begin = Clock::now();
                const std::uint64_t sum =
                    run_sampled(flat, length, sample_count, sampled_algorithm, local);
                const auto end = Clock::now();
                if (repeat == 0) {
                    accepted = local;
                    checksum = sum;
                    continue;
                }
                if (local != accepted || sum != checksum) {
                    std::cerr << "nondeterministic at n=" << length << "\n";
                    return 4;
                }
                best =
                    std::min(best, std::chrono::duration<double, std::nano>(end - begin).count() /
                                       static_cast<double>(sample_count));
            }
            const double per_word =
                static_cast<double>(accepted) / static_cast<double>(sample_count);
            std::cout << sigma << ',' << length << ',' << sample_count << ',' << best << ','
                      << per_word << ',' << best / per_word << '\n';
            std::cout.flush();
        }
        return 0;
    }

    RepetitionAlgorithm algorithm = RepetitionAlgorithm::Auto;
    if (algorithm_name == "lz")
        algorithm = RepetitionAlgorithm::LzFactorization;
    else if (algorithm_name == "no_lcp")
        algorithm = RepetitionAlgorithm::LzNoLcp;
    else if (algorithm_name == "master_shared")
        algorithm = RepetitionAlgorithm::LzNoLcpSharedCrossing;
    else if (algorithm_name == "main_lorentz")
        algorithm = RepetitionAlgorithm::MainLorentz;
    else if (algorithm_name == "lyndon_tree")
        algorithm = RepetitionAlgorithm::LyndonTree;
    else if (algorithm_name == "nss")
        algorithm = RepetitionAlgorithm::NssRuns;

#ifdef BENCH_ABLATE
    // Incremental cost of each stage, found by stopping progressively earlier
    // and differencing.  Guessing at the bottleneck already cost one rewrite
    // that bought nothing.
    std::cout << "sigma,n,stage,ns_per_word\n";
    for (int length : lengths) {
        double stage[4];
        for (int level = 3; level >= 0; --level) {
            bench_ablate_level = level;
            double best = 1e300;
            for (int repeat = 0; repeat < repeats + 1; ++repeat) {
                std::uint64_t a = 0;
                long long w = 0;
                const auto begin = Clock::now();
                run_reuse(length, sigma, count, algorithm, a, w);
                const auto end = Clock::now();
                if (repeat == 0)
                    continue;
                best =
                    std::min(best, std::chrono::duration<double, std::nano>(end - begin).count() /
                                       static_cast<double>(w));
            }
            stage[level] = best;
        }
        bench_ablate_level = 0;

        double duval = 1e300;
        for (int repeat = 0; repeat < repeats; ++repeat) {
            std::uint64_t a = 0;
            long long w = 0;
            const auto begin = Clock::now();
            run_duval_only(length, sigma, count, a, w);
            const auto end = Clock::now();
            duval = std::min(duval, std::chrono::duration<double, std::nano>(end - begin).count() /
                                        static_cast<double>(w));
        }

        const char *names[5] = {"loop+duval", "doubled_text", "coverage_ctor", "repetition_search",
                                "finish"};
        const double values[5] = {duval, stage[3] - duval, stage[2] - stage[3], stage[1] - stage[2],
                                  stage[0] - stage[1]};
        for (int k = 0; k < 5; ++k) {
            std::cout << sigma << ',' << length << ',' << names[k] << ',' << values[k] << '\n';
        }
        std::cout << sigma << ',' << length << ",TOTAL," << stage[0] << '\n';
        std::cout.flush();
    }
    return 0;
#endif

    std::cout << "sigma,n,words,variant,ns_per_word,accepted_per_word,"
                 "ns_per_output\n";

    for (int length : lengths) {
        // Every variant must agree on the accepted rotation set, not just on
        // its size; the reuse path is new code and this is what checks it.
        std::uint64_t reference = 0;
        bool have_reference = false;

        for (int variant = 0; variant < 4; ++variant) {
            const char *name = variant == 0   ? "alloc"
                               : variant == 1 ? "reuse"
                               : variant == 2 ? "kmp_per_rotation"
                                              : "duval_only";
            double best = 1e300;
            std::uint64_t accepted = 0, checksum = 0;
            long long words = 0;

            for (int repeat = 0; repeat < repeats + 1; ++repeat) {
                std::uint64_t local_accepted = 0;
                long long local_words = 0;
                const auto begin = Clock::now();
                const std::uint64_t sum =
                    variant == 0
                        ? run_alloc(length, sigma, count, algorithm, local_accepted, local_words)
                    : variant == 1
                        ? run_reuse(length, sigma, count, algorithm, local_accepted, local_words)
                    : variant == 2
                        ? run_kmp(length, sigma, count, local_accepted, local_words)
                        : run_duval_only(length, sigma, count, local_accepted, local_words);
                const auto end = Clock::now();
                if (repeat == 0) {
                    checksum = sum;
                    accepted = local_accepted;
                    words = local_words;
                    continue;
                }
                if (sum != checksum || local_accepted != accepted) {
                    std::cerr << "variant " << name << " disagrees at n=" << length << "\n";
                    return 3;
                }
                const double ns = std::chrono::duration<double, std::nano>(end - begin).count();
                best = std::min(best, ns / static_cast<double>(words));
            }

            if (variant == 3) { /* different by construction */
            } else if (!have_reference) {
                reference = checksum;
                have_reference = true;
            } else if (checksum != reference) {
                std::cerr << "variant " << name
                          << " produced a different "
                             "rotation set at n="
                          << length << "\n";
                return 4;
            }

            const double per_word_outputs =
                static_cast<double>(accepted) / static_cast<double>(words);
            std::cout << sigma << ',' << length << ',' << words << ',' << name << ',' << best << ','
                      << per_word_outputs << ','
                      << (per_word_outputs > 0 ? best / per_word_outputs : 0.0) << '\n';
            std::cout.flush();
        }
    }
    return 0;
}
