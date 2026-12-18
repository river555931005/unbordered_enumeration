#include "run_structure/repetition.h"
#include "string_utils/suffix_tree.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;

enum class Method { Reverse, Stack };

const char *name(Method method) {
    return method == Method::Reverse ? "reverse" : "stack";
}

std::uint64_t mix(std::uint64_t hash, std::uint64_t value) {
    hash ^= value + 0x9e3779b97f4a7c15ULL + (hash << 6) + (hash >> 2);
    return hash;
}

std::int64_t median(std::vector<std::int64_t> values) {
    std::sort(values.begin(), values.end());
    return values[values.size() / 2];
}

void parse(Method method, const std::string &text, std::vector<int> &boundaries,
           std::vector<int> &sources, SAParsingPhaseProfile *profile = nullptr) {
    if (method == Method::Reverse) {
        SA_parsing_no_lcp(text, boundaries, sources, profile);
    } else {
        SA_parsing_no_lcp_stack(text, boundaries, sources, profile);
    }
}

RepetitionAlgorithm master_algorithm(Method method) {
    return method == Method::Reverse ? RepetitionAlgorithm::LzNoLcpSharedCrossing
                                     : RepetitionAlgorithm::LzNoLcpStackSharedCrossing;
}

std::uint64_t consume_factors(std::uint64_t checksum, const std::vector<int> &boundaries,
                              const std::vector<int> &sources) {
    checksum = mix(checksum, boundaries.size());
    for (std::size_t i = 1; i < boundaries.size(); ++i) {
        checksum = mix(checksum, static_cast<std::uint64_t>(boundaries[i] + 1));
        checksum = mix(checksum, static_cast<std::uint64_t>(sources[i] + 1));
    }
    return checksum;
}

std::uint64_t consume_indicator(std::uint64_t checksum, const RotationScratch &scratch) {
    for (std::uint64_t word : scratch.indicator_) {
        checksum = mix(checksum, word);
    }
    return checksum;
}

struct Measurement {
    std::int64_t parser_ns = 0;
    std::int64_t sa_ns = 0;
    std::int64_t candidate_ns = 0;
    std::int64_t phrase_ns = 0;
    std::int64_t master_ns = 0;
    std::uint64_t checksum = 0;
};

std::array<Measurement, 2> measure(const std::vector<std::string> &words,
                                   const std::vector<std::string> &texts, int repeats) {
    std::array<Measurement, 2> result;
    std::array<std::vector<std::int64_t>, 2> parser_samples;
    std::array<std::vector<std::int64_t>, 2> master_samples;
    std::array<std::vector<std::int64_t>, 2> sa_samples;
    std::array<std::vector<std::int64_t>, 2> candidate_samples;
    std::array<std::vector<std::int64_t>, 2> phrase_samples;
    const std::array<Method, 2> methods{Method::Reverse, Method::Stack};

    // Differential check is outside all timed regions.
    for (const std::string &text : texts) {
        std::vector<int> reverse_boundaries, reverse_sources;
        std::vector<int> stack_boundaries, stack_sources;
        parse(Method::Reverse, text, reverse_boundaries, reverse_sources);
        parse(Method::Stack, text, stack_boundaries, stack_sources);
        if (reverse_boundaries != stack_boundaries) {
            throw std::runtime_error("stack and reverse parsers disagree");
        }
    }

    // One full untimed warm-up for code, allocator, and suffix-array pages.
    for (Method method : methods) {
        std::vector<int> boundaries, sources;
        RotationScratch scratch;
        for (std::size_t i = 0; i < texts.size(); ++i) {
            parse(method, texts[i], boundaries, sources);
            find_unbordered_rotations(words[i], master_algorithm(method), scratch);
        }
    }

    for (int repeat = 0; repeat < repeats; ++repeat) {
        // Alternate order each round to distribute thermal/frequency drift.
        for (int slot = 0; slot < 2; ++slot) {
            const int method_index = (repeat + slot) & 1;
            const Method method = methods[method_index];
            std::vector<int> boundaries, sources;
            std::uint64_t checksum = 1469598103934665603ULL;
            const auto begin = Clock::now();
            for (const std::string &text : texts) {
                parse(method, text, boundaries, sources);
                checksum = consume_factors(checksum, boundaries, sources);
            }
            parser_samples[method_index].push_back(
                std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - begin).count());
            result[method_index].checksum = mix(result[method_index].checksum, checksum);
        }

        for (int slot = 0; slot < 2; ++slot) {
            const int method_index = (repeat + slot) & 1;
            const Method method = methods[method_index];
            RotationScratch scratch;
            std::uint64_t checksum = 1469598103934665603ULL;
            const auto begin = Clock::now();
            for (const std::string &word : words) {
                find_unbordered_rotations(word, master_algorithm(method), scratch);
                checksum = consume_indicator(checksum, scratch);
            }
            master_samples[method_index].push_back(
                std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - begin).count());
            result[method_index].checksum = mix(result[method_index].checksum, checksum);
        }

        // Profiled separately: clock reads do not contaminate parser/master totals.
        for (int slot = 0; slot < 2; ++slot) {
            const int method_index = (repeat + slot) & 1;
            const Method method = methods[method_index];
            SAParsingPhaseProfile profile;
            std::vector<int> boundaries, sources;
            for (const std::string &text : texts) {
                parse(method, text, boundaries, sources, &profile);
            }
            sa_samples[method_index].push_back(profile.suffix.sa_build_ns);
            candidate_samples[method_index].push_back(profile.candidate_build_ns);
            phrase_samples[method_index].push_back(profile.phrase_compare_ns);
        }
    }

    for (int i = 0; i < 2; ++i) {
        result[i].parser_ns = median(parser_samples[i]);
        result[i].master_ns = median(master_samples[i]);
        result[i].sa_ns = median(sa_samples[i]);
        result[i].candidate_ns = median(candidate_samples[i]);
        result[i].phrase_ns = median(phrase_samples[i]);
    }
    return result;
}

} // namespace

int main(int argc, char **argv) {
    if (argc != 6) {
        std::cerr << "usage: lz_stack_constants <word-length> <sigma> <samples> <repeats> <seed>\n";
        return 2;
    }
    const int length = std::stoi(argv[1]);
    const int sigma = std::stoi(argv[2]);
    const int samples = std::stoi(argv[3]);
    const int repeats = std::stoi(argv[4]);
    const std::uint64_t seed = std::stoull(argv[5]);
    if (length <= 0 || sigma < 2 || sigma > 26 || samples <= 0 || repeats <= 0) {
        throw std::invalid_argument("invalid benchmark argument");
    }

    std::mt19937_64 generator(seed);
    std::uniform_int_distribution<int> symbol(0, sigma - 1);
    std::vector<std::string> words;
    std::vector<std::string> texts;
    words.reserve(samples);
    texts.reserve(samples);
    for (int sample = 0; sample < samples; ++sample) {
        std::string word(length, 'a');
        for (char &character : word) {
            character = static_cast<char>('a' + symbol(generator));
        }
        texts.push_back(word + word + '$');
        words.push_back(std::move(word));
    }

    const auto measurements = measure(words, texts, repeats);
    const std::int64_t parser_chars = static_cast<std::int64_t>(samples) * (2 * length + 1);
    const std::int64_t master_chars = static_cast<std::int64_t>(samples) * length;
    for (int i = 0; i < 2; ++i) {
        const Method method = i == 0 ? Method::Reverse : Method::Stack;
        const Measurement &m = measurements[i];
        std::cout << length << ',' << sigma << ',' << samples << ',' << repeats << ','
                  << name(method) << ',' << parser_chars << ',' << m.parser_ns << ',' << m.sa_ns
                  << ',' << m.candidate_ns << ',' << m.phrase_ns << ',' << master_chars << ','
                  << m.master_ns << ',' << m.checksum << '\n';
    }
}
