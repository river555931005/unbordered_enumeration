#include "bench_common.h"
#include "enumeration.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

using bench::Clock;

struct RunResult {
    std::uint64_t outputs = 0;
    std::uint64_t checksum = bench::kFnvOffset;
};

struct PhaseResult {
    MasterPhaseProfile master;
    std::int64_t scan_ns = 0;
    RunResult output;
};

struct Method {
    Method(const char *method_code, RepetitionAlgorithm selected_algorithm)
        : code(method_code), algorithm(selected_algorithm) {}

    const char *code;
    RepetitionAlgorithm algorithm;
    RotationScratch scratch;
    std::vector<std::int64_t> elapsed_ns;
    std::vector<PhaseResult> profiles;
    RunResult expected;
};

RunResult consume_indicator(const RotationScratch &scratch, int length, int sample,
                            RunResult result) {
    for (int rotation = 0; rotation < length; ++rotation) {
        if (scratch.is_unbordered(rotation)) {
            ++result.outputs;
            result.checksum = bench::hash_u64(
                result.checksum, static_cast<std::uint64_t>(sample) * length + rotation);
        }
    }
    return result;
}

RunResult run_once(const std::vector<char> &flat, int length, int samples, Method &method) {
    RunResult result;
    const char *base = flat.data();
    for (int sample = 0; sample < samples; ++sample) {
        const std::string_view word(base + static_cast<std::size_t>(sample) * length,
                                    static_cast<std::size_t>(length));
        implicit_enumeration_single_word(word, method.scratch, method.algorithm);
        result = consume_indicator(method.scratch, length, sample, result);
    }
    return result;
}

PhaseResult profile_once(const std::vector<char> &flat, int length, int samples, Method &method) {
    PhaseResult result;
    const char *base = flat.data();
    for (int sample = 0; sample < samples; ++sample) {
        const std::string_view word(base + static_cast<std::size_t>(sample) * length,
                                    static_cast<std::size_t>(length));
        find_unbordered_rotations_profiled_master(word, method.scratch, result.master,
                                                  method.algorithm);
        const auto scan_begin = Clock::now();
        result.output = consume_indicator(method.scratch, length, sample, result.output);
        result.scan_ns +=
            std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - scan_begin).count();
    }
    return result;
}

template <typename Value> Value median(std::vector<Value> values) {
    std::sort(values.begin(), values.end());
    return values[values.size() / 2];
}

template <typename Selector>
std::int64_t median_phase(const std::vector<PhaseResult> &profiles, Selector selector) {
    std::vector<std::int64_t> values;
    values.reserve(profiles.size());
    for (const PhaseResult &profile : profiles)
        values.push_back(selector(profile));
    return median(std::move(values));
}

} // namespace

int main(int argc, char **argv) {
    if (argc != 7) {
        std::cerr << "usage: lz_factorial_implicit <n> <sigma> <samples> <repeats> <seed> "
                     "<pin-core>\n";
        return 2;
    }
    const int length = std::stoi(argv[1]);
    const int sigma = std::stoi(argv[2]);
    const int samples = std::stoi(argv[3]);
    const int repeats = std::stoi(argv[4]);
    const unsigned seed = static_cast<unsigned>(std::stoul(argv[5]));
    const int pin_core = std::stoi(argv[6]);
    if (length < 2 || sigma < 2 || sigma > 52 || samples <= 0 || repeats <= 0) {
        throw std::invalid_argument("invalid benchmark argument");
    }
    if (!bench::pin_to_core(pin_core)) {
        std::cerr << "failed to pin benchmark process to core " << pin_core << '\n';
        return 5;
    }

    std::vector<char> flat;
    flat.reserve(static_cast<std::size_t>(samples) * length);
    for (int sample = 0; sample < samples; ++sample) {
        const std::string word = bench::make_workload(bench::Family::Uniform, sigma, length,
                                                      seed + static_cast<unsigned>(sample) * 7919u)
                                     .word;
        flat.insert(flat.end(), word.begin(), word.end());
    }

    std::array<Method, 6> methods{{
        Method("00", RepetitionAlgorithm::LzFactorization),
        Method("0B", RepetitionAlgorithm::LzSharedCrossing),
        Method("A0-linked", RepetitionAlgorithm::LzNoLcp),
        Method("AB-linked", RepetitionAlgorithm::LzNoLcpSharedCrossing),
        Method("A0-stack", RepetitionAlgorithm::LzNoLcpStack),
        Method("AB-stack", RepetitionAlgorithm::LzNoLcpStackSharedCrossing),
    }};

    for (Method &method : methods)
        method.expected = run_once(flat, length, samples, method);
    for (std::size_t index = 1; index < methods.size(); ++index) {
        if (methods[index].expected.outputs != methods[0].expected.outputs ||
            methods[index].expected.checksum != methods[0].expected.checksum) {
            throw std::runtime_error("factorial variants disagree on implicit outputs");
        }
    }

    for (int repeat = 0; repeat < repeats; ++repeat) {
        for (int slot = 0; slot < static_cast<int>(methods.size()); ++slot) {
            Method &method = methods[(repeat + slot) % methods.size()];
            const auto begin = Clock::now();
            const RunResult current = run_once(flat, length, samples, method);
            const auto elapsed =
                std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - begin).count();
            if (current.outputs != method.expected.outputs ||
                current.checksum != method.expected.checksum) {
                throw std::runtime_error("nondeterministic implicit output set");
            }
            method.elapsed_ns.push_back(elapsed);
        }
    }

    const int profile_repeats = std::min(repeats, 3);
    for (int repeat = 0; repeat < profile_repeats; ++repeat) {
        for (int slot = 0; slot < static_cast<int>(methods.size()); ++slot) {
            Method &method = methods[(repeat + slot) % methods.size()];
            PhaseResult current = profile_once(flat, length, samples, method);
            if (current.output.outputs != method.expected.outputs ||
                current.output.checksum != method.expected.checksum) {
                throw std::runtime_error("profiled run changed implicit output set");
            }
            method.profiles.push_back(std::move(current));
        }
    }

    for (const Method &method : methods) {
        const std::int64_t total_ns = median(method.elapsed_ns);
        const auto phase = [&](auto selector) { return median_phase(method.profiles, selector); };
        std::cout << length << ',' << sigma << ',' << samples << ',' << repeats << ','
                  << method.code << ',' << total_ns << ',' << method.expected.outputs << ','
                  << static_cast<double>(total_ns) / method.expected.outputs << ','
                  << static_cast<double>(method.expected.outputs) / (samples * length) << ','
                  << method.expected.checksum << ','
                  << phase([](const PhaseResult &p) { return p.master.scratch_reset_ns; }) << ','
                  << phase([](const PhaseResult &p) { return p.master.doubled_text_ns; }) << ','
                  << phase([](const PhaseResult &p) { return p.master.coverage_init_ns; }) << ','
                  << phase([](const PhaseResult &p) { return p.master.sa_build_ns; }) << ','
                  << phase([](const PhaseResult &p) { return p.master.plcp_build_ns; }) << ','
                  << phase([](const PhaseResult &p) { return p.master.lcp_build_ns; }) << ','
                  << phase([](const PhaseResult &p) { return p.master.lz_candidate_build_ns; })
                  << ','
                  << phase([](const PhaseResult &p) { return p.master.lz_phrase_compare_ns; })
                  << ','
                  << phase([](const PhaseResult &p) { return p.master.lz_factor_postprocess_ns; })
                  << ',' << phase([](const PhaseResult &p) { return p.master.lz_bucket_init_ns; })
                  << ',' << phase([](const PhaseResult &p) { return p.master.lz_crossing_ns; })
                  << ',' << phase([](const PhaseResult &p) { return p.master.lz_propagation_ns; })
                  << ',' << phase([](const PhaseResult &p) { return p.master.indicator_finish_ns; })
                  << ',' << phase([](const PhaseResult &p) { return p.scan_ns; }) << '\n';
    }
}
