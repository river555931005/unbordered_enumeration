#include "enumeration.h"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;
constexpr char kAlphabet[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ";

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

std::size_t nielsen_children_available(const std::string &parent, int sigma) {
    const int length = static_cast<int>(parent.size());
    const int half = length / 2;
    const bool interior_equal =
        parent.compare(1, half - 1, parent, half, half - 1) == 0;
    return static_cast<std::size_t>(sigma) * sigma - (interior_equal ? 1u : 0u);
}

std::size_t prepare_word_count(int length, int sigma, std::size_t target) {
    std::size_t prepared = 0;
    std::size_t backend_outputs = 0;
    std::size_t nielsen_outputs = 0;
    RotationScratch scratch;
    for_each_duval_lyndon(length, sigma, [&](const std::string &word) {
        ++prepared;
        if (backend_outputs < target) {
            implicit_enumeration_single_word(
                std::string_view(word), scratch,
                RepetitionAlgorithm::LzFactorization
            );
            for (int rotation = 0;
                 rotation < length && backend_outputs < target; ++rotation) {
                if (scratch.is_unbordered(rotation)) ++backend_outputs;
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
    return prepared;
}

struct Result {
    long long microseconds = 0;
    std::size_t outputs = 0;
    std::size_t words_consumed = 0;
    std::uint64_t checksum = 1469598103934665603ULL;
};

struct MasterStreamProfile {
    Result result;
    MasterPhaseProfile backend;
    std::int64_t measured_total_ns = 0;
    std::int64_t rotation_scan_ns = 0;
    std::int64_t output_materialization_ns = 0;
};

void consume_output(const std::string &output, Result &result) {
    result.checksum ^= static_cast<unsigned char>(output.front());
    result.checksum *= 1099511628211ULL;
    result.checksum ^= static_cast<unsigned char>(output[output.size() / 2]);
    result.checksum *= 1099511628211ULL;
    result.checksum ^= static_cast<unsigned char>(output.back());
    result.checksum *= 1099511628211ULL;
    result.checksum ^= static_cast<std::uint64_t>(output.size());
    ++result.outputs;
}

std::string materialize_rotation(const std::string &word, int rotation) {
    const std::size_t split = static_cast<std::size_t>(rotation);
    const std::size_t suffix = word.size() - split;
    std::string output;
    output.reserve(word.size());
    output.append(word.data() + split, suffix);
    output.append(word.data(), split);
    return output;
}

Result run_nielsen_stream(
    int length, int sigma, std::size_t target, std::size_t prepared_words
) {
    Result result;
    for_each_duval_lyndon(length, sigma, [&](const std::string &parent) {
        if (result.words_consumed >= prepared_words || result.outputs >= target) {
            return true;
        }
        ++result.words_consumed;
        const auto begin = Clock::now();
        const int half = length / 2;
        for (int first_index = 0;
             first_index < sigma && result.outputs < target; ++first_index) {
            for (int second_index = 0;
                 second_index < sigma && result.outputs < target; ++second_index) {
                const char first = kAlphabet[first_index];
                const char second = kAlphabet[second_index];
                if (first != parent[length - 1] || second != parent[0] ||
                    parent.substr(1, half - 1) != parent.substr(half, half - 1)) {
                    const std::string output =
                        parent.substr(0, half) + first + second +
                        parent.substr(half, half);
                    consume_output(output, result);
                }
            }
        }
        const auto end = Clock::now();
        result.microseconds +=
            std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count();
        return result.outputs >= target;
    });
    return result;
}

Result run_backend_stream(
    int length, int sigma, std::size_t target, std::size_t prepared_words,
    RepetitionAlgorithm algorithm
) {
    Result result;
    RotationScratch scratch;
    for_each_duval_lyndon(length, sigma, [&](const std::string &word) {
        if (result.words_consumed >= prepared_words || result.outputs >= target) {
            return true;
        }
        ++result.words_consumed;
        const auto begin = Clock::now();
        implicit_enumeration_single_word(std::string_view(word), scratch, algorithm);
        if (scratch.has_sparse_unbordered_rotations()) {
            for (int rotation : scratch.sparse_unbordered_rotations()) {
                if (result.outputs >= target) break;
                const std::string output = materialize_rotation(word, rotation);
                consume_output(output, result);
            }
        } else {
            for (int rotation = 0;
                 rotation < length && result.outputs < target; ++rotation) {
                if (scratch.is_unbordered(rotation)) {
                    const std::string output = materialize_rotation(word, rotation);
                    consume_output(output, result);
                }
            }
        }
        const auto end = Clock::now();
        result.microseconds +=
            std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count();
        return result.outputs >= target;
    });
    return result;
}

MasterStreamProfile run_master_profile_stream(
    int length, int sigma, std::size_t target, std::size_t prepared_words,
    RepetitionAlgorithm algorithm
) {
    MasterStreamProfile profile;
    RotationScratch scratch;
    std::vector<int> accepted_rotations;

    for_each_duval_lyndon(length, sigma, [&](const std::string &word) {
        if (profile.result.words_consumed >= prepared_words ||
            profile.result.outputs >= target) {
            return true;
        }
        ++profile.result.words_consumed;
        accepted_rotations.clear();

        const auto total_begin = Clock::now();
        find_unbordered_rotations_profiled_master(
            std::string_view(word), scratch, profile.backend, algorithm);

        auto phase_begin = Clock::now();
        const std::size_t remaining = target - profile.result.outputs;
        for (int rotation = 0;
             rotation < length && accepted_rotations.size() < remaining;
             ++rotation) {
            if (scratch.is_unbordered(rotation)) {
                accepted_rotations.push_back(rotation);
            }
        }
        profile.rotation_scan_ns +=
            std::chrono::duration_cast<std::chrono::nanoseconds>(
                Clock::now() - phase_begin
            ).count();

        phase_begin = Clock::now();
        for (int rotation : accepted_rotations) {
            const std::string output = materialize_rotation(word, rotation);
            consume_output(output, profile.result);
        }
        profile.output_materialization_ns +=
            std::chrono::duration_cast<std::chrono::nanoseconds>(
                Clock::now() - phase_begin
            ).count();
        profile.measured_total_ns +=
            std::chrono::duration_cast<std::chrono::nanoseconds>(
                Clock::now() - total_begin
            ).count();

        return profile.result.outputs >= target;
    });

    profile.result.microseconds = profile.measured_total_ns / 1000;
    return profile;
}

}  // namespace

int main(int argc, char **argv) {
    if (argc < 4) {
        std::cerr << "usage: duval_k_output_stream_benchmark <n> <K> <seed> "
                     "[--sigma S] [--method prepare|nielsen|main|nss|master|master-profile|master-no-lcp|master-no-lcp-profile|master-shared-crossing|master-shared-crossing-profile|master-sparse-transitions] "
                     "[--prepared-words N]\n";
        return 2;
    }
    const int length = std::stoi(argv[1]);
    const std::size_t target = std::stoull(argv[2]);
    const unsigned seed = static_cast<unsigned>(std::stoul(argv[3]));
    int sigma = 26;
    std::string method = "prepare";
    std::size_t prepared_words = 0;
    for (int index = 4; index < argc; ++index) {
        const std::string option = argv[index];
        if (option == "--sigma" && index + 1 < argc) {
            sigma = std::stoi(argv[++index]);
        } else if (option == "--method" && index + 1 < argc) {
            method = argv[++index];
        } else if (option == "--prepared-words" && index + 1 < argc) {
            prepared_words = std::stoull(argv[++index]);
        } else {
            std::cerr << "unknown or incomplete option: " << option << '\n';
            return 2;
        }
    }
    if (length < 2 || length % 2 != 0 || target == 0 || sigma < 2 || sigma > 52) {
        std::cerr << "n must be even, K positive, and sigma in [2,52]\n";
        return 2;
    }

    try {
        if (method == "prepare") {
            prepared_words = prepare_word_count(length, sigma, target);
            std::cout << length << ',' << target << ',' << seed << ',' << sigma
                      << ",prepare," << prepared_words << '\n';
            return 0;
        }
        if (prepared_words == 0) {
            throw std::runtime_error("--prepared-words is required for timed methods");
        }

        if (method == "master-profile" ||
            method == "master-no-lcp-profile" ||
            method == "master-shared-crossing-profile") {
            RepetitionAlgorithm algorithm = RepetitionAlgorithm::LzFactorization;
            if (method == "master-no-lcp-profile") {
                algorithm = RepetitionAlgorithm::LzNoLcp;
            } else if (method == "master-shared-crossing-profile") {
                algorithm = RepetitionAlgorithm::LzNoLcpSharedCrossing;
            }
            MasterStreamProfile profile = run_master_profile_stream(
                length, sigma, target, prepared_words, algorithm);
            if (profile.result.outputs != target) {
                throw std::runtime_error("method did not produce exactly K outputs");
            }
            const MasterPhaseProfile &p = profile.backend;
            std::cout << length << ',' << target << ',' << seed << ',' << sigma
                      << ',' << method << ',' << profile.result.microseconds << ','
                      << profile.result.words_consumed << ',' << profile.result.checksum
                      << ',' << p.scratch_reset_ns
                      << ',' << p.doubled_text_ns
                      << ',' << p.coverage_init_ns
                      << ',' << p.sa_build_ns
                      << ',' << p.plcp_build_ns
                      << ',' << p.lcp_build_ns
                      << ',' << p.lz_factor_postprocess_ns
                      << ',' << p.lz_bucket_init_ns
                      << ',' << p.lz_crossing_ns
                      << ',' << p.lz_propagation_ns
                      << ',' << p.indicator_finish_ns
                      << ',' << profile.rotation_scan_ns
                      << ',' << profile.output_materialization_ns << '\n';
            return 0;
        }

        Result result;
        if (method == "nielsen") {
            result = run_nielsen_stream(length, sigma, target, prepared_words);
        } else {
            RepetitionAlgorithm algorithm;
            if (method == "main") algorithm = RepetitionAlgorithm::MainLorentz;
            else if (method == "nss") algorithm = RepetitionAlgorithm::NssRuns;
            else if (method == "master") algorithm = RepetitionAlgorithm::LzFactorization;
            else if (method == "master-no-lcp") algorithm = RepetitionAlgorithm::LzNoLcp;
            else if (method == "master-shared-crossing") {
                algorithm = RepetitionAlgorithm::LzNoLcpSharedCrossing;
            }
            else if (method == "master-sparse-transitions") {
                algorithm = RepetitionAlgorithm::LzSparseTransitions;
            }
            else throw std::runtime_error("unknown method: " + method);
            result = run_backend_stream(
                length, sigma, target, prepared_words, algorithm
            );
        }
        if (result.outputs != target) {
            throw std::runtime_error("method did not produce exactly K outputs");
        }
        std::cout << length << ',' << target << ',' << seed << ',' << sigma << ','
                  << method << ',' << result.microseconds << ','
                  << result.words_consumed << ',' << result.checksum << '\n';
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
