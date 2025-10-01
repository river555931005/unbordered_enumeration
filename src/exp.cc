#include <gtest/gtest.h>
#include <algorithm>
#include "../src/enumeration.h"
#include <chrono>
#include <iostream>

// 紀錄開始時間
std::chrono::high_resolution_clock::time_point startTimer() {
    return std::chrono::high_resolution_clock::now();
}

// 計算經過時間（毫秒）
long long stopTimer(std::chrono::high_resolution_clock::time_point start) {
    auto end = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
    return duration.count();
}

void loop_test(int alphabet_size_l, int alphabet_size_u, int len_l, int len_u) {
    for (int alphabet_size = alphabet_size_l; alphabet_size <= alphabet_size_u; alphabet_size++) {
        for (int len = len_l; len <= len_u; len++) {
            std::vector<std::string> words, naive, improved, nielsen;
            enumerateLyndonWords(len, alphabet_size, words);
            auto t1 = startTimer();
            naive_method(words, naive);
            long long naive_time = stopTimer(t1);
            auto t2 = startTimer();
            improved_method(words, improved);
            long long improve_time = stopTimer(t2);
            auto t3 = startTimer();
            nielsen_method(len, alphabet_size, nielsen);
            long long nielsen_time = stopTimer(t3);
            std::cout << "L" << len << "A" << alphabet_size;
            std::cout << "[KMP, improve, nielsen](ms): " << naive_time << ", " << improve_time << ", " << nielsen_time << "\n";
            // std::sort(naive.begin(), naive.end());
            // std::sort(improved.begin(), improved.end());
        }
    }
}

void singleWord(const std::string &text) {
    std::vector<std::string> words{text};
    auto t1 = startTimer();
    std::vector<std::string> naive, improved;
    naive_method(words, naive);
    long long naive_time = stopTimer(t1);
    auto t2 = startTimer();
    improved_method(words, improved);
    long long improve_time = stopTimer(t2);
    std::cout << "[text]: " << text << "\n";
    std::cout << "[naive, improve](ms): " << naive_time << ", " << improve_time << "\n";
    // std::cout << "[naive, improve](size): " << naive.size() << ", " << improved.size() << "\n";
    std::sort(naive.begin(), naive.end());
    std::sort(improved.begin(), improved.end());
    for (auto s : improved) {
        std::cout << s << "\n";
    }
}

void randomSingleWord(int alphabet_size_l, int alphabet_size_u, int len_l, int len_u, int repeat, int gap = 1) {
    std::srand(26);
    std::string letters = "abcdefghijklmnopqrstuvwxyz";

    for (int alphabet_size = alphabet_size_l; alphabet_size <= alphabet_size_u; alphabet_size++) {
        for (int len = len_l; len <= len_u; len += gap) {
            long long naive_sum = 0, improved_sum = 0;

            for (int r = 0; r < repeat; r++) {
                std::string word;

                for (int i = 0; i < len; i++) {
                int idx = std::rand() % alphabet_size;
                    word += letters[idx];
                }

                std::vector<std::string> words{word};

                auto t1 = startTimer();
                std::vector<std::string> naive, improved;
                naive_method(words, naive);
                long long naive_time = stopTimer(t1);
                auto t2 = startTimer();
                improved_method(words, improved);
                long long improve_time = stopTimer(t2);

                naive_sum += naive_time;
                improved_sum += improve_time;
            }

            long long naive_avg = naive_sum / repeat;
            long long improved_avg = improved_sum / repeat;
            
            std::cout << "L" << len << "A" << alphabet_size << "R" << repeat;
            std::cout << "[naive, improve](ms): " << naive_avg << ", " << improved_avg << "\n";
        }
    }
}

int main(int argc, char** argv) {
    if (argc > 1 && std::stoi(argv[1]) == 0) {
        int a = std::stoi(argv[2]), b = std::stoi(argv[3]), c = std::stoi(argv[4]), d = std::stoi(argv[5]);
        loop_test(a, b, c, d);
    } else if (argc > 1 && std::stoi(argv[1]) == 1) { 
        int a = std::stoi(argv[2]), b = std::stoi(argv[3]), c = std::stoi(argv[4]), d = std::stoi(argv[5]), e = std::stoi(argv[6]), f = std::stoi(argv[7]);
        randomSingleWord(a, b, c, d, e, f);
    } else if (argc > 1 && std::stoi(argv[1]) == 2) { 
        // singleWord("qmcxvzpcjdrpimgsgyuvacvwmoprkrnsgvjoghuhekqouxisza");
        singleWord(argv[2]);
    } else {
        std::cerr << "(1) ./exp 0 [alphabet_l, alphabet_u, len_l, len_u]\n";
        std::cerr << "(2) ./exp 1 [alphabet_l, alphabet_u, len_l, len_u, repeat_times, len_gap]\n";
        std::cerr << "(3) ./exp 2 [string]\n";
    }    
    
    return 1;
}