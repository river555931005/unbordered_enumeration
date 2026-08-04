#include <vector>
#include <algorithm>
#include "run_structure/repetition.h"
#include "string_utils/KMP_unbordered.h"

void KMP_enumeration(std::vector<std::string> &LyndonWords, std::vector<std::string> &results);

void implicit_enumeration(std::vector<std::string> &LyndonWords, std::vector<std::string> &results, std::vector<std::vector<bool>> &indicators);
void implicit_enumeration(std::vector<std::string> &LyndonWords,
                          std::vector<std::string> &results,
                          std::vector<std::vector<bool>> &indicators,
                          RepetitionBackend backend);

void implicit_enumeration_single_word(const std::string &word, std::vector<std::string> &results, std::vector<std::vector<bool>> &indicators);
void implicit_enumeration_single_word(const std::string &word,
                                      std::vector<std::string> &results,
                                      std::vector<std::vector<bool>> &indicators,
                                      RepetitionBackend backend);

void nielsen_enumeration(int length, int alphabetSize, std::vector<std::string> &LyndonWords);

bool enumerateLyndonWords(int length, int alphabetSize, std::vector<std::string> &LyndonWords, bool include_shorter_length, int maxCnt = 0);
