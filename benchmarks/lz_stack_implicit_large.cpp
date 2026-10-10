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

struct Method {
    Method(const char *method_name, RepetitionAlgorithm selected_algorithm)
        : name(method_name), algorithm(selected_algorithm) {}

    const char *name;
    RepetitionAlgorithm algorithm;
    RotationScratch scratch;
    std::vector<std::int64_t> elapsed_ns;
    std::uint64_t outputs = 0;
    std::uint64_t checksum = bench::kFnvOffset;
};

struct RunResult {
    std::uint64_t outputs = 0;
    std::uint64_t checksum = bench::kFnvOffset;
};

RunResult run_once(const std::vector<char> &flat, int length, int samples, Method &method) {
    RunResult result;
    const char *base = flat.data();
    for (int sample = 0; sample < samples; ++sample) {
        const std::string_view word(base + static_cast<std::size_t>(sample) * length,
                                    static_cast<std::size_t>(length));
        implicit_enumeration_single_word(word, method.scratch, method.algorithm);
        for (int rotation = 0; rotation < length; ++rotation) {
            if (method.scratch.is_unbordered(rotation)) {
                ++result.outputs;
                result.checksum = bench::hash_u64(
                    result.checksum, static_cast<std::uint64_t>(sample) * length + rotation);
            }
        }
    }
    return result;
}

std::int64_t median(std::vector<std::int64_t> values) {
    std::sort(values.begin(), values.end());
    return values[values.size() / 2];
}

} // namespace

int main(int argc, char **argv) {
    if (argc != 7) {
        std::cerr << "usage: lz_stack_implicit_large <n> <sigma> <samples> <repeats> <seed> "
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

    std::array<Method, 3> methods{{
        Method("original-lz", RepetitionAlgorithm::LzFactorization),
        Method("no-lcp-reverse", RepetitionAlgorithm::LzNoLcpSharedCrossing),
        Method("no-lcp-stack", RepetitionAlgorithm::LzNoLcpStackSharedCrossing),
    }};

    // Warm every method's reusable scratch and establish the common output set
    // outside the timed region.
    for (Method &method : methods) {
        const RunResult warm = run_once(flat, length, samples, method);
        method.outputs = warm.outputs;
        method.checksum = warm.checksum;
    }
    for (std::size_t index = 1; index < methods.size(); ++index) {
        if (methods[index].outputs != methods[0].outputs ||
            methods[index].checksum != methods[0].checksum) {
            throw std::runtime_error("methods disagree on implicit outputs");
        }
    }

    for (int repeat = 0; repeat < repeats; ++repeat) {
        // Rotate execution order so frequency and thermal drift are not tied
        // to one implementation.
        for (int slot = 0; slot < static_cast<int>(methods.size()); ++slot) {
            Method &method = methods[(repeat + slot) % methods.size()];
            const auto begin = Clock::now();
            const RunResult current = run_once(flat, length, samples, method);
            const auto elapsed =
                std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - begin).count();
            if (current.outputs != method.outputs || current.checksum != method.checksum) {
                throw std::runtime_error("nondeterministic output set");
            }
            method.elapsed_ns.push_back(elapsed);
        }
    }

    for (const Method &method : methods) {
        const std::int64_t total_ns = median(method.elapsed_ns);
        std::cout << length << ',' << sigma << ',' << samples << ',' << repeats << ','
                  << method.name << ',' << total_ns << ','
                  << static_cast<double>(total_ns) / samples << ',' << method.outputs << ','
                  << static_cast<double>(method.outputs) / samples << ','
                  << static_cast<double>(total_ns) / method.outputs << ',' << method.checksum
                  << '\n';
    }
}
