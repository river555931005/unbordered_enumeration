#include "nielsen_unbordered.h"

#include "../bench_counters.h"

#include <algorithm>
#include <vector>

namespace {

std::vector<int> z_function(const std::vector<int> &values) {
    const int size = static_cast<int>(values.size());
    std::vector<int> z(size, 0);
    for (int index = 1, left = 0, right = 0; index < size; ++index) {
        if (index <= right) {
            z[index] = std::min(right - index + 1, z[index - left]);
        }
        BENCH_COUNT(cells, 1);
        while (index + z[index] < size && values[z[index]] == values[index + z[index]]) {
            BENCH_COUNT(char_cmp, 1);
            ++z[index];
        }
        BENCH_COUNT(char_cmp, 1);
        if (index + z[index] - 1 > right) {
            left = index;
            right = index + z[index] - 1;
        }
    }
    return z;
}

template <typename CharacterAt>
bool nielsen_is_unbordered_view(int length, CharacterAt character_at) {
    if (length <= 1) return true;

    BENCH_COUNT(char_cmp, 1);
    if (character_at(0) == character_at(length - 1)) return false;

    const int half = length / 2;
    if (half <= 1) return true;

    const int right_prefix_size = half - 1;
    const int left_interior_size = half - 2;
    std::vector<int> comparison;
    comparison.reserve(right_prefix_size + 1 + left_interior_size);

    for (int index = length - 2; index >= length - half; --index) {
        comparison.push_back(static_cast<unsigned char>(character_at(index)) + 1);
    }
    comparison.push_back(0);
    for (int index = half - 2; index >= 1; --index) {
        comparison.push_back(static_cast<unsigned char>(character_at(index)) + 1);
    }

    const std::vector<int> z = z_function(comparison);
    const int left_reversed_offset = right_prefix_size + 1;

    for (int insertion_level = 2; insertion_level <= half; ++insertion_level) {
        const int interior_length = insertion_level - 2;
        bool interiors_equal = true;
        if (interior_length > 0) {
            const int suffix_offset = left_interior_size - interior_length;
            interiors_equal = z[left_reversed_offset + suffix_offset] >= interior_length;
        }

        BENCH_COUNT(char_cmp, 2);
        const bool nielsen_condition =
            character_at(insertion_level - 1) != character_at(length - 1) ||
            character_at(length - insertion_level) != character_at(0) ||
            !interiors_equal;
        if (!nielsen_condition) return false;
    }
    return true;
}

}  // namespace

bool nielsen_is_unbordered(const std::string &word) {
    const int length = static_cast<int>(word.size());
    return nielsen_is_unbordered_view(
        length,
        [&word](int index) { return word[index]; }
    );
}

bool nielsen_is_unbordered_ptr(const char *data, int length) {
    return nielsen_is_unbordered_view(
        length,
        [data](int index) { return data[index]; }
    );
}

bool nielsen_is_unbordered_rotation(
    const std::string &word,
    std::size_t rotation_start
) {
    const int length = static_cast<int>(word.size());
    if (length == 0) return true;
    const int normalized = static_cast<int>(rotation_start % word.size());
    return nielsen_is_unbordered_view(
        length,
        [&word, length, normalized](int index) {
            int absolute = normalized + index;
            if (absolute >= length) absolute -= length;
            return word[absolute];
        }
    );
}
