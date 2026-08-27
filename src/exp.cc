#include "../src/enumeration.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

// record the start time
std::chrono::steady_clock::time_point startTimer() {
    return std::chrono::steady_clock::now();
}

// Calculate elapsed time in microseconds. Millisecond resolution rounded most
// optimized runs to zero and made backend comparisons unreliable.
long long stopTimer(std::chrono::steady_clock::time_point start) {
    auto end = std::chrono::steady_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start);
    return duration.count();
}

void implicit_to_explicit(const std::vector<std::string> &implicit_,
                          const std::vector<std::vector<bool>> &indicators,
                          std::vector<std::string> &explicit_) {
    if (implicit_.size() != indicators.size()) {
        throw std::runtime_error("implicit_.size(): " + std::to_string(implicit_.size()) +
                                 " != indicators.size(): " + std::to_string(indicators.size()));
    }
    for (std::size_t i = 0; i < implicit_.size(); ++i) {
        const std::string &s = implicit_[i];
        const std::size_t n = s.size();
        for (std::size_t j = 0; j < n; ++j) {
            if (indicators[i][j]) {
                explicit_.push_back(s.substr(j, n - j) + s.substr(0, j));
            }
        }
    }
}

void est_explicit_serialized_space(const std::vector<std::string> &implicit_,
                                   const std::vector<std::vector<bool>> &indicators,
                                   std::size_t &unbordered_cnt, std::size_t &est_explicit_space) {
    for (std::size_t i = 0; i < implicit_.size(); ++i) {
        const std::string &s = implicit_[i];
        const std::size_t n = s.size();
        for (std::size_t j = 0; j < n; ++j) {
            if (indicators[i][j]) {
                unbordered_cnt++;
                est_explicit_space++; // '\n'
                est_explicit_space += n;
            }
        }
    }
}

void serialize(const std::vector<std::string> &implicit_,
               const std::vector<std::vector<bool>> &indicators) {
    // implicit
    std::ofstream out("implicit.bin", std::ios::binary);
    for (std::size_t i = 0; i < implicit_.size(); ++i) {
        const std::string &s = implicit_[i];
        const std::vector<bool> &bits = indicators[i];

        uint16_t len = s.size();
        out.write(s.data(), len);
        out.put('\n');

        uint8_t buffer = 0;
        int bit_pos = 0;
        for (bool b : bits) {
            buffer |= (b ? 1 : 0) << bit_pos;
            bit_pos++;
            if (bit_pos == 8) {
                out.put(static_cast<char>(buffer));
                buffer = 0;
                bit_pos = 0;
            }
        }
        if (bit_pos > 0) {
            out.put(static_cast<char>(buffer)); // the last remaining byte
        }

        out.put('\n');
    }

    out.close();

    // explicit
    std::ostringstream oss_ex;
    for (std::size_t i = 0; i < implicit_.size(); ++i) {
        const std::string &s = implicit_[i];
        const std::size_t n = s.size();
        for (std::size_t j = 0; j < n; ++j) {
            if (indicators[i][j]) {
                oss_ex << s.substr(j, n - j) << s.substr(0, j) << '\n';
            }
        }
    }
    std::ofstream out_ex("explicit.bin");
    out_ex << oss_ex.str();
    out_ex.close();
}

void enumeration_eval(int alphabet_size, int max_len) {
    std::vector<std::string> words, naive, implicit_, nielsen;
    std::vector<std::vector<bool>> indicators;
    enumerateLyndonWords(max_len, alphabet_size, words, true, 0);

    auto t1 = startTimer();
    implicit_enumeration(words, implicit_, indicators);
    long long implicit_time = stopTimer(t1);

    auto t2 = startTimer();
    nielsen_enumeration(max_len, alphabet_size, nielsen);
    long long nielsen_time = stopTimer(t2);

    std::cout << "[alphabet_size, max_len]: " << alphabet_size << ", " << max_len << "\n";
    std::cout << "[implicit, nielsen](us): " << implicit_time << ", " << nielsen_time << "\n";

    serialize(implicit_, indicators);

    // size_t unbordered_cnt = 0, explicit_space = 0;
    // est_explicit_serialized_space(implicit_, indicators, unbordered_cnt, explicit_space);
    // std::cout << "[est_explicit_space(bytes), Lyndon_cnt, unbordered_cnt]: " << explicit_space <<
    // ", " << words.size() << ", " << unbordered_cnt << "\n";
}

void unbordered_conjugates_eval(const std::string &text) {
    auto t1 = startTimer();

    std::vector<std::string> words{text};
    std::vector<std::string> implicit_, explicit_;
    std::vector<std::vector<bool>> indicators;

    implicit_enumeration(words, implicit_, indicators);
    implicit_to_explicit(implicit_, indicators, explicit_);

    long long improve_time = stopTimer(t1);
    std::cout << "[time consumption (us)]: " << improve_time << "\n";
    std::cout << "[unbordered conjugates cnt]: " << explicit_.size() << "\n";

    std::sort(explicit_.begin(), explicit_.end());
    for (auto s : explicit_) {
        std::cout << s << "\n";
    }
}

void border_correlation_function_build_eval(int alphabet_size, int len, int repeat) {
    std::srand(26);
    std::string letters = "abcdefghijklmnopqrstuvwxyz";

    long long KMP_total_time = 0;
    long long lz_total_time = 0;
    long long main_lorentz_total_time = 0;
    long long lyndon_total_time = 0;
    long long nss_total_time = 0;

    for (int r = 0; r < repeat; r++) {
        std::string word;

        for (int i = 0; i < len; i++) {
            int idx = std::rand() % alphabet_size;
            word += letters[idx];
        }

        std::vector<std::string> words{word};

        auto t1 = startTimer();
        std::vector<std::string> naive, improved;
        KMP_enumeration(words, naive);
        long long naive_time = stopTimer(t1);
        auto t2 = startTimer();
        std::vector<std::vector<bool>> lz_indicators;
        implicit_enumeration_single_word(word, improved, lz_indicators,
                                         RepetitionAlgorithm::LzFactorization);
        long long lz_time = stopTimer(t2);

        auto t3 = startTimer();
        std::vector<std::string> main_lorentz_results;
        std::vector<std::vector<bool>> main_lorentz_indicators;
        implicit_enumeration_single_word(word, main_lorentz_results, main_lorentz_indicators,
                                         RepetitionAlgorithm::MainLorentz);
        long long main_lorentz_time = stopTimer(t3);

        if (lz_indicators != main_lorentz_indicators) {
            throw std::runtime_error("LZ and Main-Lorentz indicators disagree");
        }

        auto t4 = startTimer();
        std::vector<std::string> lyndon_results;
        std::vector<std::vector<bool>> lyndon_indicators;
        implicit_enumeration_single_word(word, lyndon_results, lyndon_indicators,
                                         RepetitionAlgorithm::LyndonTree);
        long long lyndon_time = stopTimer(t4);

        if (lz_indicators != lyndon_indicators) {
            throw std::runtime_error("LZ and Lyndon indicators disagree");
        }

        auto t5 = startTimer();
        std::vector<std::string> nss_results;
        std::vector<std::vector<bool>> nss_indicators;
        implicit_enumeration_single_word(word, nss_results, nss_indicators,
                                         RepetitionAlgorithm::NssRuns);
        long long nss_time = stopTimer(t5);

        if (lz_indicators != nss_indicators) {
            throw std::runtime_error("LZ and NSS indicators disagree");
        }

        KMP_total_time += naive_time;
        lz_total_time += lz_time;
        main_lorentz_total_time += main_lorentz_time;
        lyndon_total_time += lyndon_time;
        nss_total_time += nss_time;
    }

    long long naive_avg = KMP_total_time / repeat;
    long long lz_avg = lz_total_time / repeat;
    long long main_lorentz_avg = main_lorentz_total_time / repeat;
    long long lyndon_avg = lyndon_total_time / repeat;
    long long nss_avg = nss_total_time / repeat;

    std::cout << "L" << len << "A" << alphabet_size << "R" << repeat;
    std::cout << "[kmp, lz, main_lorentz, lyndon, nss](us): " << naive_avg << ", " << lz_avg << ", "
              << main_lorentz_avg << ", " << lyndon_avg << ", " << nss_avg << "\n";
}

bool isPrimitive(const std::string &word) {
    std::vector<int> FF{0, 0};

    int n = word.size();
    for (int i = 1, j = 0; i < n; i++) {
        while (j > 0 && word[i] != word[j]) {
            j = FF[j];
        }
        if (word[i] == word[j]) {
            j++;
        }
        FF.push_back(j);
    }

    int border_len = FF.back();
    return border_len == 0 || (n % (n - border_len) != 0);
}

void sample_enumeration_eval(int alphabet_size, int len, int sample_number) {
    std::srand(26);
    std::string letters = "abcdefghijklmnopqrstuvwxyz";
    std::vector<std::string> words, implicit_;
    std::vector<std::vector<bool>> indicators;
    auto t2 = startTimer();
    while (words.size() < static_cast<std::size_t>(sample_number)) {
        std::string word = "";
        for (int j = 0; j < len; j++) {
            int idx = std::rand() % alphabet_size;
            word += letters[idx];
        }
        if (isPrimitive(word)) {
            words.push_back(word);
        }
    }

    implicit_enumeration(words, implicit_, indicators);
    const long long improve_time = stopTimer(t2);
    std::cout << "[time consumption (us)]: " << improve_time << "\n";

    serialize(implicit_, indicators);

    // size_t unbordered_cnt = 0, explicit_space = 0;
    // est_explicit_serialized_space(implicit_, indicators, unbordered_cnt, explicit_space);
    // std::cout << "[est_explicit_space(bytes), Lyndon_cnt, unbordered_cnt]: " << explicit_space <<
    // ", " << words.size() << ", " << unbordered_cnt << "\n";
}

void single_word_backend_eval(const std::string &word, int repeat) {
    const std::string text = word + word + '$';
    long long lz_total = 0;
    long long main_lorentz_total = 0;
    long long lyndon_total = 0;
    long long nss_total = 0;

    std::vector<bool> reference;
    for (int run = 0; run < repeat; ++run) {
        std::vector<bool> indicator;

        auto start = startTimer();
        find_unbordered_rotation_indicators(text, static_cast<int>(word.size()),
                                            RepetitionAlgorithm::LzFactorization, indicator);
        lz_total += stopTimer(start);
        if (run == 0) {
            reference = indicator;
        }

        start = startTimer();
        find_unbordered_rotation_indicators(text, static_cast<int>(word.size()),
                                            RepetitionAlgorithm::MainLorentz, indicator);
        main_lorentz_total += stopTimer(start);
        if (indicator != reference) {
            throw std::runtime_error("Main-Lorentz indicator disagrees with LZ");
        }

        start = startTimer();
        find_unbordered_rotation_indicators(text, static_cast<int>(word.size()),
                                            RepetitionAlgorithm::LyndonTree, indicator);
        lyndon_total += stopTimer(start);
        if (indicator != reference) {
            throw std::runtime_error("Lyndon indicator disagrees with LZ");
        }

        start = startTimer();
        find_unbordered_rotation_indicators(text, static_cast<int>(word.size()),
                                            RepetitionAlgorithm::NssRuns, indicator);
        nss_total += stopTimer(start);
        if (indicator != reference) {
            throw std::runtime_error("NSS indicator disagrees with LZ");
        }
    }

    std::cout << "L" << word.size() << "R" << repeat;
    std::cout << "[lz, main_lorentz, lyndon, nss](us): " << lz_total / repeat << ", "
              << main_lorentz_total / repeat << ", " << lyndon_total / repeat << ", "
              << nss_total / repeat << "\n";
}

int main(int argc, char **argv) {
    if (argc > 1 && std::stoi(argv[1]) == 0) {
        enumeration_eval(std::stoi(argv[2]), std::stoi(argv[3]));
    } else if (argc > 1 && std::stoi(argv[1]) == 1) {
        border_correlation_function_build_eval(std::stoi(argv[2]), std::stoi(argv[3]),
                                               std::stoi(argv[4]));
    } else if (argc > 1 && std::stoi(argv[1]) == 2) {
        // singleWord("qmcxvzpcjdrpimgsgyuvacvwmoprkrnsgvjoghuhekqouxisza");
        unbordered_conjugates_eval(argv[2]);
    } else if (argc > 1 && std::stoi(argv[1]) == 3) {
        sample_enumeration_eval(std::stoi(argv[2]), std::stoi(argv[3]), std::stoi(argv[4]));
    } else if (argc > 1 && std::stoi(argv[1]) == 4) {
        single_word_backend_eval(argv[2], std::stoi(argv[3]));
    } else {
        std::cerr << "(1) ./exp 0 [alphabet_size, max_length]\n";
        std::cerr << "(2) ./exp 1 [alphabet_size, length, repeat]\n";
        std::cerr << "(3) ./exp 2 [string]\n";
        std::cerr << "(4) ./exp 3 [alphabet_size, len, sample_number]\n";
        std::cerr << "(5) ./exp 4 [word, repeat]\n";
    }

    return 0;
}
