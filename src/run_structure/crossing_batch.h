#pragma once

#include "repetition.h"
#include <array>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

// Opt-in research backend. Auto and every existing RepetitionAlgorithm path are
// unchanged. All methods run through one common pipeline
//   doubled text -> SA -> stack PSV/NSV LZ -> boundary crossing ->
//   propagation -> coverage/indicator
// and differ only where a factor says so.
//
// Factors (independent, each exact on its own and in every combination):
//   P  center-min propagation: the witness stream is absorbed into one array
//      M[c] = least half-length of a known square centred at c.  Replaces the
//      witness buckets, union-find coverage and witness translation.
//   T  two-ended certificate: when only one near-end q-block matched, the
//      other side is shorter than q; take it exactly (< q comparisons) and
//      require the matching side's q-block ending at p minus that value.
//   B  primitive-run batch exclusion: from the first right-crossing witness
//      (s,e,r) of a boundary (its period is the least period of [s,e]),
//      every non-multiple period in [2r-1, U] is excluded at once by
//      Fine-Wilf/primitive-root rotation distinctness, and multiples get a
//      closed-form exact witness without character comparisons.
//      Without P the exact witness stream is emitted; with P dominated
//      multiples are skipped (they cannot lower any M[c]).
namespace crossing_batch {

enum Phase {
    Reset, Doubled, Init, SA, PostSA, BucketsInit, Crossing, Paint, Propagation, Finish,
    Release, PhaseCount
};
inline constexpr std::array<const char *, PhaseCount> phase_names = {
    "reset", "doubled", "init", "sa", "post_sa", "buckets_init", "crossing", "paint",
    "propagation", "finish", "release"};

enum Counter {
    Factors, Boundaries, WindowCharacters, CharacterComparisons, LeftFallbacks, RightFallbacks,
    TableEntries, Candidates, Rejected, ExactCandidates, NearLoads, ShortSideCharacters, FarLoads,
    FarRejected,
    ShortRouted, BatchRuns, BatchExcluded, BatchClosedForm, CrossEmitted, ShortWitnesses, LongWitnesses, LongDominated,
    CenterWrites, PaintWrites, PropStored, PropScanned, PropImproved, CounterCount
};
inline constexpr std::array<const char *, CounterCount> counter_names = {
    "factors", "boundaries", "window_characters", "character_comparisons", "left_fallbacks",
    "right_fallbacks", "table_entries", "candidates", "rejected", "exact_candidates",
    "near_loads", "short_side_characters", "far_loads", "far_rejected", "short_routed", "batch_runs", "batch_excluded",
    "batch_closed_form", "cross_emitted", "short_witnesses", "long_witnesses", "long_dominated",
    "center_writes", "paint_writes", "prop_stored", "prop_scanned", "prop_improved"};

struct Profile {
    std::array<std::int64_t, PhaseCount> ns{};
    std::array<std::uint64_t, CounterCount> counts{};
};

// shared = old shared LP/LS tables, demand = existing demand crossing + period
// cap, sieve4 = existing certificate sieve (unchanged code, called through the
// common pipeline), combo = sieve4 boundary rewritten here with factors P,T,B.
enum class Method { Shared, Demand, Sieve4, Combo };
struct Config {
    Method method = Method::Combo;
    bool P = false, T = false, B = false;
};
// "shared", "demand", "sieve4", or "c" followed by three 0/1 digits for P,T,B.
bool parse_method(const std::string &name, Config &out);
std::string method_name(const Config &config);

// Timing modes. Timers and counters are never enabled in the same run.
enum Mode : unsigned {
    Plain = 0,    // uninstrumented
    Timers = 1,   // mutually exclusive phase timers only
    Counters = 2, // work counters only
    CoreOnly = 3  // SA+parse+crossing with a null reporter; indicator invalid
};

void find(std::string_view word, const Config &config, RotationScratch &scratch,
          Profile *profile = nullptr, unsigned mode = Plain, unsigned budget_factor = 8);

// Window length (a+b) from which a boundary takes the T/B code; shorter
// windows run the unchanged sieve4 boundary.  Test hooks take it as a
// parameter so that 0 forces the T/B code on every window.
inline constexpr int kRouteWindow = 256;

// ---- test hooks --------------------------------------------------------
// One boundary in isolation (window = left+right, boundary at |left|).
// skip_dominated is only legal together with P; tests use it to check the
// "stream minus dominated witnesses" relation.
void boundary_witnesses(std::string_view left, std::string_view right, int cap, bool T, bool B,
                        bool skip_dominated, std::vector<std::tuple<int, int, int>> &out,
                        unsigned budget_factor = 8,
                        std::size_t limit = std::numeric_limits<std::size_t>::max(),
                        Profile *profile = nullptr, int route_window = 0);
// Ordered crossing witnesses, then ordered propagated witnesses, of the
// bucket (non-P) pipeline, with stop-on-complete disabled.
void witness_streams(std::string_view word, const Config &config,
                     std::vector<std::tuple<int, int, int>> &crossing,
                     std::vector<std::tuple<int, int, int>> &propagated, unsigned budget_factor = 8,
                     int route_window = kRouteWindow);
// Final P-world array M over the doubled text (INT_MAX = no square found).
void center_minimum(std::string_view word, bool T, bool B, std::vector<int> &M,
                    unsigned budget_factor = 8, int route_window = kRouteWindow);

} // namespace crossing_batch
