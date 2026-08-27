// Amortized cost of native Nielsen enumeration.
//
// Native Nielsen builds a whole length level at a time by center-insertion; it
// cannot be handed a target rotation and asked to decide it.  Timing it against
// a random-access workload therefore produces a number that says nothing (the
// v1 "nielsen cold" column reported 33 s at n = 64000 against ~50 ms for every
// other method).  The meaningful quantity is cost per produced word, plus the
// length at which its Theta(total output) memory stops being feasible at all.

#include "bench_common.h"
#include "enumeration.h"

#include <iostream>
#include <string>
#include <vector>

namespace {

struct LevelReport {
    int length = 0;
    long long total_microseconds = 0;
    std::size_t words_total = 0;
    std::size_t words_at_length = 0;
    std::size_t characters_total = 0;
};

LevelReport measure(int length, int sigma) {
    LevelReport report;
    report.length = length;

    std::vector<std::string> words;
    const auto begin = bench::Clock::now();
    nielsen_enumeration(length, sigma, words);
    const auto end = bench::Clock::now();

    report.total_microseconds =
        std::chrono::duration_cast<std::chrono::microseconds>(end - begin).count();
    report.words_total = words.size();
    for (const std::string &word : words) {
        report.characters_total += word.size();
        if (static_cast<int>(word.size()) == length)
            ++report.words_at_length;
    }
    return report;
}

} // namespace

int main(int argc, char **argv) {
    int sigma = 2;
    int max_length = 64;
    double deadline_seconds = 120.0;
    std::size_t word_budget = 40u * 1000u * 1000u;

    for (int index = 1; index + 1 < argc; index += 2) {
        const std::string key = argv[index];
        const std::string value = argv[index + 1];
        if (key == "--sigma")
            sigma = std::stoi(value);
        else if (key == "--max-length")
            max_length = std::stoi(value);
        else if (key == "--deadline-sec")
            deadline_seconds = std::stod(value);
        else if (key == "--word-budget")
            word_budget = std::stoull(value);
        else {
            std::cerr << "usage: nielsen_amortized [--sigma S] [--max-length L]"
                         " [--deadline-sec D] [--word-budget W]\n";
            return 2;
        }
    }

    std::cout << "sigma,length,total_us,words_total,words_at_length,"
                 "characters_total,us_per_word_total\n";

    for (int length = 2; length <= max_length; ++length) {
        LevelReport report;
        try {
            report = measure(length, sigma);
        } catch (const std::bad_alloc &) {
            std::cerr << "memory wall reached at length " << length << " for sigma " << sigma
                      << "\n";
            break;
        }

        const double per_word = report.words_total == 0
                                    ? 0.0
                                    : static_cast<double>(report.total_microseconds) /
                                          static_cast<double>(report.words_total);

        std::cout << sigma << ',' << length << ',' << report.total_microseconds << ','
                  << report.words_total << ',' << report.words_at_length << ','
                  << report.characters_total << ',' << per_word << '\n';
        std::cout.flush();

        if (report.words_total > word_budget) {
            std::cerr << "word budget reached at length " << length << "\n";
            break;
        }
        if (report.total_microseconds > deadline_seconds * 1e6) {
            std::cerr << "deadline reached at length " << length << "\n";
            break;
        }
    }
    return 0;
}
