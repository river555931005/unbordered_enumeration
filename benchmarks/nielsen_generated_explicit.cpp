// Sample native even-level Nielsen expansion with complete explicit strings.
// Parent rejection sampling is inside timing. Each child is observed and freed,
// rather than retaining an entire level (which would use >10 GiB at 2^24/26).
#include "bench_common.h"
#include "string_utils/KMP_unbordered.h"

#include <iomanip>
#include <iostream>
#include <limits>
#include <set>

#if defined(_MSC_VER)
#include <intrin.h>
#endif

namespace {
struct Result {
    std::uint64_t outputs = 0, checksum = bench::kFnvOffset;
    std::uint64_t input_hash = bench::kFnvOffset, trials = 0;
    std::int64_t generation_ns = 0, expansion_ns = 0;
};

void observe(const std::string &word) {
#if defined(__GNUC__) || defined(__clang__)
    asm volatile("" : : "r"(word.data()), "r"(word.size()) : "memory");
#else
    (void)word;
    _ReadWriteBarrier();
#endif
}

template <typename Consumer> void expand(const std::string &parent, int sigma, Consumer consume) {
    const int half = static_cast<int>(parent.size()) / 2;
    for (int a = 0; a < sigma; ++a) {
        for (int b = 0; b < sigma; ++b) {
            const char first = static_cast<char>('a' + a);
            const char second = static_cast<char>('a' + b);
            // Preserve the native substrings and short-circuit predicate.
            if (first != parent.back() || second != parent.front() ||
                parent.substr(1, half - 1) != parent.substr(half, half - 1)) {
                std::string child = parent.substr(0, half);
                child.push_back(first);
                child.push_back(second);
                child += parent.substr(half, half);
                consume(child);
            }
        }
    }
}

Result run(int n, int sigma, int samples, unsigned seed, bool profile) {
    Result result;
    std::mt19937_64 random(static_cast<std::uint64_t>(seed) * 6364136223846793005ULL +
                           1442695040888963407ULL);
    std::uniform_int_distribution<int> letter(0, sigma - 1);
    for (int sample = 0; sample < samples; ++sample) {
        auto begin = profile ? bench::Clock::now() : bench::Clock::time_point{};
        std::string parent;
        do {
            ++result.trials;
            parent.assign(n - 2, 'a');
            for (char &value : parent)
                value = static_cast<char>('a' + letter(random));
        } while (!KMP_is_unbordered(parent));
        result.input_hash = bench::hash_bytes(result.input_hash, parent.data(), parent.size());
        if (profile) {
            result.generation_ns +=
                std::chrono::duration_cast<std::chrono::nanoseconds>(bench::Clock::now() - begin)
                    .count();
        }
        begin = profile ? bench::Clock::now() : bench::Clock::time_point{};
        expand(parent, sigma, [&](const std::string &child) {
            observe(child); // All n constructed bytes escape to the output consumer.
            ++result.outputs;
            result.checksum = bench::hash_u64(result.checksum, child.size());
            result.checksum =
                bench::hash_u64(result.checksum, static_cast<unsigned char>(child.front()));
            result.checksum = bench::hash_u64(result.checksum,
                                              static_cast<unsigned char>(child[child.size() / 2]));
            result.checksum =
                bench::hash_u64(result.checksum, static_cast<unsigned char>(child.back()));
        });
        if (profile) {
            result.expansion_ns +=
                std::chrono::duration_cast<std::chrono::nanoseconds>(bench::Clock::now() - begin)
                    .count();
        }
    }
    return result;
}

void check(const Result &a, const Result &b) {
    if (a.outputs != b.outputs || a.checksum != b.checksum || a.input_hash != b.input_hash ||
        a.trials != b.trials)
        throw std::runtime_error("Nielsen input/output mismatch between repeats");
}

void self_test() {
    std::uint64_t checked = 0;
    for (int sigma : {2, 3}) {
        for (int length : {2, 4, 6}) {
            int count = 1;
            for (int i = 0; i < length; ++i)
                count *= sigma;
            for (int encoded = 0; encoded < count; ++encoded) {
                std::string parent(length, 'a');
                int digits = encoded;
                for (char &value : parent) {
                    value = static_cast<char>('a' + digits % sigma);
                    digits /= sigma;
                }
                if (!KMP_is_unbordered(parent))
                    continue;
                std::set<std::string> actual, expected;
                expand(parent, sigma, [&](const std::string &child) {
                    if (!KMP_is_unbordered(child) || !actual.insert(child).second)
                        throw std::runtime_error("invalid or duplicate Nielsen child");
                    ++checked;
                });
                for (int a = 0; a < sigma; ++a) {
                    for (int b = 0; b < sigma; ++b) {
                        std::string child = parent.substr(0, length / 2);
                        child.push_back(static_cast<char>('a' + a));
                        child.push_back(static_cast<char>('a' + b));
                        child += parent.substr(length / 2);
                        if (KMP_is_unbordered(child))
                            expected.insert(child);
                    }
                }
                if (actual != expected)
                    throw std::runtime_error("Nielsen expansion differs from KMP oracle");
            }
        }
    }
    std::cout << "PASS: " << checked << " native explicit children checked against KMP\n";
}
} // namespace

int main(int argc, char **argv) {
    try {
        if (argc == 2 && std::string(argv[1]) == "--self-test") {
            self_test();
            return 0;
        }
        if (argc != 7) {
            std::cerr << "usage: nielsen_generated_explicit n sigma samples repeats seed core\n";
            return 2;
        }
        const int n = std::stoi(argv[1]), sigma = std::stoi(argv[2]);
        const int samples = std::stoi(argv[3]), repeats = std::stoi(argv[4]);
        const unsigned seed = static_cast<unsigned>(std::stoul(argv[5]));
        const int core = std::stoi(argv[6]);
        if (n < 4 || n % 2 != 0 || n > (std::numeric_limits<int>::max() - 1) / 2 || sigma < 2 ||
            sigma > 26 || samples < 1 || repeats < 1)
            throw std::invalid_argument("invalid Nielsen benchmark arguments");
        if (!bench::pin_to_core(core))
            throw std::runtime_error("cannot pin benchmark process");
        const auto expected = run(n, sigma, samples, seed, false);
        std::vector<std::int64_t> durations;
        for (int repeat = 0; repeat < repeats; ++repeat) {
            const auto begin = bench::Clock::now();
            const auto current = run(n, sigma, samples, seed, false);
            durations.push_back(
                std::chrono::duration_cast<std::chrono::nanoseconds>(bench::Clock::now() - begin)
                    .count());
            check(expected, current);
        }
        const auto phases = run(n, sigma, samples, seed, true);
        check(expected, phases);
        std::sort(durations.begin(), durations.end());
        const auto total = durations[durations.size() / 2];
        std::cout << std::setprecision(17) << n << ',' << sigma << ',' << samples << ',' << repeats
                  << ',' << seed << ',' << total << ',' << durations.front() << ','
                  << durations.back() << ',' << expected.outputs << ',' << expected.checksum << ','
                  << expected.input_hash << ',' << expected.trials << ',' << phases.generation_ns
                  << ',' << phases.expansion_ns << ','
                  << static_cast<double>(total) / expected.outputs << ','
                  << expected.outputs * static_cast<std::uint64_t>(n) << '\n';
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
