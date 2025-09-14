#include <vector>
#include <algorithm>
#include "lyndon/enumeration.h"
#include "run_structure/repetition.h"
#include "string_utils/KMP_unbordered.h"

void naive_method(std::vector<std::string> &LyndonWords, std::vector<std::string> &results);

void improved_method(std::vector<std::string> &LyndonWords, std::vector<std::string> &results);

void improved_method_single_word(const std::string &word, std::vector<std::string> &results);

void nielsen_method(int length, int alphabetSize, std::vector<std::string> &LyndonWords);