#include "enumeration.h"
#include "string_utils/KMP_unbordered.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <iostream>
#include <numeric>
#include <random>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;
constexpr char kAlphabet[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ";

struct RunResult {
    std::vector<std::string> outputs;
    std::size_t words_consumed = 0;
};

struct TimedResult {
    long long microseconds = 0;
    std::size_t words_consumed = 0;
};

template <typename Fn>
void for_each_duval_lyndon(int length, int sigma, Fn &&fn) {
    std::vector<int> state = {-1};
    std::string word(length, 'a');
    while (!state.empty()) {
        state.back() += 1;
        const int period = static_cast<int>(state.size());
        if (period == length) {
            for (int i = 0; i < length; ++i) word[i] = kAlphabet[state[i]];
            if (fn(word)) return;
        }
        while (static_cast<int>(state.size()) < length) {
            state.push_back(state[state.size() - period]);
        }
        while (!state.empty() && state.back() == sigma - 1) state.pop_back();
    }
}

bool cyclic_kmp_is_unbordered(const std::string &word, int rotation) {
    const int length = static_cast<int>(word.size());
    std::vector<int> prefix(length, 0);
    const auto character_at = [&](int index) {
        int absolute = rotation + index;
        if (absolute >= length) absolute -= length;
        return word[absolute];
    };
    for (int index = 1; index < length; ++index) {
        int border = prefix[index - 1];
        while (border > 0 && character_at(index) != character_at(border)) {
            border = prefix[border - 1];
        }
        if (character_at(index) == character_at(border)) ++border;
        prefix[index] = border;
    }
    return prefix.back() == 0;
}

std::size_t nielsen_children_available(const std::string &parent, int sigma) {
    const int length = static_cast<int>(parent.size());
    const int half = length / 2;
    const bool interior_equal =
        parent.compare(1, half - 1, parent, half, half - 1) == 0;
    return static_cast<std::size_t>(sigma) * sigma - (interior_equal ? 1u : 0u);
}

std::vector<std::string> build_common_input(
    int length, int sigma, std::size_t target
) {
    std::vector<std::string> words;
    std::size_t backend_outputs = 0;
    std::size_t nielsen_outputs = 0;
    for_each_duval_lyndon(length, sigma, [&](const std::string &word) {
        words.push_back(word);
        if (backend_outputs < target) {
            for (int rotation = 0; rotation < length && backend_outputs < target;
                 ++rotation) {
                if (cyclic_kmp_is_unbordered(word, rotation)) ++backend_outputs;
            }
        }
        if (nielsen_outputs < target) {
            nielsen_outputs += nielsen_children_available(word, sigma);
        }
        return backend_outputs >= target && nielsen_outputs >= target;
    });
    if (backend_outputs < target || nielsen_outputs < target) {
        throw std::runtime_error("Duval sequence exhausted before all methods could reach K");
    }
    return words;
}

RunResult run_nielsen(
    const std::vector<std::string> &parents, int sigma, std::size_t target
) {
    RunResult result;
    result.outputs.reserve(target);
    for (const std::string &parent : parents) {
        ++result.words_consumed;
        const int length = static_cast<int>(parent.size());
        const int half = length / 2;
        for (int first_index = 0;
             first_index < sigma && result.outputs.size() < target;
             ++first_index) {
            for (int second_index = 0;
                 second_index < sigma && result.outputs.size() < target;
                 ++second_index) {
                const char first = kAlphabet[first_index];
                const char second = kAlphabet[second_index];
                // Faithful to the shipped Nielsen even-level expansion: the
                // condition and output construction are both inside timing.
                if (first != parent[length - 1] || second != parent[0] ||
                    parent.substr(1, half - 1) != parent.substr(half, half - 1)) {
                    result.outputs.push_back(
                        parent.substr(0, half) + first + second +
                        parent.substr(half, half)
                    );
                }
            }
        }
        if (result.outputs.size() == target) break;
    }
    return result;
}

RunResult run_backend(
    const std::vector<std::string> &words,
    std::size_t target,
    RepetitionAlgorithm algorithm
) {
    RunResult result;
    result.outputs.reserve(target);
    RotationScratch scratch;
    for (const std::string &word : words) {
        ++result.words_consumed;
        implicit_enumeration_single_word(std::string_view(word), scratch, algorithm);
        const int length = static_cast<int>(word.size());
        for (int rotation = 0;
             rotation < length && result.outputs.size() < target;
             ++rotation) {
            if (scratch.is_unbordered(rotation)) {
                result.outputs.push_back(
                    word.substr(rotation) + word.substr(0, rotation)
                );
            }
        }
        if (result.outputs.size() == target) break;
    }
    return result;
}

void verify_outputs(const RunResult &result, std::size_t target) {
    if (result.outputs.size() != target) {
        throw std::runtime_error("method did not produce exactly K outputs");
    }
    for (const std::string &word : result.outputs) {
        if (!KMP_is_unbordered(word)) {
            throw std::runtime_error("method produced a bordered output");
        }
    }
}

template <typename Fn>
TimedResult measure(std::size_t target, Fn &&fn) {
    const auto begin = Clock::now();
    RunResult result = fn();
    const auto end = Clock::now();
    const long long elapsed =
        std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count();
    const std::size_t consumed = result.words_consumed;
    verify_outputs(result, target);  // Deliberately outside the timed interval.
    return {elapsed, consumed};
}

}  // namespace

int main(int argc, char **argv) {
    if (argc < 4) {
        std::cerr << "usage: duval_k_output_benchmark <n> <K> <seed> [--sigma S]\n";
        return 2;
    }
    const int length = std::stoi(argv[1]);
    const std::size_t target = std::stoull(argv[2]);
    const unsigned seed = static_cast<unsigned>(std::stoul(argv[3]));
    int sigma = 26;
    for (int index = 4; index < argc; ++index) {
        const std::string option = argv[index];
        if (option == "--sigma" && index + 1 < argc) sigma = std::stoi(argv[++index]);
        else { std::cerr << "unknown option: " << option << '\n'; return 2; }
    }
    if (length < 2 || length % 2 != 0 || target == 0 || sigma < 2 || sigma > 52) {
        std::cerr << "n must be even, K positive, and sigma in [2,52]\n";
        return 2;
    }

    try {
        // All setup is deliberately outside every method timer.
        const std::vector<std::string> words =
            build_common_input(length, sigma, target);

        enum Task { Nielsen, MainLorentz, Nss, Master, TaskCount };
        std::array<int, TaskCount> order{};
        std::iota(order.begin(), order.end(), 0);
        std::mt19937 generator(seed);
        std::shuffle(order.begin(), order.end(), generator);
        std::array<TimedResult, TaskCount> measured{};

        for (int task : order) {
            if (task == Nielsen) {
                measured[task] = measure(target, [&] {
                    return run_nielsen(words, sigma, target);
                });
            } else {
                RepetitionAlgorithm algorithm = RepetitionAlgorithm::MainLorentz;
                if (task == Nss) algorithm = RepetitionAlgorithm::NssRuns;
                if (task == Master) algorithm = RepetitionAlgorithm::LzFactorization;
                measured[task] = measure(target, [&] {
                    return run_backend(words, target, algorithm);
                });
            }
        }

        std::cout << length << ',' << target << ',' << seed << ',' << sigma << ','
                  << words.size();
        for (const TimedResult &result : measured) {
            std::cout << ',' << result.microseconds << ',' << result.words_consumed;
        }
        std::cout << '\n';
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
