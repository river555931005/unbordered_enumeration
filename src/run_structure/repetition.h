#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>
#include <tuple>
#include "../string_utils/KMP_LP.h"
#include "../string_utils/suffix_tree.h"

enum class RepetitionAlgorithm {
    Auto,
    LzFactorization,
    MainLorentz,
    LyndonTree,
    // Runs from Lyndon roots, with the next-smaller-suffix array built by a
    // stack instead of a suffix array (Ellert-Fischer style).  The suffix-array
    // backends carry libsais's fixed cost -- 8.3 us on a 17-byte input,
    // independent of size -- which rules them out entirely at short lengths.
    NssRuns,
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
        return (indicator_[static_cast<std::size_t>(rotation) >> 6]
                >> (rotation & 63)) & 1ULL;
    }

    // Compatibility shim for callers still holding std::vector<bool>.
    void to_vector(std::vector<bool> &out) const;

    // Buffers below are public because the detection routines in
    // repetition.cpp borrow them directly; they are not part of the API.
    std::string doubled;                  // word + word + '$'
    CrossingWorkspace workspace;
    std::vector<std::uint8_t> bordered;
    std::vector<int> next_uncovered;
    std::vector<std::uint64_t> indicator_;
    int word_length_ = 0;
};

void find_right_repetition(const int offset, const std::string &left, const std::string &right, std::vector<std::tuple<int, int, int>> &results);
void find_left_repetition(const int offset, const std::string &left, const std::string &right, std::vector<std::tuple<int, int, int>> &results);
void find_all_repetition(const std::string &text, std::vector<std::tuple<int, int, int>> &results);
void find_all_repetition_main_lorentz(const std::string &text, std::vector<std::tuple<int, int, int>> &results);

// Builds the existing unbordered-rotation indicator without materializing the
// final flattened repetition list. 0 means bordered and 1 means unbordered.
void find_unbordered_rotation_indicators(
    const std::string &text,
    int word_length,
    RepetitionAlgorithm algorithm,
    std::vector<bool> &indicator
);

// Allocation-free path: builds the doubled text and the indicator inside
// `scratch`, which the caller reuses across words.  Same algorithms, same
// results as the routine above -- only the storage differs.
void find_unbordered_rotations(
    std::string_view word,
    RepetitionAlgorithm algorithm,
    RotationScratch &scratch
);
