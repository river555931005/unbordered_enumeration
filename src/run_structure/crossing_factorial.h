#pragma once
#include "repetition.h"
#include <array>
#include <cstdint>
#include <string_view>

// Experimental only: bit 0 = left period cap, bit 1 = right period cap,
// bit 2 = deferred difference coverage. No SIMD or Auto selection changes.
namespace crossing_factorial {
enum Phase {
    Reset, Doubled, CoverageInit, SA, PostSA, BucketsInit, Crossing, Propagation,
    Finish, Release, LPright, LPtext, LSleft, LStext, LeftLoop, RightLoop,
    CrossReport, CrossStore, CrossCoverage, PropReport, PropStore, PropCoverage,
    PhaseCount
};
inline constexpr std::array<const char *, PhaseCount> phase_names = {
    "reset", "doubled", "coverage_init", "sa", "post_sa", "buckets_init",
    "crossing", "propagation", "finish", "release", "lp_right", "lp_text",
    "ls_left", "ls_text", "left_loop", "right_loop", "cross_report",
    "cross_store", "cross_coverage", "prop_report", "prop_store", "prop_coverage"
};
enum Counter {
    Boundaries, LeftCandidates, RightCandidates, LeftSkipped, RightSkipped,
    CrossCalls, PeriodRejected, CrossStored, PropStored, CoverageCalls,
    ValidIntervals, NewMarks, FindCalls, FindHops, DiffUpdates, Factors, CounterCount
};
inline constexpr std::array<const char *, CounterCount> counter_names = {
    "boundaries", "left_candidates", "right_candidates", "left_skipped", "right_skipped",
    "cross_calls", "period_rejected", "cross_stored", "prop_stored", "coverage_calls",
    "valid_intervals", "new_marks", "find_calls", "find_hops", "diff_updates", "factors"
};
struct Profile {
    std::array<std::int64_t, PhaseCount> ns{};
    std::array<std::uint64_t, CounterCount> counts{};
};
struct Scratch {
    RotationScratch rotations;
    std::vector<std::int64_t> difference;
};
void find(std::string_view word, unsigned mask, Scratch &scratch,
          Profile *profile = nullptr, bool detailed_callbacks = false);

// Test-only local boundary entry point: period filtering matches store().
void witnesses(std::string_view left, std::string_view right, int period_limit,
               unsigned mask, std::vector<std::tuple<int,int,int>> &out);
} // namespace crossing_factorial
