// The repository's own method, measured unmodified.
//
// Everything else in benchmarks/ links against the working tree, which by now
// carries a reusable scratch, a uint8_t coverage array, two zero-fills removed
// from KMP_LP, and an added NSS backend.  None of that is the method the paper
// is about.  This file is built instead against a checkout of the repository at
// its own commit, using only the API that commit exposes, so the numbers
// describe the shipped algorithm rather than the version this session left
// behind.
//
// It is deliberately the plain path: implicit_enumeration_single_word with the
// vectors it expects, one call per Lyndon word, exactly as an enumerator built
// on that API would do it.  At master that routine builds w w $, materialises
// every run into a vector of tuples, and marks the bordered cuts with a
// difference array; find_all_repetition there takes its text by value, so the
// copy is part of what the method costs.
//
// REPO_HAS_ALGORITHM selects the four-argument form for commits carrying the
// RepetitionAlgorithm enum; master predates it.

#include "bench_common.h"
#include "enumeration.h"

#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

namespace {

using bench::Clock;

#ifdef REPO_HAS_ALGORITHM
std::uint64_t run(const std::vector<std::string> &words, RepetitionAlgorithm algorithm,
                  std::uint64_t &accepted) {
#else
std::uint64_t run(const std::vector<std::string> &words, std::uint64_t &accepted) {
#endif
    std::uint64_t checksum = 0;
    std::uint64_t local = 0;
    for (const std::string &word : words) {
        std::vector<std::string> results;
        std::vector<std::vector<bool>> indicators;
#ifdef REPO_HAS_ALGORITHM
        implicit_enumeration_single_word(word, results, indicators, algorithm);
#else
        implicit_enumeration_single_word(word, results, indicators);
#endif
        const std::vector<bool> &indicator = indicators.back();
        for (std::size_t i = 0; i < indicator.size(); ++i) {
            if (indicator[i]) {
                ++local;
                checksum += i + 1;
            }
        }
    }
    accepted = local;
    return checksum;
}

} // namespace

int main(int argc, char **argv) {
    int sigma = 3;
    int samples = 2000;
    int repeats = 3;
    int pin_core = 2;
    std::string algorithm_name = "auto";
    std::vector<int> lengths = {16, 32, 64, 128, 256, 512};

    for (int i = 1; i + 1 < argc; i += 2) {
        const std::string key = argv[i], value = argv[i + 1];
        if (key == "--sigma")
            sigma = std::stoi(value);
        else if (key == "--samples")
            samples = std::stoi(value);
        else if (key == "--repeats")
            repeats = std::stoi(value);
        else if (key == "--pin-core")
            pin_core = std::stoi(value);
        else if (key == "--algorithm")
            algorithm_name = value;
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
            std::cerr << "usage: repo_baseline [--sigma S] [--samples M]"
                         " [--repeats R] [--pin-core C]"
                         " [--algorithm auto|lz|no_lcp|shared|main_lorentz|lyndon_tree]"
                         " [--lengths 16,32]\n";
            return 2;
        }
    }
    bench::pin_to_core(pin_core);

#ifdef REPO_HAS_ALGORITHM
    RepetitionAlgorithm algorithm = RepetitionAlgorithm::Auto;
    if (algorithm_name == "lz")
        algorithm = RepetitionAlgorithm::LzFactorization;
    else if (algorithm_name == "no_lcp")
        algorithm = RepetitionAlgorithm::LzNoLcp;
    else if (algorithm_name == "shared")
        algorithm = RepetitionAlgorithm::LzNoLcpSharedCrossing;
    else if (algorithm_name == "main_lorentz")
        algorithm = RepetitionAlgorithm::MainLorentz;
    else if (algorithm_name == "lyndon_tree")
        algorithm = RepetitionAlgorithm::LyndonTree;
#else
    (void)algorithm_name;
#endif

    std::cout << "sigma,n,words,ns_per_word,accepted_per_word,ns_per_output\n";

    for (int length : lengths) {
        std::vector<std::string> words;
        words.reserve(samples);
        for (int i = 0; i < samples; ++i) {
            words.push_back(bench::make_workload(bench::Family::Uniform, sigma, length,
                                                 401017u + static_cast<unsigned>(i) * 7919u)
                                .word);
        }

        double best = 1e300;
        std::uint64_t accepted = 0, checksum = 0;
        for (int repeat = 0; repeat < repeats + 1; ++repeat) {
            std::uint64_t local = 0;
            const auto begin = Clock::now();
#ifdef REPO_HAS_ALGORITHM
            const std::uint64_t sum = run(words, algorithm, local);
#else
            const std::uint64_t sum = run(words, local);
#endif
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
            best = std::min(best, std::chrono::duration<double, std::nano>(end - begin).count() /
                                      static_cast<double>(words.size()));
        }
        const double per_word = static_cast<double>(accepted) / static_cast<double>(words.size());
        std::cout << sigma << ',' << length << ',' << words.size() << ',' << best << ',' << per_word
                  << ',' << best / per_word << '\n';
        std::cout.flush();
    }
    return 0;
}
