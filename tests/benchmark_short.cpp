#include "../src/enumeration.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;

uint64_t consume_implicit(const std::vector<std::string> &words,
                          const std::vector<std::vector<bool>> &indicators,
                          size_t &unbordered_count) {
    uint64_t checksum = 1469598103934665603ULL;
    unbordered_count = 0;
    for (size_t i = 0; i < words.size(); ++i) {
        checksum ^= words[i].size() + i;
        checksum *= 1099511628211ULL;
        for (size_t j = 0; j < indicators[i].size(); ++j) {
            if (indicators[i][j]) {
                ++unbordered_count;
                checksum ^= (i + 1) * 1315423911ULL + j;
                checksum *= 1099511628211ULL;
            }
        }
    }
    return checksum;
}

uint64_t consume_explicit(const std::vector<std::string> &words) {
    uint64_t checksum = 1469598103934665603ULL;
    for (size_t i = 0; i < words.size(); ++i) {
        checksum ^= words[i].size() + i;
        if (!words[i].empty()) {
            checksum ^= static_cast<unsigned char>(words[i].front());
            checksum ^= static_cast<uint64_t>(static_cast<unsigned char>(words[i].back())) << 8;
        }
        checksum *= 1099511628211ULL;
    }
    return checksum;
}

uint64_t consume_packed(const std::vector<std::string> &words,
                        const std::vector<uint64_t> &indicators,
                        size_t &unbordered_count) {
    uint64_t checksum = 1469598103934665603ULL;
    unbordered_count = 0;
    for (size_t i = 0; i < words.size(); ++i) {
        checksum ^= words[i].size() + i;
        checksum *= 1099511628211ULL;
        const uint64_t bits = indicators[i];
        for (size_t j = 0; j < words[i].size(); ++j) {
            if ((bits >> j) & 1U) {
                ++unbordered_count;
                checksum ^= (i + 1) * 1315423911ULL + j;
                checksum *= 1099511628211ULL;
            }
        }
    }
    return checksum;
}

long long median(std::vector<long long> values) {
    std::sort(values.begin(), values.end());
    return values[values.size() / 2];
}

bool is_primitive(const std::string &word) {
    const int n = static_cast<int>(word.size());
    std::vector<int> prefix(n, 0);
    for (int i = 1; i < n; ++i) {
        int j = prefix[i - 1];
        while (j > 0 && word[i] != word[j]) {
            j = prefix[j - 1];
        }
        if (word[i] == word[j]) {
            ++j;
        }
        prefix[i] = j;
    }
    const int period = n - prefix.back();
    return prefix.back() == 0 || n % period != 0;
}

uint64_t xorshift64(uint64_t &state) {
    state ^= state << 13;
    state ^= state >> 7;
    state ^= state << 17;
    return state;
}

std::vector<std::string> sampled_primitive_words(int sigma, int length, size_t count) {
    std::vector<std::string> words;
    words.reserve(count);
    uint64_t state = 0x9e3779b97f4a7c15ULL;
    while (words.size() < count) {
        std::string word(length, 'a');
        for (char &c : word) {
            c = static_cast<char>('a' + xorshift64(state) % sigma);
        }
        if (is_primitive(word)) {
            words.push_back(std::move(word));
        }
    }
    return words;
}

void print_header() {
    std::cout << "mode,sigma,length,input_words,implicit_us,nielsen_us,"
                 "nielsen_over_implicit,unbordered_count,checksum\n";
}

void benchmark_exhaustive(int sigma, int max_length, int rounds) {
    std::vector<std::string> lyndon_words;
    enumerateLyndonWords(max_length, sigma, lyndon_words, true);

    std::vector<long long> implicit_times;
    std::vector<long long> nielsen_times;
    uint64_t checksum = 0;
    size_t unbordered_count = 0;

    for (int round = -1; round < rounds; ++round) {
        std::vector<uint64_t> indicators;
        const auto start = Clock::now();
        implicit_enumeration_packed(lyndon_words, indicators);
        const auto elapsed = std::chrono::duration_cast<std::chrono::microseconds>(
            Clock::now() - start).count();
        checksum = checksum * 1099511628211ULL
                 + consume_packed(lyndon_words, indicators, unbordered_count)
                 + static_cast<uint64_t>(round + 2);
        if (round >= 0) {
            implicit_times.push_back(elapsed);
        }
    }

    size_t nielsen_count = 0;
    for (int round = -1; round < rounds; ++round) {
        std::vector<std::string> output;
        const auto start = Clock::now();
        nielsen_enumeration(max_length, sigma, output);
        const auto elapsed = std::chrono::duration_cast<std::chrono::microseconds>(
            Clock::now() - start).count();
        checksum = checksum * 1099511628211ULL
                 + consume_explicit(output)
                 + static_cast<uint64_t>(round + 2);
        nielsen_count = output.size();
        if (round >= 0) {
            nielsen_times.push_back(elapsed);
        }
    }

    if (unbordered_count != nielsen_count) {
        std::cerr << "count mismatch: implicit=" << unbordered_count
                  << " nielsen=" << nielsen_count << '\n';
        std::exit(2);
    }

    const long long implicit_us = median(implicit_times);
    const long long nielsen_us = median(nielsen_times);
    print_header();
    std::cout << "exhaustive," << sigma << ',' << max_length << ','
              << lyndon_words.size() << ',' << implicit_us << ',' << nielsen_us << ','
              << std::fixed << std::setprecision(3)
              << static_cast<double>(nielsen_us) / implicit_us << ','
              << unbordered_count << ',' << checksum << '\n';
}

void benchmark_sample(int sigma, int length, size_t count, int rounds) {
    std::vector<std::string> words = sampled_primitive_words(sigma, length, count);
    std::vector<long long> implicit_times;
    uint64_t checksum = 0;
    size_t unbordered_count = 0;

    for (int round = -1; round < rounds; ++round) {
        std::vector<uint64_t> indicators;
        const auto start = Clock::now();
        implicit_enumeration_packed(words, indicators);
        const auto elapsed = std::chrono::duration_cast<std::chrono::microseconds>(
            Clock::now() - start).count();
        checksum = checksum * 1099511628211ULL
                 + consume_packed(words, indicators, unbordered_count)
                 + static_cast<uint64_t>(round + 2);
        if (round >= 0) {
            implicit_times.push_back(elapsed);
        }
    }

    print_header();
    std::cout << "sample," << sigma << ',' << length << ',' << words.size() << ','
              << median(implicit_times) << ",0,0," << unbordered_count << ','
              << checksum << '\n';
}

} // namespace

int main(int argc, char **argv) {
    if (argc == 5 && std::string(argv[1]) == "exhaustive") {
        benchmark_exhaustive(std::stoi(argv[2]), std::stoi(argv[3]), std::stoi(argv[4]));
        return 0;
    }
    if (argc == 6 && std::string(argv[1]) == "sample") {
        benchmark_sample(std::stoi(argv[2]), std::stoi(argv[3]),
                         std::stoull(argv[4]), std::stoi(argv[5]));
        return 0;
    }
    std::cerr << "Usage:\n"
              << "  bench_short exhaustive <sigma> <max_length> <rounds>\n"
              << "  bench_short sample <sigma> <length> <count> <rounds>\n";
    return 1;
}
