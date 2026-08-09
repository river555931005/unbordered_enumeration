#pragma once

#include <string>
#include <cstddef>

// Recognize an unbordered word by reversing Nielsen's center-insertion
// characterization. Runs in O(n) time and O(n) auxiliary space.
bool nielsen_is_unbordered(const std::string &word);

// Equivalent recognition for the cyclic rotation beginning at rotation_start,
// without first materializing that rotation.
bool nielsen_is_unbordered_rotation(
    const std::string &word,
    std::size_t rotation_start
);

// Same recognition over an already-contiguous window of `length` characters.
// Benchmarks use this so every rotation predicate reads the same doubled
// buffer and none of them pays a wrap-around branch the others avoid.
bool nielsen_is_unbordered_ptr(const char *data, int length);
