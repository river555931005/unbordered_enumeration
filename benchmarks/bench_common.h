#pragma once

// Shared fixtures for the v2 unbordered-rotation benchmarks.
//
// Everything here is a pure function of (family, sigma, n, seed) so that every
// method process reconstructs bit-identical input without communicating.  The
// harness cross-checks this with word_hash.

#include "bench_counters.h"

#if defined(_WIN32)
#include <windows.h>
#elif defined(__linux__)
#include <sched.h>
#endif

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

namespace bench {

using Clock = std::chrono::steady_clock;

// Pin the process to one core.  Without it the scheduler migrates a
// single-threaded measurement mid-run and the cache it just warmed goes with
// it, which shows up as run-to-run spread rather than as anything about the
// algorithm.
inline bool pin_to_core(int core) {
    if (core < 0) return true;
#if defined(_WIN32)
    const DWORD_PTR mask = static_cast<DWORD_PTR>(1) << core;
    return SetProcessAffinityMask(GetCurrentProcess(), mask) != 0;
#elif defined(__linux__)
    cpu_set_t set;
    CPU_ZERO(&set);
    CPU_SET(core, &set);
    return sched_setaffinity(0, sizeof(set), &set) == 0;
#else
    (void)core;
    return true;
#endif
}

// ---------------------------------------------------------------- hashing --

constexpr std::uint64_t kFnvOffset = 1469598103934665603ULL;
constexpr std::uint64_t kFnvPrime = 1099511628211ULL;

inline std::uint64_t hash_bytes(std::uint64_t hash, const void *data, std::size_t size) {
    const auto *bytes = static_cast<const unsigned char *>(data);
    for (std::size_t index = 0; index < size; ++index) {
        hash ^= bytes[index];
        hash *= kFnvPrime;
    }
    return hash;
}

inline std::uint64_t hash_u64(std::uint64_t hash, std::uint64_t value) {
    return hash_bytes(hash, &value, sizeof(value));
}

// ------------------------------------------------ primitivity / rotation --

inline void prefix_function(const char *data, int length, std::vector<int> &prefix) {
    prefix.assign(length, 0);
    for (int index = 1; index < length; ++index) {
        int border = prefix[index - 1];
        BENCH_COUNT(cells, 1);
        while (border > 0 && data[index] != data[border]) {
            BENCH_COUNT(char_cmp, 1);
            border = prefix[border - 1];
        }
        BENCH_COUNT(char_cmp, 1);
        if (data[index] == data[border]) ++border;
        prefix[index] = border;
    }
}

inline bool is_primitive(const std::string &word) {
    const int length = static_cast<int>(word.size());
    if (length == 0) return false;
    std::vector<int> prefix;
    prefix_function(word.data(), length, prefix);
    const int period = length - prefix.back();
    return period == length || length % period != 0;
}

// Booth's least-rotation search, shared by every family.
inline int least_rotation(const std::string &word) {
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
            if (first <= second) first = second + 1;
        } else {
            second += offset + 1;
            if (second <= first) second = first + 1;
        }
        offset = 0;
    }
    return std::min(first, second);
}

inline std::string canonicalize(const std::string &word) {
    const int rotation = least_rotation(word);
    return word.substr(rotation) + word.substr(0, rotation);
}

inline std::string rotate(const std::string &word, int rotation) {
    return word.substr(rotation) + word.substr(0, rotation);
}

// ---------------------------------------------------------------- families --

enum class Family {
    Uniform,       // uniform random over sigma letters
    Fibonacci,     // factor of the infinite Fibonacci word (Sturmian, binary)
    ThueMorse,     // factor of the Thue-Morse word (overlap-free, binary)
    NearPeriodic,  // u^k truncated to n, then a small fraction of positions flipped
    AlmostUnary,   // a^(n-1) b : exactly one unbordered conjugate
};

inline const char *family_name(Family family) {
    switch (family) {
        case Family::Uniform: return "uniform";
        case Family::Fibonacci: return "fibonacci";
        case Family::ThueMorse: return "thue_morse";
        case Family::NearPeriodic: return "near_periodic";
        case Family::AlmostUnary: return "almost_unary";
    }
    return "?";
}

inline bool parse_family(const std::string &name, Family &out) {
    if (name == "uniform") { out = Family::Uniform; return true; }
    if (name == "fibonacci") { out = Family::Fibonacci; return true; }
    if (name == "thue_morse") { out = Family::ThueMorse; return true; }
    if (name == "near_periodic") { out = Family::NearPeriodic; return true; }
    if (name == "almost_unary") { out = Family::AlmostUnary; return true; }
    return false;
}

// Fibonacci, Thue-Morse and AlmostUnary are intrinsically binary; the sigma
// axis only varies Uniform and NearPeriodic.  The harness records the effective
// value so the CSV never claims an alphabet the word does not use.
inline int effective_sigma(Family family, int requested) {
    switch (family) {
        case Family::Fibonacci:
        case Family::ThueMorse:
        case Family::AlmostUnary:
            return 2;
        default:
            return requested;
    }
}

namespace detail {

inline char letter(int index) {
    static const char kAlphabet[] =
        "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ";
    return kAlphabet[index];
}

inline std::string fibonacci_prefix(std::size_t least_length) {
    std::string previous = "b";
    std::string current = "a";
    while (current.size() < least_length) {
        std::string next = current + previous;
        previous = std::move(current);
        current = std::move(next);
    }
    return current;
}

inline std::string thue_morse_prefix(std::size_t least_length) {
    std::string current = "a";
    while (current.size() < least_length) {
        std::string next = current;
        next.reserve(current.size() * 2);
        for (char value : current) next.push_back(value == 'a' ? 'b' : 'a');
        current += next;
    }
    return current;
}

// A length-n factor of a Sturmian or Thue-Morse word can be a proper power
// (for example "abaaba" is a Fibonacci prefix).  Slide the window instead of
// perturbing the word, which keeps every sampled word a genuine factor.
inline std::string first_primitive_factor(const std::string &source, int n) {
    const int limit = static_cast<int>(source.size()) - n;
    for (int offset = 0; offset <= limit; ++offset) {
        std::string candidate = source.substr(offset, n);
        if (is_primitive(candidate)) return candidate;
    }
    throw std::runtime_error("no primitive factor of the requested length");
}

}  // namespace detail

struct Workload {
    std::string word;        // primitive, canonicalized to its Lyndon rotation
    int rotation_start = 0;  // where the cyclic scan begins
    int sigma = 0;
    std::uint64_t word_hash = 0;
};

inline Workload make_workload(Family family, int requested_sigma, int n, unsigned seed) {
    if (n < 2) throw std::runtime_error("n must be at least 2");
    const int sigma = effective_sigma(family, requested_sigma);
    if (sigma < 2 || sigma > 52) throw std::runtime_error("sigma out of range");

    std::mt19937_64 generator(seed * 6364136223846793005ULL + 1442695040888963407ULL);
    std::uniform_int_distribution<int> letter_distribution(0, sigma - 1);
    std::string word;

    switch (family) {
        case Family::Uniform: {
            do {
                word.assign(n, 'a');
                for (char &value : word) value = detail::letter(letter_distribution(generator));
            } while (!is_primitive(word));
            break;
        }
        case Family::Fibonacci: {
            // 64 extra characters gives the window search room to slide.
            word = detail::first_primitive_factor(
                detail::fibonacci_prefix(static_cast<std::size_t>(n) + 64), n);
            break;
        }
        case Family::ThueMorse: {
            word = detail::first_primitive_factor(
                detail::thue_morse_prefix(static_cast<std::size_t>(n) + 64), n);
            break;
        }
        case Family::NearPeriodic: {
            const int period = std::max(2, n / 64);
            std::string base(period, 'a');
            for (char &value : base) value = detail::letter(letter_distribution(generator));
            word.reserve(n);
            while (static_cast<int>(word.size()) < n) {
                word += base.substr(0, std::min<std::size_t>(period, n - word.size()));
            }
            std::uniform_int_distribution<int> position(0, n - 1);
            const int flips = std::max(1, n / 100);  // 1% perturbation
            for (int attempt = 0; attempt < 64; ++attempt) {
                for (int flip = 0; flip < flips; ++flip) {
                    const int index = position(generator);
                    char replacement;
                    do {
                        replacement = detail::letter(letter_distribution(generator));
                    } while (sigma > 1 && replacement == word[index]);
                    word[index] = replacement;
                }
                if (is_primitive(word)) break;
            }
            if (!is_primitive(word)) throw std::runtime_error("near_periodic stayed imprimitive");
            break;
        }
        case Family::AlmostUnary: {
            word.assign(n - 1, 'a');
            word.push_back('b');
            break;
        }
    }

    Workload workload;
    workload.sigma = sigma;
    workload.word = canonicalize(word);

    // A dedicated stream so the start rotation never perturbs word sampling.
    std::mt19937_64 rotation_generator(seed * 2654435761ULL + 0x9e3779b97f4a7c15ULL);
    workload.rotation_start =
        static_cast<int>(rotation_generator() % static_cast<std::uint64_t>(n));

    std::uint64_t hash = kFnvOffset;
    hash = hash_bytes(hash, workload.word.data(), workload.word.size());
    hash = hash_u64(hash, static_cast<std::uint64_t>(workload.rotation_start));
    workload.word_hash = hash;
    return workload;
}

// -------------------------------------------------------------- accumulator --

// decide mode never materializes output, so the S = n operating point stays in
// O(n) memory instead of the Theta(n^2) an explicit listing would need.  That
// operating point is exactly what the implicit representation exists for.
struct AcceptSink {
    std::uint64_t hash = kFnvOffset;
    std::uint64_t count = 0;
    std::uint64_t scanned = 0;

    void accept_index(int rotation) {
        hash = hash_u64(hash, static_cast<std::uint64_t>(rotation));
        ++count;
    }
};

// ------------------------------------------------------------------ timing --

struct Timing {
    double nanoseconds_per_op = 0.0;
    std::uint64_t inner_iterations = 0;
};

// Repeat until the sample spans min_span_ms so that small S points are not
// buried in clock resolution.  A single operation that already exceeds the
// span runs exactly once, which is what every large configuration does.
template <typename Operation>
Timing time_operation(Operation operation, double min_span_ms = 5.0) {
    std::uint64_t iterations = 1;
    while (true) {
        const auto begin = Clock::now();
        for (std::uint64_t index = 0; index < iterations; ++index) operation();
        const auto end = Clock::now();
        const double elapsed_ns =
            std::chrono::duration<double, std::nano>(end - begin).count();
        if (elapsed_ns >= min_span_ms * 1e6 || iterations >= (1u << 20)) {
            Timing timing;
            timing.nanoseconds_per_op = elapsed_ns / static_cast<double>(iterations);
            timing.inner_iterations = iterations;
            return timing;
        }
        iterations *= 2;
    }
}

}  // namespace bench
