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
