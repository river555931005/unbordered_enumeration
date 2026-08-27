#include "enumeration.h"

#include <cstddef>
#include <utility>

namespace {

constexpr char kLowercaseAlphabet[] = "abcdefghijklmnopqrstuvwxyz";

} // namespace

void KMP_enumeration(const std::vector<std::string> &lyndon_words,
                     std::vector<std::string> &results) {
    for (const auto &word : lyndon_words) {
        const int length = static_cast<int>(word.size());
        for (int rotation = 0; rotation < length; ++rotation) {
            std::string shift = word.substr(rotation, length - rotation) + word.substr(0, rotation);
            if (KMP_is_unbordered(shift)) {
                results.push_back(std::move(shift));
            }
        }
    }
}

void implicit_enumeration(const std::vector<std::string> &lyndon_words,
                          std::vector<std::string> &results,
                          std::vector<std::vector<bool>> &indicators) {
    for (const auto &word : lyndon_words) {
        implicit_enumeration_single_word(word, results, indicators);
    }
}

// indicators = 0 -- border; 1 -- unbordered
void implicit_enumeration_single_word(const std::string &word, std::vector<std::string> &results,
                                      std::vector<std::vector<bool>> &indicators,
                                      RepetitionAlgorithm algorithm) {
    const std::string doubled_text = word + word + '$';
    const int word_length = static_cast<int>(word.size());

    results.push_back(word);

    std::vector<bool> indicator;
    find_unbordered_rotation_indicators(doubled_text, word_length, algorithm, indicator);
    indicators.push_back(std::move(indicator));
}

void implicit_enumeration_single_word(std::string_view word, RotationScratch &scratch,
                                      RepetitionAlgorithm algorithm) {
    find_unbordered_rotations(word, algorithm, scratch);
}

void nielsen_enumeration(int length, int alphabet_size, std::vector<std::string> &lyndon_words) {
    if (length == 1) {
        for (int i = 0; i < alphabet_size; ++i) {
            lyndon_words.emplace_back(1, kLowercaseAlphabet[i]);
        }
    } else {
        for (int i = 0; i < alphabet_size; ++i) {
            lyndon_words.emplace_back(1, kLowercaseAlphabet[i]);
        }
        for (int i = 0; i < alphabet_size; ++i) {
            for (int j = 0; j < alphabet_size; ++j) {
                if (i != j) {
                    lyndon_words.push_back(std::string(1, kLowercaseAlphabet[i]) +
                                           std::string(1, kLowercaseAlphabet[j]));
                }
            }
        }

        int range_begin = alphabet_size;
        int range_end = static_cast<int>(lyndon_words.size());
        int current_length = 3;
        while (current_length <= length) {
            if (current_length % 2 != 0) {
                for (int i = range_begin; i < range_end; ++i) {
                    for (int j = 0; j < alphabet_size; ++j) {
                        lyndon_words.push_back(lyndon_words[i].substr(0, (current_length - 1) / 2) +
                                               kLowercaseAlphabet[j] +
                                               lyndon_words[i].substr((current_length - 1) / 2,
                                                                      (current_length - 1) / 2));
                    }
                }
            } else {
                const int next_range_begin = static_cast<int>(lyndon_words.size());
                for (int i = range_begin; i < range_end; ++i) {
                    for (int j = 0; j < alphabet_size; ++j) {
                        for (int k = 0; k < alphabet_size; ++k) {
                            if (kLowercaseAlphabet[j] != lyndon_words[i][current_length - 3] ||
                                kLowercaseAlphabet[k] != lyndon_words[i][0] ||
                                lyndon_words[i].substr(1, ((current_length - 2) / 2) - 1) !=
                                    lyndon_words[i].substr((current_length - 2) / 2,
                                                           (current_length - 2) / 2 - 1)) {
                                lyndon_words.push_back(
                                    lyndon_words[i].substr(0, (current_length - 2) / 2) +
                                    kLowercaseAlphabet[j] + kLowercaseAlphabet[k] +
                                    lyndon_words[i].substr((current_length - 2) / 2,
                                                           (current_length - 2) / 2));
                            }
                        }
                    }
                }
                range_begin = next_range_begin;
                range_end = static_cast<int>(lyndon_words.size());
            }
            ++current_length;
        }
    }
}

bool enumerateLyndonWords(int length, int alphabet_size, std::vector<std::string> &lyndon_words,
                          bool include_shorter_length, int max_count) {
    std::vector<int> word_indices = {-1};

    while (!word_indices.empty() &&
           (max_count == 0 || static_cast<int>(lyndon_words.size()) < max_count)) {
        const int period = static_cast<int>(word_indices.size());
        ++word_indices.back();
        std::string word;

        if (!include_shorter_length) {
            if (period == length) {
                for (const int index : word_indices) {
                    word += kLowercaseAlphabet[index];
                }
            }
        } else {
            for (const int index : word_indices) {
                word += kLowercaseAlphabet[index];
            }
        }

        if (!word.empty()) {
            lyndon_words.push_back(std::move(word));
        }

        while (static_cast<int>(word_indices.size()) < length) {
            word_indices.push_back(
                word_indices[word_indices.size() - static_cast<std::size_t>(period)]);
        }

        while (!word_indices.empty() && word_indices.back() == alphabet_size - 1) {
            word_indices.pop_back();
        }
    }

    return max_count != 0 && static_cast<int>(lyndon_words.size()) == max_count;
}
