// Complete exact-length enumeration. Generation, algorithm initialization,
// intermediate Duval states, and full output copies are inside the timer.
// The fixed-size reusable RAM sink is allocated before timing; no disk I/O.
#include "bench_common.h"
#include "nielsen_enumeration.h"
#include "run_structure/repetition.h"
#include "uniform_enumeration.h"

#include <cstring>
#include <iomanip>
#include <iostream>
#include <limits>
#include <string_view>

#if defined(_WIN32)
#include <psapi.h>
#elif defined(__linux__)
#include <sys/resource.h>
#endif

namespace {

#if defined(ENUM_INLINE_OUTPUT)
#define ENUM_NOINLINE
#elif defined(__GNUC__) || defined(__clang__)
#define ENUM_NOINLINE __attribute__((noinline))
#else
#define ENUM_NOINLINE __declspec(noinline)
#endif

void observe_memory(const void *address) {
#if defined(__GNUC__) || defined(__clang__)
    // Every emitted record must really be copied, even when the consumer
    // subsequently reuses the buffer. This emits no machine instruction.
    asm volatile("" : : "r"(address) : "memory");
#else
    (void)address;
    _ReadWriteBarrier();
#endif
}

class OutputBuffer {
  public:
    explicit OutputBuffer(bool materialize) : materialize_(materialize), buffer_(8 * 1024 * 1024) {}
    void reset() {
        used_ = 0;
        bytes_ = 0;
        block_hash_ = bench::kFnvOffset;
    }
    ENUM_NOINLINE void write(std::string_view word, const std::uint64_t *indicator = nullptr,
                             std::size_t indicator_bytes = 0) {
        const std::size_t size = word.size() + indicator_bytes;
        bytes_ += size;
        if (!materialize_)
            return;
        if (size > buffer_.size())
            throw std::length_error("record exceeds output buffer");
        if (used_ + size > buffer_.size()) {
            // A small sample per completed block is observable validation work,
            // included in timing. Full final-buffer hashing is outside timing.
            for (std::size_t pos = 0; pos + 8 <= used_; pos += 4096) {
                std::uint64_t sample;
                std::memcpy(&sample, buffer_.data() + pos, sizeof(sample));
                block_hash_ = (block_hash_ ^ sample) * bench::kFnvPrime;
            }
            observe_memory(buffer_.data());
            used_ = 0;
        }
        std::memcpy(buffer_.data() + used_, word.data(), word.size());
        if (indicator_bytes)
            std::memcpy(buffer_.data() + used_ + word.size(), indicator, indicator_bytes);
        used_ += size;
        observe_memory(buffer_.data());
    }
    std::uint64_t bytes() const { return bytes_; }
    std::uint64_t digest() const {
        return materialize_ ? bench::hash_bytes(block_hash_, buffer_.data(), used_) : 0;
    }

  private:
    bool materialize_;
    std::vector<unsigned char> buffer_;
    std::size_t used_ = 0;
    std::uint64_t bytes_ = 0, block_hash_ = bench::kFnvOffset;
};

struct Result {
    std::uint64_t outputs = 0, records = 0, states = 0, workspace = 0;
    std::uint64_t initialized = 0, refreshed = 0, comparisons = 0, suffix_positions = 0;
};

std::uint64_t expected_outputs(int n, int sigma) {
    std::vector<std::uint64_t> counts(static_cast<std::size_t>(n) + 1, 1);
    for (int m = 1; m <= n; ++m) {
        if (counts[m - 1] > std::numeric_limits<std::uint64_t>::max() / sigma)
            throw std::overflow_error("output counter would overflow");
        counts[m] = counts[m - 1] * sigma - ((m & 1) ? 0 : counts[m / 2]);
    }
    return counts[n];
}

std::uint64_t bit_count(const std::vector<std::uint64_t> &indicator) {
    std::uint64_t result = 0;
    for (auto bits : indicator) {
#if defined(__GNUC__) || defined(__clang__)
        result += __builtin_popcountll(bits);
#else
        while (bits) {
            bits &= bits - 1;
            ++result;
        }
#endif
    }
    return result;
}

// Independent implementation of the same Duval order for the existing LZ
// backends. Parents are generated and processed immediately, never precomputed.
template <typename Visitor> std::uint64_t duval_parents(int n, int sigma, Visitor visitor) {
    std::string word(n, 'a');
    int d = 1;
    std::uint64_t states = 0;
    for (;;) {
        ++states;
        if (d == n)
            visitor(std::string_view(word));
        int j = n - 1;
        while (j >= 0 && word[j] == 'a' + sigma - 1)
            --j;
        if (j < 0)
            return states;
        ++word[j];
        d = j + 1;
        for (int pos = d; pos < n; ++pos)
            word[pos] = word[pos - d];
    }
}

template <bool Count> Result run_uniform(int n, int sigma, OutputBuffer &sink) {
    Result result;
    UniformUnborderedEnumerator<Count> state(n, sigma);
    do {
        ++result.states;
        if (state.is_output_parent()) {
            const auto &bits = state.indicator();
            result.outputs += bit_count(bits);
            ++result.records;
            sink.write(state.word(), bits.data(), bits.size() * sizeof(std::uint64_t));
        }
    } while (state.advance());
    result.workspace = state.workspace_bytes();
    if constexpr (Count) {
        const auto &c = state.counters();
        result.initialized = c.initialized;
        result.refreshed = c.refreshed;
        result.comparisons = c.comparisons;
        result.suffix_positions = c.suffix_positions;
    }
    return result;
}

Result run(int n, int sigma, const std::string &method, OutputBuffer &sink) {
    if (method == "uniform")
        return run_uniform<false>(n, sigma, sink);
    if (method == "uniform-counted")
        return run_uniform<true>(n, sigma, sink);
    Result result;
    if (method == "nielsen") {
        enumerate_nielsen_exact(n, sigma, [&](std::string_view word) {
            sink.write(word);
            ++result.outputs;
            ++result.records;
        });
        return result;
    }
    RepetitionAlgorithm algorithm;
    if (method == "lz-shared")
        algorithm = RepetitionAlgorithm::LzNoLcpSharedCrossing;
    else if (method == "lz-stack")
        algorithm = RepetitionAlgorithm::LzNoLcpStackSharedCrossing;
    else
        throw std::invalid_argument("unknown method");
    RotationScratch scratch;
    result.states = duval_parents(n, sigma, [&](std::string_view word) {
        find_unbordered_rotations(word, algorithm, scratch);
        result.outputs += bit_count(scratch.indicator_);
        ++result.records;
        sink.write(word, scratch.indicator_.data(),
                   scratch.indicator_.size() * sizeof(std::uint64_t));
    });
    return result;
}

std::uint64_t peak_rss_bytes() {
#if defined(_WIN32)
    PROCESS_MEMORY_COUNTERS counters{};
    if (GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof(counters)))
        return counters.PeakWorkingSetSize;
#elif defined(__linux__)
    struct rusage usage{};
    if (getrusage(RUSAGE_SELF, &usage) == 0)
        return static_cast<std::uint64_t>(usage.ru_maxrss) * 1024;
#endif
    return 0;
}

} // namespace

int main(int argc, char **argv) {
    try {
        int n = 12, sigma = 2, repeats = 3, warmup = 1, core = 2;
        std::string method = "uniform", sink_name = "memory";
        for (int i = 1; i < argc; i += 2) {
            if (i + 1 == argc)
                throw std::invalid_argument("options require values");
            const std::string key = argv[i], value = argv[i + 1];
            if (key == "--n")
                n = std::stoi(value);
            else if (key == "--sigma")
                sigma = std::stoi(value);
            else if (key == "--method")
                method = value;
            else if (key == "--sink")
                sink_name = value;
            else if (key == "--repeats")
                repeats = std::stoi(value);
            else if (key == "--warmup")
                warmup = std::stoi(value);
            else if (key == "--core")
                core = std::stoi(value);
            else
                throw std::invalid_argument("unknown option: " + key);
        }
        if (n < 1 || sigma < 2 || sigma > 26 || repeats < 1 || warmup < 0 || warmup > 1 ||
            (sink_name != "memory" && sink_name != "none"))
            throw std::invalid_argument("invalid arguments");
        if (core >= static_cast<int>(sizeof(std::size_t) * 8) || !bench::pin_to_core(core))
            throw std::runtime_error("cannot pin process to requested core");
        const auto expected = expected_outputs(n, sigma);
        OutputBuffer sink(sink_name == "memory");
        Result reference;
        std::uint64_t digest = 0, bytes = 0;
        std::vector<std::int64_t> durations;
        for (int iteration = -warmup; iteration < repeats; ++iteration) {
            sink.reset();
            const auto begin = bench::Clock::now();
            const Result current = run(n, sigma, method, sink);
            const auto elapsed =
                std::chrono::duration_cast<std::chrono::nanoseconds>(bench::Clock::now() - begin)
                    .count();
            const auto current_digest = sink.digest(); // Excluded from timing.
            if (current.outputs != expected)
                throw std::runtime_error("output count differs from exact recurrence");
            if (iteration == -warmup) {
                reference = current;
                digest = current_digest;
                bytes = sink.bytes();
            } else if (current.records != reference.records || sink.bytes() != bytes ||
                       current_digest != digest) {
                throw std::runtime_error("nondeterministic output stream");
            }
            if (iteration >= 0)
                durations.push_back(elapsed);
        }
        auto sorted = durations;
        std::sort(sorted.begin(), sorted.end());
        std::cout << std::setprecision(17) << "{\"method\":\"" << method << "\",\"sink\":\""
                  << sink_name << "\",\"n\":" << n << ",\"sigma\":" << sigma
                  << ",\"repeats\":" << repeats << ",\"warmup\":" << warmup
                  << ",\"outputs\":" << reference.outputs << ",\"records\":" << reference.records
                  << ",\"states\":" << reference.states << ",\"bytes\":" << bytes
                  << ",\"digest\":" << digest << ",\"median_ns\":" << sorted[sorted.size() / 2]
                  << ",\"min_ns\":" << sorted.front() << ",\"max_ns\":" << sorted.back()
                  << ",\"ns_per_output\":"
                  << static_cast<double>(sorted[sorted.size() / 2]) / reference.outputs
                  << ",\"workspace_bytes\":" << reference.workspace
                  << ",\"peak_rss_bytes\":" << peak_rss_bytes()
                  << ",\"initialized\":" << reference.initialized
                  << ",\"refreshed\":" << reference.refreshed
                  << ",\"comparisons\":" << reference.comparisons
                  << ",\"suffix_positions\":" << reference.suffix_positions
                  << ",\"durations_ns\":[";
        for (std::size_t i = 0; i < durations.size(); ++i)
            std::cout << (i ? "," : "") << durations[i];
        std::cout << "]}\n";
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
