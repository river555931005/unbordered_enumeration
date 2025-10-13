#include <gtest/gtest.h>
#include <algorithm>
#include "../src/enumeration.h"
#include <chrono>
#include <iostream>
#include <fstream>

// record the start time
std::chrono::high_resolution_clock::time_point startTimer() {
    return std::chrono::high_resolution_clock::now();
}

// calculate the running time (ms)
long long stopTimer(std::chrono::high_resolution_clock::time_point start) {
    auto end = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
    return duration.count();
}

void implicit_to_explicit(
    const std::vector<std::string> &implicit_,
    const std::vector<std::vector<bool>> &indicators,
    std::vector<std::string> &explicit_
) {
    if (implicit_.size() != indicators.size()) {
        throw std::runtime_error(
            "implicit_.size(): " + std::to_string(implicit_.size()) +
            " != indicators.size(): " + std::to_string(indicators.size())
        );
    }
    for (int i = 0; i < implicit_.size(); i++) {
        const std::string s = implicit_[i];
        int n = s.size();
        for (int j = 0; j < n; j++) {
            if (indicators[i][j]) {
                explicit_.push_back(s.substr(j, n-j) + s.substr(0, j));
            }
        }
    }
}

void est_explicit_serialized_space(
    const std::vector<std::string> &implicit_,
    const std::vector<std::vector<bool>> &indicators,
    size_t &unbordered_cnt, size_t &est_explicit_space
) {
    for (int i = 0; i < implicit_.size(); i++) {
        const std::string s = implicit_[i];
        int n = s.size();
        for (int j = 0; j < n; j++) {
            if (indicators[i][j]) {
                unbordered_cnt++;
                est_explicit_space++; // '\n'
                est_explicit_space += n;
            }
        }
    }
}

void serialize(const std::vector<std::string> &implicit_,
    const std::vector<std::vector<bool>> &indicators
) {
    // implicit
    std::ofstream out("implicit.bin", std::ios::binary);
    for (size_t i = 0; i < implicit_.size(); ++i) {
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
            out.put(static_cast<char>(buffer)); //the last remaining byte
        }

        out.put('\n');
    }

    out.close();

    // explicit
    std::ostringstream oss_ex;
    for (int i = 0; i < implicit_.size(); i++) {
        const std::string s = implicit_[i];
        int n = s.size();
        for (int j = 0; j < n; j++) {
            if (indicators[i][j]) {
                oss_ex << s.substr(j, n-j) << s.substr(0, j) << '\n';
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
    bool earlyStop = enumerateLyndonWords(max_len, alphabet_size, words, true, 0);

    auto t1 = startTimer();
    implicit_enumeration(words, implicit_, indicators);
    long long implicit_time = stopTimer(t1);

    auto t2 = startTimer();
    nielsen_enumeration(max_len, alphabet_size, nielsen);
    long long nielsen_time = stopTimer(t2);

    // if (earlyStop) {
    //     std::cout << "*";
    // }

    std::cout << "[alphabet_size, max_len]: " << alphabet_size << ", " << max_len << "\n";
    std::cout << "[implicit, nielsen](ms): " << ", " << implicit_time << ", " << nielsen_time << "\n";
 
    serialize(implicit_, indicators);

    // size_t unbordered_cnt = 0, explicit_space = 0;
    // est_explicit_serialized_space(implicit_, indicators, unbordered_cnt, explicit_space);
    // std::cout << "[est_explicit_space(bytes), Lyndon_cnt, unbordered_cnt]: " << explicit_space << ", " << words.size() << ", " << unbordered_cnt << "\n";
}

void unbordered_conjugates_eval(const std::string &text) {
    auto t1 = startTimer();

    std::vector<std::string> words{text};
    std::vector<std::string> implicit_, explicit_;
    std::vector<std::vector<bool>> indicators;

    implicit_enumeration(words, implicit_, indicators);
    implicit_to_explicit(implicit_, indicators, explicit_);
    
    long long improve_time = stopTimer(t1);
    std::cout << "[time consumption (ms)]: " << improve_time << "\n";
    std::cout << "[unbordered conjugates cnt]: " << explicit_.size() << "\n";

    std::sort(explicit_.begin(), explicit_.end());
    for (auto s : explicit_) {
        std::cout << s << "\n";
    }
}

void border_correlation_function_build_eval(int alphabet_size, int len, int repeat, int len_gap = 1) {
    std::srand(26);
    std::string letters = "abcdefghijklmnopqrstuvwxyz";

    long long KMP_total_time = 0, implicit_total_time = 0;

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
        std::vector<std::vector<bool>> indicators;
        implicit_enumeration(words, improved, indicators);
        long long improve_time = stopTimer(t2);

        KMP_total_time += naive_time;
        implicit_total_time += improve_time;
    }

    long long naive_avg = KMP_total_time / repeat;
    long long improved_avg = implicit_total_time / repeat;
    
    std::cout << "L" << len << "A" << alphabet_size << "R" << repeat;
    std::cout << "[naive, improve](ms): " << naive_avg << ", " << improved_avg << "\n";
}

bool isPrimitive(const std::string &word) {
    std::vector<int> FF {0, 0};

    int n = word.size();
    for (int i = 1, j = 0; i < n; i++) {
        while (j > 0 && word[i] != word[j]) { j = FF[j]; }
        if (word[i] == word[j]) { j++; }
        FF.push_back(j);
    }

    int border_len = FF.back();
    return border_len == 0 || (n % (n-border_len) != 0);
}

void sample_enumeration_eval(int alphabet_size, int len, int sample_number) {
    std::srand(26);
    std::string letters = "abcdefghijklmnopqrstuvwxyz";
    std::vector<std::string> words, implicit_;
    std::vector<std::vector<bool>> indicators;
    auto t2 = startTimer();
    while (words.size() < sample_number) {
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
    long long improve_time = stopTimer(t2);

    serialize(implicit_, indicators);

    // size_t unbordered_cnt = 0, explicit_space = 0;
    // est_explicit_serialized_space(implicit_, indicators, unbordered_cnt, explicit_space);
    // std::cout << "[est_explicit_space(bytes), Lyndon_cnt, unbordered_cnt]: " << explicit_space << ", " << words.size() << ", " << unbordered_cnt << "\n";
}

int main(int argc, char** argv) {
    if (argc > 1 && std::stoi(argv[1]) == 0) {
        enumeration_eval(std::stoi(argv[2]), std::stoi(argv[3]));
    } else if (argc > 1 && std::stoi(argv[1]) == 1) { 
        border_correlation_function_build_eval(std::stoi(argv[2]), std::stoi(argv[3]), std::stoi(argv[4]), std::stoi(argv[5]));
    } else if (argc > 1 && std::stoi(argv[1]) == 2) { 
        // singleWord("qmcxvzpcjdrpimgsgyuvacvwmoprkrnsgvjoghuhekqouxisza");
        unbordered_conjugates_eval(argv[2]);
    } else if (argc > 1 && std::stoi(argv[1]) == 3) { 
        sample_enumeration_eval(std::stoi(argv[2]), std::stoi(argv[3]), std::stoi(argv[4]));
    } else {
        std::cerr << "(1) ./exp 0 [alphabet_size, max_length]\n";
        std::cerr << "(2) ./exp 1 [alphabet_size, length, repeat, len_gap]\n";
        std::cerr << "(3) ./exp 2 [string]\n";
        std::cerr << "(4) ./exp 3 [alphabet_size, len, sample_number]\n";
    }
    
    return 1;
}