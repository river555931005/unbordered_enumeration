#include "../src/run_structure/repetition.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <string>
#include <tuple>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;

long long median(std::vector<long long> values) {
    std::sort(values.begin(), values.end());
    return values[values.size() / 2];
}

uint64_t xorshift64(uint64_t &state) {
    state ^= state << 13;
    state ^= state >> 7;
    state ^= state << 17;
    return state;
}

std::string make_word(const std::string &kind, int length) {
    std::string word(length, 'a');
    if (kind == "unary") {
        return word;
    }
    if (kind == "period2" || kind == "period3") {
        const int period = kind == "period2" ? 2 : 3;
        for (int i = 0; i < length; ++i) {
            word[i] = static_cast<char>('a' + i % period);
        }
        return word;
    }

    int sigma = 0;
    if (kind == "random2") sigma = 2;
    if (kind == "random4") sigma = 4;
    if (kind == "random26") sigma = 26;
    if (sigma == 0) {
        std::cerr << "unknown input kind: " << kind << '\n';
        std::exit(2);
    }

    uint64_t state = 0x9e3779b97f4a7c15ULL;
    for (char &character : word) {
        character = static_cast<char>('a' + xorshift64(state) % sigma);
    }
    return word;
}

std::vector<bool> centers_from_runs(
    const std::string &text,
    int max_period,
    std::vector<std::tuple<int, int, int>> &runs
) {
    runs.clear();
    find_all_repetition(text, runs);
    std::vector<bool> centers(text.size(), false);
    for (const auto &run : runs) {
        const int start = std::get<0>(run);
        const int end = std::get<1>(run);
        const int period = std::get<2>(run);
        if (period > max_period) {
            continue;
        }
        for (int center = start + period; center <= end - period + 1; ++center) {
            centers[center] = true;
        }
    }
    return centers;
}

} // namespace

int main(int argc, char **argv) {
    if (argc != 4) {
        std::cerr << "Usage: bench_run_propagation "
                     "<unary|period2|period3|random2|random4|random26> "
                     "<length> <rounds>\n";
        return 1;
    }

    const std::string kind = argv[1];
    const int length = std::stoi(argv[2]);
    const int rounds = std::stoi(argv[3]);
    const std::string text = make_word(kind, length) + make_word(kind, length) + '$';
    const int max_period = length / 2;

    std::vector<long long> old_times, new_times;
    std::vector<std::tuple<int, int, int>> runs;
    std::vector<bool> old_centers, new_centers;

    for (int round = -1; round < rounds; ++round) {
        const auto start = Clock::now();
        old_centers = centers_from_runs(text, max_period, runs);
        const auto elapsed = std::chrono::duration_cast<std::chrono::microseconds>(
            Clock::now() - start).count();
        if (round >= 0) old_times.push_back(elapsed);
    }

    for (int round = -1; round < rounds; ++round) {
        const auto start = Clock::now();
        find_square_centers(text, max_period, new_centers);
        const auto elapsed = std::chrono::duration_cast<std::chrono::microseconds>(
            Clock::now() - start).count();
        if (round >= 0) new_times.push_back(elapsed);
    }

    if (old_centers != new_centers) {
        std::cerr << "center coverage mismatch\n";
        return 3;
    }

    const long long old_us = median(old_times);
    const long long new_us = median(new_times);
    const size_t covered = static_cast<size_t>(
        std::count(new_centers.begin(), new_centers.end(), true));

    std::cout << "kind,length,old_us,new_us,old_over_new,old_run_tuples,covered_centers\n";
    std::cout << kind << ',' << length << ',' << old_us << ',' << new_us << ','
              << std::fixed << std::setprecision(3)
              << static_cast<double>(old_us) / new_us << ','
              << runs.size() << ',' << covered << '\n';
    return 0;
}
