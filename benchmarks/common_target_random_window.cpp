#include "enumeration.h"
#include "string_utils/nielsen_unbordered.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <numeric>
#include <random>
#include <stdexcept>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;
constexpr int kAlphabetSize = 3;
constexpr char kAlphabet[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ";

struct TraceEntry {
    std::string representative;
    int rotation_start;
};

struct WorkloadTrace {
    std::vector<TraceEntry> entries;
    std::vector<std::string> expected_outputs;
    std::size_t candidates_scanned = 0;
    long long setup_microseconds = 0;
    std::uint64_t trace_hash = 0;
    std::uint64_t output_hash = 0;
};

std::uint64_t hash_bytes(std::uint64_t hash, const void *data, std::size_t size) {
    const auto *bytes = static_cast<const unsigned char *>(data);
    for (std::size_t index = 0; index < size; ++index) {
        hash ^= bytes[index];
        hash *= 1099511628211ULL;
    }
    return hash;
}

std::uint64_t hash_strings(const std::vector<std::string> &strings) {
    std::uint64_t hash = 1469598103934665603ULL;
    for (const std::string &value : strings) {
        const std::uint64_t size = value.size();
        hash = hash_bytes(hash, &size, sizeof(size));
        hash = hash_bytes(hash, value.data(), value.size());
    }
    return hash;
}

bool is_primitive(const std::string &word) {
    const int length = static_cast<int>(word.size());
    std::vector<int> prefix(length, 0);
    for (int index = 1; index < length; ++index) {
        int border = prefix[index - 1];
        while (border > 0 && word[index] != word[border])
            border = prefix[border - 1];
        if (word[index] == word[border])
            ++border;
        prefix[index] = border;
    }
    const int period = length - prefix.back();
    return period == length || length % period != 0;
}

int least_rotation(const std::string &word) {
    const int length = static_cast<int>(word.size());
    const std::string doubled = word + word;
    int first = 0;
    int second = 1;
    int offset = 0;
    while (first < length && second < length && offset < length) {
        const char left = doubled[first + offset];
        const char right = doubled[second + offset];
        if (left == right) {
            ++offset;
            continue;
        }
        if (left > right) {
            first += offset + 1;
            if (first <= second)
                first = second + 1;
        } else {
            second += offset + 1;
            if (second <= first)
                second = first + 1;
        }
        offset = 0;
    }
    return std::min(first, second);
}

std::string next_random_lyndon(int length, std::mt19937 &generator,
                               std::unordered_set<std::string> &seen) {
    std::uniform_int_distribution<int> letter(0, kAlphabetSize - 1);
    while (true) {
        std::string word(length, 'a');
        for (char &value : word)
            value = kAlphabet[letter(generator)];
        if (!is_primitive(word))
            continue;
        const int rotation = least_rotation(word);
        std::string representative = word.substr(rotation) + word.substr(0, rotation);
        if (seen.insert(representative).second)
            return representative;
    }
}

// Duval's next-Lyndon-word loop, streamed without storing the word list.  The
// generated words are all Lyndon words of exactly `length`, in lexicographic
// order.  A single benchmark trace can therefore contain more than n output
// rotations by moving to the next Lyndon word after the current word is
// exhausted.
template <typename Fn> long long for_each_duval_lyndon(int length, int sigma, Fn &&fn) {
    std::vector<int> state = {-1};
    std::string word(length, 'a');
    long long count = 0;
    while (!state.empty()) {
        state.back() += 1;
        const int period = static_cast<int>(state.size());
        if (period == length) {
            for (int i = 0; i < length; ++i) {
                word[i] = kAlphabet[state[i]];
            }
            ++count;
            if (fn(word))
                return count;
        }
        while (static_cast<int>(state.size()) < length) {
            state.push_back(state[state.size() - period]);
        }
        while (!state.empty() && state.back() == sigma - 1) {
            state.pop_back();
        }
    }
    return count;
}

std::string materialize_rotation(const std::string &word, int rotation) {
    return word.substr(rotation) + word.substr(0, rotation);
}

bool cyclic_kmp_is_unbordered(const std::string &word, int rotation) {
    const int length = static_cast<int>(word.size());
    std::vector<int> prefix(length, 0);
    const auto character_at = [&word, length, rotation](int index) {
        int absolute = rotation + index;
        if (absolute >= length)
            absolute -= length;
        return word[absolute];
    };
    for (int index = 1; index < length; ++index) {
        int border = prefix[index - 1];
        while (border > 0 && character_at(index) != character_at(border)) {
            border = prefix[border - 1];
        }
        if (character_at(index) == character_at(border))
            ++border;
        prefix[index] = border;
    }
    return prefix.back() == 0;
}

template <typename Predicate>
std::vector<std::string> materialize_by_predicate(const WorkloadTrace &trace, std::size_t limit,
                                                  Predicate is_unbordered) {
    std::vector<std::string> outputs;
    outputs.reserve(limit);
    for (const TraceEntry &entry : trace.entries) {
        const int length = static_cast<int>(entry.representative.size());
        for (int offset = 0; offset < length && outputs.size() < limit; ++offset) {
            const int rotation = (entry.rotation_start + offset) % length;
            if (is_unbordered(entry.representative, rotation)) {
                outputs.push_back(materialize_rotation(entry.representative, rotation));
            }
        }
        if (outputs.size() == limit)
            break;
    }
    return outputs;
}

#ifndef ORIGINAL_BACKEND
std::vector<std::string> materialize_backend(const WorkloadTrace &trace, std::size_t limit,
                                             RepetitionAlgorithm algorithm) {
    std::vector<std::string> outputs;
    outputs.reserve(limit);
    for (const TraceEntry &entry : trace.entries) {
        std::vector<std::string> ignored_results;
        std::vector<std::vector<bool>> indicators;
        implicit_enumeration_single_word(entry.representative, ignored_results, indicators,
                                         algorithm);
        const std::vector<bool> &indicator = indicators.back();
        const int length = static_cast<int>(entry.representative.size());
        for (int offset = 0; offset < length && outputs.size() < limit; ++offset) {
            const int rotation = (entry.rotation_start + offset) % length;
            if (indicator[rotation]) {
                outputs.push_back(materialize_rotation(entry.representative, rotation));
            }
        }
        if (outputs.size() == limit)
            break;
    }
    return outputs;
}
#else
std::vector<std::string> materialize_original(const WorkloadTrace &trace, std::size_t limit) {
    std::vector<std::string> outputs;
    outputs.reserve(limit);
    for (const TraceEntry &entry : trace.entries) {
        std::vector<std::string> ignored_results;
        std::vector<std::vector<bool>> indicators;
        implicit_enumeration_single_word(entry.representative, ignored_results, indicators);
        const std::vector<bool> &indicator = indicators.back();
        const int length = static_cast<int>(entry.representative.size());
        for (int offset = 0; offset < length && outputs.size() < limit; ++offset) {
            const int rotation = (entry.rotation_start + offset) % length;
            if (indicator[rotation]) {
                outputs.push_back(materialize_rotation(entry.representative, rotation));
            }
        }
        if (outputs.size() == limit)
            break;
    }
    return outputs;
}
#endif

WorkloadTrace build_trace(int length, std::size_t limit, unsigned seed) {
    WorkloadTrace trace;
    trace.expected_outputs.reserve(limit);
    std::mt19937 generator(seed);
    std::uniform_int_distribution<int> rotation_distribution(0, length - 1);
    std::unordered_set<std::string> seen;

    const auto begin = Clock::now();
    while (trace.expected_outputs.size() < limit) {
        TraceEntry entry{next_random_lyndon(length, generator, seen),
                         rotation_distribution(generator)};
        const int entry_index = static_cast<int>(trace.entries.size());
        trace.entries.push_back(std::move(entry));
        const TraceEntry &stored = trace.entries[entry_index];
        for (int offset = 0; offset < length && trace.expected_outputs.size() < limit; ++offset) {
            const int rotation = (stored.rotation_start + offset) % length;
            ++trace.candidates_scanned;
            if (cyclic_kmp_is_unbordered(stored.representative, rotation)) {
                trace.expected_outputs.push_back(
                    materialize_rotation(stored.representative, rotation));
            }
        }
    }
    const auto end = Clock::now();
    trace.setup_microseconds =
        std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count();

    std::uint64_t trace_hash = 1469598103934665603ULL;
    for (const TraceEntry &entry : trace.entries) {
        trace_hash =
            hash_bytes(trace_hash, entry.representative.data(), entry.representative.size());
        trace_hash = hash_bytes(trace_hash, &entry.rotation_start, sizeof(entry.rotation_start));
    }
    trace.trace_hash = trace_hash;
    trace.output_hash = hash_strings(trace.expected_outputs);
    return trace;
}

WorkloadTrace build_trace_duval(int length, std::size_t limit, unsigned seed, int sigma) {
    if (sigma < 2 || sigma > 52) {
        throw std::runtime_error("Duval sigma must be in [2, 52]");
    }

    WorkloadTrace trace;
    trace.expected_outputs.reserve(limit);
    std::mt19937 generator(seed);
    std::uniform_int_distribution<int> rotation_distribution(0, length - 1);

    const auto begin = Clock::now();
    for_each_duval_lyndon(length, sigma, [&](const std::string &representative) {
        if (trace.expected_outputs.size() >= limit)
            return true;
        TraceEntry entry{representative, rotation_distribution(generator)};
        trace.entries.push_back(std::move(entry));
        const TraceEntry &stored = trace.entries.back();
        for (int offset = 0; offset < length && trace.expected_outputs.size() < limit; ++offset) {
            const int rotation = (stored.rotation_start + offset) % length;
            ++trace.candidates_scanned;
            if (cyclic_kmp_is_unbordered(stored.representative, rotation)) {
                trace.expected_outputs.push_back(
                    materialize_rotation(stored.representative, rotation));
            }
        }
        return trace.expected_outputs.size() >= limit;
    });
    const auto end = Clock::now();
    trace.setup_microseconds =
        std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count();

    if (trace.expected_outputs.size() != limit) {
        throw std::runtime_error("Duval sequence exhausted before reaching the requested target");
    }

    std::uint64_t trace_hash = 1469598103934665603ULL;
    for (const TraceEntry &entry : trace.entries) {
        trace_hash =
            hash_bytes(trace_hash, entry.representative.data(), entry.representative.size());
        trace_hash = hash_bytes(trace_hash, &entry.rotation_start, sizeof(entry.rotation_start));
    }
    trace.trace_hash = trace_hash;
    trace.output_hash = hash_strings(trace.expected_outputs);
    return trace;
}

template <typename Operation>
long long measure_and_verify(const WorkloadTrace &trace, Operation operation) {
    const auto begin = Clock::now();
    std::vector<std::string> outputs = operation();
    const auto end = Clock::now();
    if (outputs != trace.expected_outputs) {
        throw std::runtime_error("method output differs from the common target sequence");
    }
    return std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count();
}

#ifndef ORIGINAL_BACKEND
void validate_common_targets() {
    for (int length : {7, 16, 31, 64, 127}) {
        for (unsigned seed : {104729u, 155921u, 206369u}) {
            const std::size_t limit = 20;
            const WorkloadTrace trace = build_trace(length, limit, seed);
            const auto nielsen =
                materialize_by_predicate(trace, limit, [](const std::string &word, int rotation) {
                    return nielsen_is_unbordered_rotation(word, rotation);
                });
            if (nielsen != trace.expected_outputs) {
                throw std::runtime_error("Nielsen common-target validation failed");
            }
            for (RepetitionAlgorithm algorithm :
                 {RepetitionAlgorithm::LzFactorization, RepetitionAlgorithm::MainLorentz,
                  RepetitionAlgorithm::NssRuns, RepetitionAlgorithm::LyndonTree,
                  RepetitionAlgorithm::Auto}) {
                if (materialize_backend(trace, limit, algorithm) != trace.expected_outputs) {
                    throw std::runtime_error("backend common-target validation failed");
                }
            }
        }
    }
}
#endif

} // namespace

int main(int argc, char **argv) {
    if (argc == 2 && std::string(argv[1]) == "validate") {
#ifndef ORIGINAL_BACKEND
        validate_common_targets();
#endif
        std::cout << "validated\n";
        return 0;
    }
    if (argc < 4) {
        std::cerr << "usage: common_target_bench <n> <K> <seed> [--duval] [--sigma S]\n";
        return 2;
    }

    const int length = std::stoi(argv[1]);
    const std::size_t limit = std::stoull(argv[2]);
    const unsigned seed = static_cast<unsigned>(std::stoul(argv[3]));
    if (length < 2 || limit == 0)
        return 2;

    bool duval = false;
    int sigma = kAlphabetSize;
    for (int index = 4; index < argc; ++index) {
        const std::string option = argv[index];
        if (option == "--duval") {
            duval = true;
        } else if (option == "--sigma" && index + 1 < argc) {
            sigma = std::stoi(argv[++index]);
        } else {
            std::cerr << "unknown option: " << option << "\n";
            return 2;
        }
    }

    const WorkloadTrace trace =
        duval ? build_trace_duval(length, limit, seed, sigma) : build_trace(length, limit, seed);

#ifdef ORIGINAL_BACKEND
    const long long original =
        measure_and_verify(trace, [&] { return materialize_original(trace, limit); });
    std::cout << length << ',' << limit << ',' << seed << ',' << trace.entries.size() << ','
              << trace.candidates_scanned << ',' << trace.setup_microseconds << ','
              << trace.trace_hash << ',' << trace.output_hash << ',' << original << '\n';
#else
    enum Task { Kmp, Nielsen, Lz, Main, Nss, Lyndon, Automatic, TaskCount };
    std::array<int, TaskCount> order{};
    std::iota(order.begin(), order.end(), 0);
    std::mt19937 order_generator(seed ^ 0x9e3779b9u);
    std::shuffle(order.begin(), order.end(), order_generator);
    std::array<long long, TaskCount> elapsed{};

    for (int task : order) {
        if (task == Kmp) {
            elapsed[task] = measure_and_verify(trace, [&] {
                return materialize_by_predicate(trace, limit,
                                                [](const std::string &word, int rotation) {
                                                    return cyclic_kmp_is_unbordered(word, rotation);
                                                });
            });
        } else if (task == Nielsen) {
            elapsed[task] = measure_and_verify(trace, [&] {
                return materialize_by_predicate(
                    trace, limit, [](const std::string &word, int rotation) {
                        return nielsen_is_unbordered_rotation(word, rotation);
                    });
            });
        } else {
            RepetitionAlgorithm algorithm = RepetitionAlgorithm::LzFactorization;
            if (task == Main)
                algorithm = RepetitionAlgorithm::MainLorentz;
            if (task == Nss)
                algorithm = RepetitionAlgorithm::NssRuns;
            if (task == Lyndon)
                algorithm = RepetitionAlgorithm::LyndonTree;
            if (task == Automatic)
                algorithm = RepetitionAlgorithm::Auto;
            elapsed[task] = measure_and_verify(
                trace, [&] { return materialize_backend(trace, limit, algorithm); });
        }
    }

    std::cout << length << ',' << limit << ',' << seed << ',' << trace.entries.size() << ','
              << trace.candidates_scanned << ',' << trace.setup_microseconds << ','
              << trace.trace_hash << ',' << trace.output_hash;
    for (long long value : elapsed)
        std::cout << ',' << value;
    std::cout << '\n';
#endif
    return 0;
}
