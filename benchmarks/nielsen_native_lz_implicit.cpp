// Compare native Nielsen explicit output with implicit LZ output.
//
// The Nielsen task is native center insertion: every accepted child is built
// as a complete std::string and retained in the level buffer.  The LZ tasks
// compute the complete rotation indicator, but record only accepted rotation
// indices in a checksum.  Thus the output model is deliberately asymmetric:
// it measures the comparison requested for an application that can consume
// an implicit LZ representation while Nielsen still emits strings.
//
// The Original build is compiled against the 6195eca source snapshot with
// ORIGINAL_BACKEND.  The optimized build exposes master_shared, which is the
// no-LCP + shared-boundary-crossing implementation.

#include "bench_common.h"
#include "enumeration.h"
#include "string_utils/KMP_unbordered.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using bench::Clock;

struct TimedResult {
    std::uint64_t outputs = 0;
    std::uint64_t checksum = bench::kFnvOffset;
    double best_ns = 0.0;
};

std::string random_word(int length, int sigma, std::mt19937_64 &generator) {
    std::uniform_int_distribution<int> letter(0, sigma - 1);
    std::string word(length, 'a');
    for (char &value : word)
        value = static_cast<char>('a' + letter(generator));
    return word;
}

std::string sample_unbordered(int length, int sigma, std::mt19937_64 &generator) {
    for (;;) {
        std::string word = random_word(length, sigma, generator);
        if (KMP_is_unbordered(word))
            return word;
    }
}

std::vector<std::string> make_lz_parents(int length, int sigma, int samples,
                                          unsigned seed) {
    std::vector<std::string> parents;
    parents.reserve(static_cast<std::size_t>(samples));
    for (int index = 0; index < samples; ++index) {
        // make_workload also rejects proper powers and canonicalizes to a
        // Lyndon representative, matching the enumeration-loop workload.
        parents.push_back(
            bench::make_workload(bench::Family::Uniform, sigma, length,
                                 seed + static_cast<unsigned>(index) * 7919u)
                .word);
    }
    return parents;
}

std::vector<std::string> make_nielsen_parents(int length, int sigma, int samples,
                                               unsigned seed) {
    const int parent_length = length - 2;
    if (parent_length < 2)
        throw std::runtime_error("target length must be at least 4");

    std::mt19937_64 generator(static_cast<std::uint64_t>(seed) * 6364136223846793005ULL +
                              1442695040888963407ULL);
    std::vector<std::string> parents;
    parents.reserve(static_cast<std::size_t>(samples));
    for (int index = 0; index < samples; ++index)
        parents.push_back(sample_unbordered(parent_length, sigma, generator));
    return parents;
}

void consume_explicit(const std::string &word, std::uint64_t &checksum) {
    checksum = bench::hash_u64(checksum, static_cast<std::uint64_t>(word.size()));
    checksum = bench::hash_u64(checksum, static_cast<unsigned char>(word.front()));
    checksum = bench::hash_u64(checksum,
                               static_cast<unsigned char>(word[word.size() / 2]));
    checksum = bench::hash_u64(checksum, static_cast<unsigned char>(word.back()));
}

TimedResult run_nielsen_once(const std::vector<std::string> &parents, int sigma, int length) {
    TimedResult result;
    // Native Nielsen keeps the generated level.  Reserving the exact upper
    // bound avoids allocator noise while preserving the explicit-output
    // memory traffic and string construction inside the timed operation.
    std::vector<std::string> level;
    level.reserve(parents.size() * static_cast<std::size_t>(sigma) * sigma);

    const auto begin = Clock::now();
    for (const std::string &parent : parents) {
        const int parent_length = static_cast<int>(parent.size());
        const int half = parent_length / 2;
        for (int first_index = 0; first_index < sigma; ++first_index) {
            for (int second_index = 0; second_index < sigma; ++second_index) {
                const char first = static_cast<char>('a' + first_index);
                const char second = static_cast<char>('a' + second_index);
                // This is the native Nielsen even-level condition, including
                // the substrings used by the shipped implementation.
                if (first != parent[parent_length - 1] || second != parent[0] ||
                    parent.substr(1, half - 1) != parent.substr(half, half - 1)) {
                    std::string child = parent.substr(0, half);
                    child.push_back(first);
                    child.push_back(second);
                    child += parent.substr(half, half);
                    consume_explicit(child, result.checksum);
                    level.push_back(std::move(child));
                    ++result.outputs;
                }
            }
        }
    }
    const auto end = Clock::now();
    result.best_ns = std::chrono::duration<double, std::nano>(end - begin).count();
    (void)length;
    return result;
}

TimedResult run_lz_once(const std::vector<std::string> &parents,
                        const std::string &method) {
    TimedResult result;

#ifdef ORIGINAL_BACKEND
    if (method != "master_original")
        throw std::runtime_error("Original binary only supports master_original");
#else
    if (method != "master_shared")
        throw std::runtime_error("optimized binary only supports master_shared");
    RotationScratch scratch;
#endif

    const auto begin = Clock::now();
    for (const std::string &word : parents) {
#ifdef ORIGINAL_BACKEND
        std::vector<std::string> ignored_results;
        std::vector<std::vector<bool>> indicators;
        implicit_enumeration_single_word(word, ignored_results, indicators);
        const std::vector<bool> &indicator = indicators.back();
        for (std::size_t rotation = 0; rotation < indicator.size(); ++rotation) {
            if (indicator[rotation]) {
                result.checksum =
                    bench::hash_u64(result.checksum, static_cast<std::uint64_t>(rotation));
                ++result.outputs;
            }
        }
#else
        implicit_enumeration_single_word(std::string_view(word), scratch,
                                         RepetitionAlgorithm::LzNoLcpSharedCrossing);
        for (int rotation = 0; rotation < static_cast<int>(word.size()); ++rotation) {
            if (scratch.is_unbordered(rotation)) {
                result.checksum =
                    bench::hash_u64(result.checksum, static_cast<std::uint64_t>(rotation));
                ++result.outputs;
            }
        }
#endif
    }
    const auto end = Clock::now();
    result.best_ns = std::chrono::duration<double, std::nano>(end - begin).count();
    return result;
}

TimedResult measure(const std::vector<std::string> &parents, int sigma, int length,
                    const std::string &method, int repeats) {
    TimedResult reference;
    double best = 1e300;
    for (int repeat = 0; repeat <= repeats; ++repeat) {
        TimedResult current = method == "nielsen"
                                   ? run_nielsen_once(parents, sigma, length)
                                   : run_lz_once(parents, method);
        if (repeat == 0) {
            reference.outputs = current.outputs;
            reference.checksum = current.checksum;
        } else {
            if (current.outputs != reference.outputs || current.checksum != reference.checksum)
                throw std::runtime_error("nondeterministic output count or checksum");
            best = std::min(best, current.best_ns);
        }
    }
    reference.best_ns = best;
    return reference;
}

} // namespace

int main(int argc, char **argv) {
    int length = 512;
    int sigma = 3;
    int samples = 500;
    int repeats = 5;
    int pin_core = 2;
    unsigned seed = 104729u;
    std::string method = "nielsen";

    for (int index = 1; index + 1 < argc; index += 2) {
        const std::string key = argv[index];
        const std::string value = argv[index + 1];
        if (key == "--n")
            length = std::stoi(value);
        else if (key == "--sigma")
            sigma = std::stoi(value);
        else if (key == "--samples")
            samples = std::stoi(value);
        else if (key == "--repeats")
            repeats = std::stoi(value);
        else if (key == "--pin-core")
            pin_core = std::stoi(value);
        else if (key == "--seed")
            seed = static_cast<unsigned>(std::stoul(value));
        else if (key == "--method")
            method = value;
        else {
            std::cerr << "usage: nielsen_native_lz_implicit"
                         " [--method nielsen|master_shared|master_original]"
                         " [--n N] [--sigma S] [--samples M] [--repeats R]"
                         " [--seed S] [--pin-core C]\n";
            return 2;
        }
    }

    if (length < 4 || (length % 2) != 0 || sigma < 2 || sigma > 52 || samples <= 0 ||
        repeats <= 0 || method.empty()) {
        std::cerr << "N must be even and >= 4; sigma >= 2; samples and repeats positive\n";
        return 2;
    }
#ifdef ORIGINAL_BACKEND
    if (method != "nielsen" && method != "master_original") {
        std::cerr << "Original build methods: nielsen, master_original\n";
        return 2;
    }
#else
    if (method != "nielsen" && method != "master_shared") {
        std::cerr << "optimized build methods: nielsen, master_shared\n";
        return 2;
    }
#endif

    if (!bench::pin_to_core(pin_core))
        return 5;

    try {
        const std::vector<std::string> parents =
            method == "nielsen" ? make_nielsen_parents(length, sigma, samples, seed)
                                 : make_lz_parents(length, sigma, samples, seed);
        const TimedResult result = measure(parents, sigma, length, method, repeats);
        const char *build =
#ifdef ORIGINAL_BACKEND
            "original";
#else
            "optimized";
#endif
        std::cout << build << ',' << length << ',' << sigma << ',' << method << ',' << seed << ','
                  << parents.size() << ',' << result.outputs << ',' << result.best_ns << ','
                  << result.best_ns / static_cast<double>(parents.size()) << ','
                  << result.best_ns / static_cast<double>(result.outputs) << ',' << result.checksum
                  << '\n';
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
