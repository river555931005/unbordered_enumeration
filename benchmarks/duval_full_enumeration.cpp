#include "enumeration.h"
#include "string_utils/nielsen_unbordered.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;
constexpr char kAlphabet[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ";

struct Workload {
    std::vector<std::string> words;
    std::size_t candidates = 0;
    std::size_t outputs = 0;
    long long setup_us = 0;
    std::uint64_t output_hash = 1469598103934665603ULL;
};

std::uint64_t hash_bytes(std::uint64_t hash, const void *data, std::size_t size) {
    const auto *bytes = static_cast<const unsigned char *>(data);
    for (std::size_t i = 0; i < size; ++i) {
        hash ^= bytes[i];
        hash *= 1099511628211ULL;
    }
    return hash;
}

std::string materialize_rotation(const std::string &word, int rotation) {
    return word.substr(rotation) + word.substr(0, rotation);
}

void hash_output(std::uint64_t &hash, const std::string &value) {
    const std::uint64_t size = value.size();
    hash = hash_bytes(hash, &size, sizeof(size));
    hash = hash_bytes(hash, value.data(), value.size());
}

bool cyclic_kmp_is_unbordered(const std::string &word, int rotation) {
    const int length = static_cast<int>(word.size());
    std::vector<int> prefix(length, 0);
    for (int index = 1; index < length; ++index) {
        int absolute = rotation + index;
        if (absolute >= length)
            absolute -= length;
        int border = prefix[index - 1];
        while (border > 0) {
            int border_absolute = rotation + border;
            if (border_absolute >= length)
                border_absolute -= length;
            if (word[absolute] == word[border_absolute])
                break;
            border = prefix[border - 1];
        }
        int border_absolute = rotation + border;
        if (border_absolute >= length)
            border_absolute -= length;
        if (word[absolute] == word[border_absolute])
            ++border;
        prefix[index] = border;
    }
    return prefix.back() == 0;
}

template <typename Fn> long long for_each_duval_lyndon(int length, int sigma, Fn &&fn) {
    std::vector<int> state = {-1};
    std::string word(length, 'a');
    long long count = 0;
    while (!state.empty()) {
        state.back() += 1;
        const int period = static_cast<int>(state.size());
        if (period == length) {
            for (int i = 0; i < length; ++i)
                word[i] = kAlphabet[state[i]];
            ++count;
            if (fn(word))
                return count;
        }
        while (static_cast<int>(state.size()) < length) {
            state.push_back(state[state.size() - period]);
        }
        while (!state.empty() && state.back() == sigma - 1)
            state.pop_back();
    }
    return count;
}

Workload build_workload(int length, std::size_t target, int sigma) {
    if (length < 2 || sigma < 2 || sigma > 52 || target == 0) {
        throw std::invalid_argument("invalid Duval full-enumeration parameters");
    }
    Workload workload;
    workload.words.reserve(target);
    const auto begin = Clock::now();
    for_each_duval_lyndon(length, sigma, [&](const std::string &word) {
        workload.words.push_back(word);
        for (int rotation = 0; rotation < length; ++rotation) {
            ++workload.candidates;
            if (cyclic_kmp_is_unbordered(word, rotation)) {
                ++workload.outputs;
                hash_output(workload.output_hash, materialize_rotation(word, rotation));
            }
        }
        // Finish the current word before stopping. This is deliberate: every
        // method below receives the same complete-word workload, rather than
        // stopping in the middle of the final word at exactly K outputs.
        return workload.outputs >= target;
    });
    const auto end = Clock::now();
    workload.setup_us = std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count();
    return workload;
}

template <typename IsUnbordered>
std::pair<std::size_t, std::uint64_t> run_predicate(const Workload &workload,
                                                    IsUnbordered is_unbordered) {
    std::size_t outputs = 0;
    std::uint64_t hash = 1469598103934665603ULL;
    for (const std::string &word : workload.words) {
        const int length = static_cast<int>(word.size());
        for (int rotation = 0; rotation < length; ++rotation) {
            if (is_unbordered(word, rotation)) {
                ++outputs;
                hash_output(hash, materialize_rotation(word, rotation));
            }
        }
    }
    return {outputs, hash};
}

std::pair<std::size_t, std::uint64_t> run_backend(const Workload &workload,
                                                  RepetitionAlgorithm algorithm) {
    RotationScratch scratch;
    std::size_t outputs = 0;
    std::uint64_t hash = 1469598103934665603ULL;
    for (const std::string &word : workload.words) {
        implicit_enumeration_single_word(std::string_view(word), scratch, algorithm);
        const int length = static_cast<int>(word.size());
        for (int rotation = 0; rotation < length; ++rotation) {
            if (scratch.is_unbordered(rotation)) {
                ++outputs;
                hash_output(hash, materialize_rotation(word, rotation));
            }
        }
    }
    return {outputs, hash};
}

template <typename Fn> long long measure(const Workload &workload, Fn &&fn) {
    const auto begin = Clock::now();
    const auto result = fn();
    const auto end = Clock::now();
    if (result.first != workload.outputs || result.second != workload.output_hash) {
        throw std::runtime_error("full Duval method output differs from reference");
    }
    return std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count();
}

} // namespace

int main(int argc, char **argv) {
    if (argc < 4) {
        std::cerr << "usage: duval_full_enumeration <n> <K> <seed> [--sigma S]\n";
        return 2;
    }
    const int length = std::stoi(argv[1]);
    const std::size_t target = std::stoull(argv[2]);
    const unsigned seed = static_cast<unsigned>(std::stoul(argv[3]));
    int sigma = 26;
    for (int index = 4; index < argc; ++index) {
        const std::string option = argv[index];
        if (option == "--sigma" && index + 1 < argc)
            sigma = std::stoi(argv[++index]);
        else {
            std::cerr << "unknown option: " << option << "\n";
            return 2;
        }
    }
    (void)seed; // Duval's lexicographic start is intentionally deterministic.

    try {
        const Workload workload = build_workload(length, target, sigma);
        const long long nielsen = measure(workload, [&] {
            return run_predicate(workload, [](const std::string &word, int rotation) {
                return nielsen_is_unbordered_rotation(word, rotation);
            });
        });
        const long long main_lorentz = measure(
            workload, [&] { return run_backend(workload, RepetitionAlgorithm::MainLorentz); });
        const long long nss =
            measure(workload, [&] { return run_backend(workload, RepetitionAlgorithm::NssRuns); });
        const long long master = measure(
            workload, [&] { return run_backend(workload, RepetitionAlgorithm::LzFactorization); });
        std::cout << length << ',' << target << ',' << seed << ',' << sigma << ','
                  << workload.words.size() << ',' << workload.candidates << ',' << workload.outputs
                  << ',' << workload.setup_us << ',' << workload.output_hash << ',' << nielsen
                  << ',' << main_lorentz << ',' << nss << ',' << master << '\n';
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
