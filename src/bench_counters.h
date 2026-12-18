#pragma once

// Machine-independent operation counters.
//
// Wall-clock alone cannot separate a constant-factor win from an asymptotic
// one, and it cannot tell an algorithmic regression apart from a cache effect.
// (The v1 data has both: every method grew 4.9-5.4x when n grew 4x from 256k to
// 1M, which is memory bandwidth, not algorithmics.)  Counting the operations
// each backend actually performs settles that question and is reproducible
// across machines.
//
// The counters exist only in the BENCH_COUNTERS build.  Timing binaries compile
// every macro below to nothing, so measured code is bit-identical to shipping
// code.

#ifdef BENCH_COUNTERS

#include <cstdint>

namespace bench_counters {

struct Counters {
    std::uint64_t char_cmp = 0;        // character comparisons in predicates
    std::uint64_t cells = 0;           // prefix/Z table entries written
    std::uint64_t coverage_marks = 0;  // rotations marked bordered
    std::uint64_t coverage_probes = 0; // RotationCoverage::add calls
    std::uint64_t repetitions = 0;     // maximal repetitions reported
    std::uint64_t lz_factors = 0;      // LZ factors produced
    std::uint64_t ml_calls = 0;        // Main-Lorentz recursive calls
    std::uint64_t sa_calls = 0;        // suffix-array constructions
    std::uint64_t heuristic_chars = 0; // characters read by has_small_period

    void reset() { *this = Counters(); }
};

inline Counters &current() {
    static Counters counters;
    return counters;
}

} // namespace bench_counters

#define BENCH_COUNT(field, amount)                                                                 \
    (::bench_counters::current().field += static_cast<std::uint64_t>(amount))

#else

#define BENCH_COUNT(field, amount) ((void)0)

#endif // BENCH_COUNTERS
