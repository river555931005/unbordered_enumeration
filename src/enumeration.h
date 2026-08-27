#pragma once

#include "run_structure/repetition.h"
#include "string_utils/KMP_unbordered.h"

#include <string>
#include <string_view>
#include <vector>

void KMP_enumeration(const std::vector<std::string> &lyndon_words,
                     std::vector<std::string> &results);

void implicit_enumeration(const std::vector<std::string> &lyndon_words,
                          std::vector<std::string> &results,
                          std::vector<std::vector<bool>> &indicators);

void implicit_enumeration_single_word(const std::string &word, std::vector<std::string> &results,
                                      std::vector<std::vector<bool>> &indicators,
                                      RepetitionAlgorithm algorithm = RepetitionAlgorithm::Auto);

// Allocation-free form for enumeration loops: the caller owns `scratch` and
// keeps the word, so nothing is copied per call.  Read the result with
// scratch.is_unbordered(rotation).
void implicit_enumeration_single_word(std::string_view word, RotationScratch &scratch,
                                      RepetitionAlgorithm algorithm = RepetitionAlgorithm::Auto);

void nielsen_enumeration(int length, int alphabet_size, std::vector<std::string> &lyndon_words);

bool enumerateLyndonWords(int length, int alphabet_size, std::vector<std::string> &lyndon_words,
                          bool include_shorter_length, int max_count = 0);
