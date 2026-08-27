#include "enumeration.h"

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
constexpr char kAlphabet[] = "abc";

bool is_primitive(const std::string &word) {
    const int n = static_cast<int>(word.size());
    std::vector<int> prefix(n, 0);
    for (int i = 1; i < n; ++i) {
        int border = prefix[i - 1];
        while (border > 0 && word[i] != word[border])
            border = prefix[border - 1];
        if (word[i] == word[border])
            ++border;
        prefix[i] = border;
    }
    const int period = n - prefix.back();
    return period == n || n % period != 0;
}

int least_rotation(const std::string &word) {
    const int n = static_cast<int>(word.size());
    const std::string doubled = word + word;
    int first = 0;
    int second = 1;
    int offset = 0;
    while (first < n && second < n && offset < n) {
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

std::string random_word(int length, std::mt19937 &generator) {
    std::uniform_int_distribution<int> letter(0, kAlphabetSize - 1);
    std::string word(length, 'a');
    for (char &value : word)
        value = kAlphabet[letter(generator)];
    return word;
}

std::string next_random_lyndon(int length, std::mt19937 &generator,
                               std::unordered_set<std::string> &seen) {
    while (true) {
        std::string word = random_word(length, generator);
        if (!is_primitive(word))
            continue;
        const int rotation = least_rotation(word);
        std::string representative = word.substr(rotation) + word.substr(0, rotation);
        if (seen.insert(representative).second)
            return representative;
    }
}

void append_kmp(const std::string &representative, std::vector<std::string> &outputs,
                std::size_t limit) {
    const int length = static_cast<int>(representative.size());
    for (int rotation = 0; rotation < length && outputs.size() < limit; ++rotation) {
        std::string shifted = representative.substr(rotation) + representative.substr(0, rotation);
        if (KMP_is_unbordered(shifted))
            outputs.push_back(std::move(shifted));
    }
}

#ifndef ORIGINAL_BACKEND
void append_backend(const std::string &representative, std::vector<std::string> &outputs,
                    std::size_t limit, RepetitionAlgorithm algorithm) {
    std::vector<std::string> ignored_results;
    std::vector<std::vector<bool>> indicators;
    implicit_enumeration_single_word(representative, ignored_results, indicators, algorithm);
    const std::vector<bool> &indicator = indicators.back();
    const int length = static_cast<int>(representative.size());
    for (int rotation = 0; rotation < length && outputs.size() < limit; ++rotation) {
        if (indicator[rotation]) {
            outputs.push_back(representative.substr(rotation) + representative.substr(0, rotation));
        }
    }
}
#else
void append_original(const std::string &representative, std::vector<std::string> &outputs,
                     std::size_t limit) {
    std::vector<std::string> ignored_results;
    std::vector<std::vector<bool>> indicators;
    implicit_enumeration_single_word(representative, ignored_results, indicators);
    const std::vector<bool> &indicator = indicators.back();
    const int length = static_cast<int>(representative.size());
    for (int rotation = 0; rotation < length && outputs.size() < limit; ++rotation) {
        if (indicator[rotation]) {
            outputs.push_back(representative.substr(rotation) + representative.substr(0, rotation));
        }
    }
}
#endif

template <typename Consumer>
std::size_t materialize_from_representatives(const std::vector<std::string> &representatives,
                                             std::size_t limit, Consumer consume) {
    std::vector<std::string> outputs;
    outputs.reserve(limit);
    for (const std::string &representative : representatives) {
        consume(representative, outputs, limit);
        if (outputs.size() == limit)
            break;
    }
    return outputs.size();
}

template <typename Consumer>
std::size_t materialize_cold_random(int length, std::size_t limit, unsigned seed,
                                    Consumer consume) {
    std::mt19937 generator(seed);
    std::unordered_set<std::string> seen;
    std::vector<std::string> outputs;
    outputs.reserve(limit);
    while (outputs.size() < limit) {
        const std::string representative = next_random_lyndon(length, generator, seen);
        consume(representative, outputs, limit);
    }
    return outputs.size();
}

std::vector<std::string> prepare_warm_representatives(int length, std::size_t limit,
                                                      unsigned seed) {
    std::mt19937 generator(seed);
    std::unordered_set<std::string> seen;
    std::vector<std::string> representatives;
    std::vector<std::string> reference_outputs;
    reference_outputs.reserve(limit);
    while (reference_outputs.size() < limit) {
        representatives.push_back(next_random_lyndon(length, generator, seen));
        append_kmp(representatives.back(), reference_outputs, limit);
    }
    return representatives;
}

std::vector<std::string> random_unbordered_frontier(int length, std::size_t count, unsigned seed) {
    std::mt19937 generator(seed);
    std::unordered_set<std::string> seen;
    std::vector<std::string> frontier;
    frontier.reserve(count);
    while (frontier.size() < count) {
        std::string word = random_word(length, generator);
        if (KMP_is_unbordered(word) && seen.insert(word).second) {
            frontier.push_back(std::move(word));
        }
    }
    std::shuffle(frontier.begin(), frontier.end(), generator);
    return frontier;
}

std::vector<std::string> expand_nielsen_odd(const std::vector<std::string> &frontier,
                                            int target_length, std::size_t limit,
                                            std::mt19937 &generator) {
    std::array<int, kAlphabetSize> order{0, 1, 2};
    std::shuffle(order.begin(), order.end(), generator);
    const int middle = (target_length - 1) / 2;
    std::vector<std::string> generated;
    generated.reserve(limit);
    for (const std::string &parent : frontier) {
        for (int letter : order) {
            generated.push_back(parent.substr(0, middle) + kAlphabet[letter] +
                                parent.substr(middle, middle));
            if (generated.size() == limit)
                return generated;
        }
    }
    return generated;
}

std::vector<std::string> expand_nielsen_even(const std::vector<std::string> &frontier,
                                             int target_length, std::size_t limit,
                                             std::mt19937 &generator) {
    std::array<std::pair<int, int>, kAlphabetSize * kAlphabetSize> pairs{};
    int pair_index = 0;
    for (int first = 0; first < kAlphabetSize; ++first) {
        for (int second = 0; second < kAlphabetSize; ++second) {
            pairs[pair_index++] = {first, second};
        }
    }
    std::shuffle(pairs.begin(), pairs.end(), generator);
    const int middle = (target_length - 2) / 2;
    std::vector<std::string> generated;
    generated.reserve(limit);
    for (const std::string &parent : frontier) {
        for (const auto [first, second] : pairs) {
            if (kAlphabet[first] != parent[target_length - 3] || kAlphabet[second] != parent[0] ||
                parent.substr(1, middle - 1) != parent.substr(middle, middle - 1)) {
                generated.push_back(parent.substr(0, middle) + kAlphabet[first] +
                                    kAlphabet[second] + parent.substr(middle, middle));
                if (generated.size() == limit)
                    return generated;
            }
        }
    }
    return generated;
}

std::vector<std::string> nielsen_from_checkpoint(std::vector<std::string> frontier,
                                                 int checkpoint_length, int target_length,
                                                 std::size_t limit, unsigned seed) {
    if (checkpoint_length < 2 || checkpoint_length % 2 != 0 || checkpoint_length > target_length) {
        throw std::invalid_argument("Nielsen checkpoint must have an even length in [2,n]");
    }
    std::mt19937 generator(seed);
    if (checkpoint_length == target_length) {
        if (frontier.size() > limit)
            frontier.resize(limit);
        return frontier;
    }
    for (int current_length = checkpoint_length + 1; current_length <= target_length;
         ++current_length) {
        if (current_length % 2 == 1) {
            std::vector<std::string> odd =
                expand_nielsen_odd(frontier, current_length, limit, generator);
            if (current_length == target_length)
                return odd;
        } else {
            frontier = expand_nielsen_even(frontier, current_length, limit, generator);
            if (current_length == target_length)
                return frontier;
        }
    }
    return {};
}

std::vector<std::string> nielsen_cold_random(int target_length, std::size_t limit, unsigned seed) {
    if (target_length == 1) {
        std::vector<std::string> words;
        for (int letter = 0; letter < kAlphabetSize && words.size() < limit; ++letter) {
            words.emplace_back(1, kAlphabet[letter]);
        }
        return words;
    }
    std::vector<std::string> frontier;
    for (int first = 0; first < kAlphabetSize; ++first) {
        for (int second = 0; second < kAlphabetSize; ++second) {
            if (first != second) {
                frontier.push_back(std::string(1, kAlphabet[first]) + kAlphabet[second]);
            }
        }
    }
    std::mt19937 generator(seed);
    std::shuffle(frontier.begin(), frontier.end(), generator);
    return nielsen_from_checkpoint(std::move(frontier), 2, target_length, limit, generator());
}

int checkpoint_for(int target_length, int distance) {
    int checkpoint = std::max(2, target_length - distance);
    if (checkpoint % 2 != 0)
        --checkpoint;
    return std::max(2, checkpoint);
}

template <typename Operation> long long measure(std::size_t limit, Operation operation) {
    const auto begin = Clock::now();
    const std::size_t produced = operation();
    const auto end = Clock::now();
    if (produced != limit) {
        throw std::runtime_error("benchmark produced " + std::to_string(produced) +
                                 " results instead of " + std::to_string(limit));
    }
    return std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count();
}

void verify_unbordered(const std::vector<std::string> &words, int expected_length) {
    for (const std::string &word : words) {
        if (static_cast<int>(word.size()) != expected_length || !KMP_is_unbordered(word)) {
            throw std::runtime_error("invalid Nielsen checkpoint output");
        }
    }
}

void validate_checkpoint_transitions() {
    for (int checkpoint = 2; checkpoint <= 18; checkpoint += 2) {
        for (int distance = 1; distance <= 6; ++distance) {
            const int target = checkpoint + distance;
            const std::size_t limit = 50;
            const std::size_t parent_count = 6;
            auto frontier = random_unbordered_frontier(checkpoint, parent_count,
                                                       1009u + checkpoint * 31u + distance);
            auto outputs = nielsen_from_checkpoint(std::move(frontier), checkpoint, target, limit,
                                                   7919u + target);
            if (outputs.empty() || outputs.size() > limit) {
                throw std::runtime_error("checkpoint validation produced an invalid count");
            }
            verify_unbordered(outputs, target);
        }
    }
    for (int target = 2; target <= 18; ++target) {
        auto outputs = nielsen_cold_random(target, 50, 65537u + target);
        if (target >= 6 && outputs.size() != 50) {
            throw std::runtime_error("cold Nielsen validation produced too few outputs");
        }
        verify_unbordered(outputs, target);
    }
}

} // namespace

int main(int argc, char **argv) {
    if (argc == 2 && std::string(argv[1]) == "validate") {
        validate_checkpoint_transitions();
        std::cout << "validated\n";
        return 0;
    }
    if (argc != 4) {
        std::cerr << "usage: random_restart_benchmark <n> <K> <seed>\n";
        return 2;
    }

    const int length = std::stoi(argv[1]);
    const std::size_t limit = std::stoull(argv[2]);
    const unsigned seed = static_cast<unsigned>(std::stoul(argv[3]));
    if (length < 2 || limit == 0)
        return 2;

    const std::vector<std::string> warm_representatives =
        prepare_warm_representatives(length, limit, seed ^ 0x9e3779b9u);

#ifdef ORIGINAL_BACKEND
    const auto original_consumer = [](const std::string &word, std::vector<std::string> &outputs,
                                      std::size_t count) { append_original(word, outputs, count); };
    const long long warm = measure(limit, [&] {
        return materialize_from_representatives(warm_representatives, limit, original_consumer);
    });
    const long long cold = measure(limit, [&] {
        return materialize_cold_random(length, limit, seed ^ 0x243f6a88u, original_consumer);
    });
    std::cout << length << ',' << limit << ',' << seed << ',' << warm << ',' << cold << '\n';
#else
    enum Task {
        KmpWarm,
        KmpCold,
        LzWarm,
        LzCold,
        MainWarm,
        MainCold,
        LyndonWarm,
        LyndonCold,
        AutoWarm,
        AutoCold,
        NielsenD2,
        NielsenD16,
        NielsenD256,
        NielsenCold,
        TaskCount
    };
    std::array<int, TaskCount> order{};
    std::iota(order.begin(), order.end(), 0);
    std::mt19937 order_generator(seed);
    std::shuffle(order.begin(), order.end(), order_generator);
    std::array<long long, TaskCount> elapsed{};

    const auto kmp_consumer = [](const std::string &word, std::vector<std::string> &outputs,
                                 std::size_t count) { append_kmp(word, outputs, count); };
    const auto backend_consumer = [](RepetitionAlgorithm algorithm) {
        return [algorithm](const std::string &word, std::vector<std::string> &outputs,
                           std::size_t count) { append_backend(word, outputs, count, algorithm); };
    };

    for (int task : order) {
        if (task == KmpWarm) {
            elapsed[task] = measure(limit, [&] {
                return materialize_from_representatives(warm_representatives, limit, kmp_consumer);
            });
        } else if (task == KmpCold) {
            elapsed[task] = measure(limit, [&] {
                return materialize_cold_random(length, limit, seed ^ 0x243f6a88u, kmp_consumer);
            });
        } else if (task >= LzWarm && task <= AutoCold) {
            RepetitionAlgorithm algorithm = RepetitionAlgorithm::LzFactorization;
            if (task == MainWarm || task == MainCold)
                algorithm = RepetitionAlgorithm::MainLorentz;
            if (task == LyndonWarm || task == LyndonCold)
                algorithm = RepetitionAlgorithm::LyndonTree;
            if (task == AutoWarm || task == AutoCold)
                algorithm = RepetitionAlgorithm::Auto;
            const auto consumer = backend_consumer(algorithm);
            const bool warm = task % 2 == 0;
            elapsed[task] = measure(limit, [&] {
                return warm
                           ? materialize_from_representatives(warm_representatives, limit, consumer)
                           : materialize_cold_random(length, limit, seed ^ 0x243f6a88u, consumer);
            });
        } else if (task == NielsenCold) {
            elapsed[task] = measure(limit, [&] {
                return nielsen_cold_random(length, limit, seed ^ 0xb7e15162u).size();
            });
        } else {
            int distance = 2;
            if (task == NielsenD16)
                distance = 16;
            if (task == NielsenD256)
                distance = 256;
            const int checkpoint = checkpoint_for(length, distance);
            auto frontier = random_unbordered_frontier(
                checkpoint, limit, seed ^ (0x85ebca6bu + static_cast<unsigned>(distance)));
            elapsed[task] = measure(limit, [&] {
                return nielsen_from_checkpoint(std::move(frontier), checkpoint, length, limit,
                                               seed ^
                                                   (0xc2b2ae35u + static_cast<unsigned>(distance)))
                    .size();
            });
        }
    }

    std::cout << length << ',' << limit << ',' << seed;
    for (long long value : elapsed)
        std::cout << ',' << value;
    std::cout << '\n';
#endif
    return 0;
}
