#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

enum class RepetitionAlgorithm {
    Auto,
    LzFactorization,
    LzSharedCrossing,
    LzNoLcp,
    LzNoLcpSharedCrossing,
    LzNoLcpStack,
    LzNoLcpStackSharedCrossing,
    LzSparseTransitions,
    MainLorentz,
    LyndonTree,
    // Runs from Lyndon roots, with the next-smaller-suffix array built by a
    // stack instead of a suffix array (Ellert-Fischer style).  The suffix-array
    // backends carry libsais's fixed cost -- 8.3 us on a 17-byte input,
    // independent of size -- which rules them out entirely at short lengths.
    NssRuns,
    // Opt-in experiments: Auto and all six existing LZ variants are unchanged.
    LzStackSharedReuse,
    LzStackSharedLogical,
    LzStackSharedFused,
    LzStackSharedReuseFused,
    EllertFischerRuns,
};

// Scratch shared by the Main-Lorentz style crossing searches.
struct CrossingWorkspace {
    std::vector<int> lp;
    std::vector<int> ls;
    std::vector<int> pattern;
};

// Reusable per-word state for unbordered-rotation detection.
//
// Enumeration calls the indicator routine once per Lyndon word -- tens of
// millions of times -- so anything allocated per call is paid that many times.
// At n = 16 the algorithmic work is roughly 16 units; measured cost was
// dominated by container churn instead.  Holding every buffer here and reusing
// it across words removes that without touching the algorithms or their
// complexity.
class RotationScratch {
  public:
    // Sizes every buffer for a word of this length.  After the first word of a
    // given length no allocation happens at all.
    void reset(int word_length);

    int word_length() const { return word_length_; }

    bool is_unbordered(int rotation) const {
        return (indicator_[static_cast<std::size_t>(rotation) >> 6] >> (rotation & 63)) & 1ULL;
    }

    // The sparse-transition backend already discovers the unbordered
    // rotations one by one while filling the complete indicator.  Exposing
    // that exact list lets enumeration consumers avoid scanning all n bits a
    // second time.  Other backends leave the list invalid and retain the
    // ordinary full-indicator scan.
    bool has_sparse_unbordered_rotations() const { return sparse_unbordered_rotations_valid_; }
    const std::vector<int> &sparse_unbordered_rotations() const {
        return sparse_unbordered_rotations_;
    }

    // Compatibility shim for callers still holding std::vector<bool>.
    void to_vector(std::vector<bool> &out) const;

    // Buffers below are public because the detection routines in
    // repetition.cpp borrow them directly; they are not part of the API.
    std::string doubled; // word + word + '$'
    CrossingWorkspace workspace;
    std::vector<std::uint8_t> bordered;
    std::vector<int> next_uncovered;
    std::vector<std::uint64_t> indicator_;
    std::vector<int> sparse_unbordered_rotations_;
    std::vector<std::uint8_t> ef_text;
    bool sparse_unbordered_rotations_valid_ = false;
    int word_length_ = 0;
};

// Opt-in timings for the optimized Master/LZ path. Normal enumeration uses
// find_unbordered_rotations() and therefore pays no profiling-clock overhead.
struct MasterPhaseProfile {
    std::int64_t scratch_reset_ns = 0;
    std::int64_t doubled_text_ns = 0;
    std::int64_t coverage_init_ns = 0;
    std::int64_t sa_build_ns = 0;
    std::int64_t plcp_build_ns = 0;
    std::int64_t lcp_build_ns = 0;
    std::int64_t lz_candidate_build_ns = 0;
    std::int64_t lz_phrase_compare_ns = 0;
    std::int64_t lz_factor_postprocess_ns = 0;
    std::int64_t lz_bucket_init_ns = 0;
    std::int64_t lz_crossing_ns = 0;
    std::int64_t lz_propagation_ns = 0;
    std::int64_t indicator_finish_ns = 0;
    std::int64_t runs_build_ns = 0;
    std::int64_t runs_coverage_ns = 0;
};

void find_right_repetition(const int offset, const std::string &left, const std::string &right,
                           std::vector<std::tuple<int, int, int>> &results);
void find_left_repetition(const int offset, const std::string &left, const std::string &right,
                          std::vector<std::tuple<int, int, int>> &results);
void find_all_repetition(const std::string &text, std::vector<std::tuple<int, int, int>> &results);
void find_all_repetition_main_lorentz(const std::string &text,
                                      std::vector<std::tuple<int, int, int>> &results);

// Builds the existing unbordered-rotation indicator without materializing the
// final flattened repetition list. 0 means bordered and 1 means unbordered.
void find_unbordered_rotation_indicators(const std::string &text, int word_length,
                                         RepetitionAlgorithm algorithm,
                                         std::vector<bool> &indicator);

// Allocation-free path: builds the doubled text and the indicator inside
// `scratch`, which the caller reuses across words.  Same algorithms, same
// results as the routine above -- only the storage differs.
void find_unbordered_rotations(std::string_view word, RepetitionAlgorithm algorithm,
                               RotationScratch &scratch);

void find_unbordered_rotations_profiled_master(
    std::string_view word, RotationScratch &scratch, MasterPhaseProfile &profile,
    RepetitionAlgorithm algorithm = RepetitionAlgorithm::LzFactorization);
