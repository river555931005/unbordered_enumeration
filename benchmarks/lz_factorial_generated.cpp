#include "bench_common.h"
#include "enumeration.h"

#include <algorithm>
#include <iomanip>
#include <iostream>
#include <limits>

// One method per process bounds peak memory. Generation is inside every
// timed iteration; profiling is a separate pass, never summed into totals.
struct Result {
    std::uint64_t outputs = 0;
    std::uint64_t checksum = bench::kFnvOffset;
    std::uint64_t input_hash = bench::kFnvOffset;
    std::int64_t generation_ns = 0;
    std::int64_t scan_ns = 0;
    MasterPhaseProfile phase;
};

RepetitionAlgorithm algorithm(const std::string &method) {
    if (method == "00")
        return RepetitionAlgorithm::LzFactorization;
    if (method == "0B")
        return RepetitionAlgorithm::LzSharedCrossing;
    if (method == "A0-linked")
        return RepetitionAlgorithm::LzNoLcp;
    if (method == "AB-linked")
        return RepetitionAlgorithm::LzNoLcpSharedCrossing;
    if (method == "A0-stack")
        return RepetitionAlgorithm::LzNoLcpStack;
    if (method == "AB-stack")
        return RepetitionAlgorithm::LzNoLcpStackSharedCrossing;
    throw std::invalid_argument("unknown method");
}

Result run(int n, int sigma, int samples, unsigned seed, RepetitionAlgorithm alg,
           RotationScratch &scratch, bool profiled) {
    Result result;
    for (int sample = 0; sample < samples; ++sample) {
        auto start = profiled ? bench::Clock::now() : bench::Clock::time_point{};
        auto workload = bench::make_workload(bench::Family::Uniform, sigma, n,
                                             seed + static_cast<unsigned>(sample) * 7919u);
        if (profiled)
            result.generation_ns +=
                std::chrono::duration_cast<std::chrono::nanoseconds>(bench::Clock::now() - start)
                    .count();
        result.input_hash = bench::hash_u64(result.input_hash, workload.word_hash);
        if (profiled) {
            find_unbordered_rotations_profiled_master(workload.word, scratch, result.phase, alg);
        } else {
            implicit_enumeration_single_word(workload.word, scratch, alg);
        }
        start = profiled ? bench::Clock::now() : bench::Clock::time_point{};
        for (int rotation = 0; rotation < n; ++rotation) {
            if (scratch.is_unbordered(rotation)) {
                ++result.outputs;
                result.checksum = bench::hash_u64(
                    result.checksum, static_cast<std::uint64_t>(sample) * n + rotation);
            }
        }
        if (profiled)
            result.scan_ns +=
                std::chrono::duration_cast<std::chrono::nanoseconds>(bench::Clock::now() - start)
                    .count();
    }
    return result;
}

void check(const Result &a, const Result &b) {
    if (a.outputs != b.outputs || a.checksum != b.checksum || a.input_hash != b.input_hash)
        throw std::runtime_error("generated inputs or outputs differ across passes");
}

int main(int argc, char **argv) {
    if (argc != 9) {
        std::cerr << "usage: lz_factorial_generated n sigma samples repeats seed core method "
                     "profile-repeats\n";
        return 2;
    }
    const int n = std::stoi(argv[1]), sigma = std::stoi(argv[2]);
    const int samples = std::stoi(argv[3]), repeats = std::stoi(argv[4]);
    const unsigned seed = static_cast<unsigned>(std::stoul(argv[5]));
    const int core = std::stoi(argv[6]), profile_repeats = std::stoi(argv[8]);
    const std::string method = argv[7];
    if (n < 2 || n > (std::numeric_limits<int>::max() - 1) / 2 || sigma < 2 || sigma > 52 ||
        samples < 1 || repeats < 1 || profile_repeats < 1)
        throw std::invalid_argument("invalid size or repetition count");
    static_assert(sizeof(int) == 4, "memory accounting assumes 32-bit int");
    if (!bench::pin_to_core(core))
        throw std::runtime_error("cannot pin process");
    const auto alg = algorithm(method);
    RotationScratch scratch;
    const Result expected = run(n, sigma, samples, seed, alg, scratch, false);
    std::vector<std::int64_t> durations;
    for (int repeat = 0; repeat < repeats; ++repeat) {
        const auto begin = bench::Clock::now();
        const Result current = run(n, sigma, samples, seed, alg, scratch, false);
        durations.push_back(
            std::chrono::duration_cast<std::chrono::nanoseconds>(bench::Clock::now() - begin)
                .count());
        check(expected, current);
    }
    std::vector<Result> profiles;
    for (int repeat = 0; repeat < profile_repeats; ++repeat) {
        profiles.push_back(run(n, sigma, samples, seed, alg, scratch, true));
        check(expected, profiles.back());
    }
    std::sort(durations.begin(), durations.end());
    const auto total = durations[durations.size() / 2];
    auto phase = [&](auto selector) {
        std::vector<std::int64_t> values;
        for (const auto &p : profiles)
            values.push_back(selector(p));
        std::sort(values.begin(), values.end());
        return values[values.size() / 2];
    };
    std::cout << std::setprecision(17) << n << ',' << sigma << ',' << samples << ',' << repeats
              << ',' << seed << ',' << method << ',' << profile_repeats << ',' << total << ','
              << durations.front() << ',' << durations.back() << ',' << expected.outputs << ','
              << expected.checksum << ',' << expected.input_hash << ','
              << static_cast<double>(total) / expected.outputs << ','
              << phase([](const Result &p) { return p.generation_ns; }) << ','
              << phase([](const Result &p) { return p.phase.scratch_reset_ns; }) << ','
              << phase([](const Result &p) { return p.phase.doubled_text_ns; }) << ','
              << phase([](const Result &p) { return p.phase.coverage_init_ns; }) << ','
              << phase([](const Result &p) { return p.phase.sa_build_ns; }) << ','
              << phase([](const Result &p) { return p.phase.plcp_build_ns; }) << ','
              << phase([](const Result &p) { return p.phase.lcp_build_ns; }) << ','
              << phase([](const Result &p) { return p.phase.lz_candidate_build_ns; }) << ','
              << phase([](const Result &p) { return p.phase.lz_phrase_compare_ns; }) << ','
              << phase([](const Result &p) { return p.phase.lz_factor_postprocess_ns; }) << ','
              << phase([](const Result &p) { return p.phase.lz_bucket_init_ns; }) << ','
              << phase([](const Result &p) { return p.phase.lz_crossing_ns; }) << ','
              << phase([](const Result &p) { return p.phase.lz_propagation_ns; }) << ','
              << phase([](const Result &p) { return p.phase.indicator_finish_ns; }) << ','
              << phase([](const Result &p) { return p.scan_ns; }) << '\n';
}
