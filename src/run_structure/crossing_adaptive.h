#pragma once

#include "repetition.h"
#include <array>

// Opt-in experiment. No production dispatch or existing benchmark is changed.
namespace crossing_adaptive {
enum Phase { Reset, Doubled, CoverageInit, SA, PostSA, BucketsInit, Crossing,
             Propagation, Finish, Release, LeftPass, RightPass, Fallback, PhaseCount };
inline constexpr std::array<const char *, PhaseCount> phase_names = {
    "reset", "doubled", "coverage_init", "sa", "post_sa", "buckets_init", "crossing",
    "propagation", "finish", "release", "left_pass", "right_pass", "fallback"};
enum Counter { Boundaries, WindowCharacters, CharacterComparisons, LeftFallbacks,
               RightFallbacks, TableEntries, CrossStored, PropStored, Factors, Candidates, RejectedCandidates, ExactCandidates, CertificateLoads, CounterCount };
inline constexpr std::array<const char *, CounterCount> counter_names = {
    "boundaries", "window_characters", "character_comparisons", "left_fallbacks",
    "right_fallbacks", "table_entries", "cross_stored", "prop_stored", "factors", "candidates", "rejected_candidates", "exact_candidates", "certificate_loads"};
struct Profile {
    std::array<std::int64_t, PhaseCount> ns{};
    std::array<std::uint64_t, CounterCount> counts{};
};
enum class Method { SharedControl, Adaptive };
void find(std::string_view word, Method method, RotationScratch &scratch,
          Profile *profile = nullptr, bool detailed = false, unsigned budget_factor = 8);
// Reports exactly the same ordered triples as the existing two crossing calls.
// budget_factor == 0 deliberately exercises the fallback path.
void witnesses(std::string_view left, std::string_view right,
               std::vector<std::tuple<int, int, int>> &out,
               unsigned budget_factor = 8, Profile *profile = nullptr);
} // namespace crossing_adaptive
