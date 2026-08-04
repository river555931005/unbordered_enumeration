#include "../src/enumeration.h"
#include "../src/string_utils/sa_construction.h"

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

uint64_t xorshift64(uint64_t &state) {
    state ^= state << 13;
    state ^= state >> 7;
    state ^= state << 17;
    return state;
}

bool is_primitive(const std::string &word) {
    const int n = static_cast<int>(word.size());
    for (int period = 1; period < n; ++period) {
        if (n % period != 0) continue;
        bool repeated = true;
        for (int i = period; i < n; ++i) {
            if (word[i] != word[i % period]) {
                repeated = false;
                break;
            }
        }
        if (repeated) return false;
    }
    return true;
}

std::vector<std::string> sampled_primitive_words(int sigma, int length,
                                                  size_t count) {
    std::vector<std::string> words;
    words.reserve(count);
    uint64_t state = 0x9e3779b97f4a7c15ULL;
    while (words.size() < count) {
        std::string word(length, 'a');
        for (char &character : word) {
            character = static_cast<char>('a' + xorshift64(state) % sigma);
        }
        if (is_primitive(word)) words.push_back(std::move(word));
    }
    return words;
}

long long median(std::vector<long long> values) {
    std::sort(values.begin(), values.end());
    return values[values.size() / 2];
}

std::vector<bool> indicator_for_word(const std::string &word,
                                     RepetitionBackend backend) {
    const std::string text = word + word + '$';
    const int length = static_cast<int>(word.size());
    std::vector<std::tuple<int, int, int>> repetitions;
    find_all_repetition(text, repetitions, backend);

    std::vector<int> difference(text.size() + 1, 0);
    for (const auto &[begin, end, period] : repetitions) {
        if (period > length / 2 || begin + period > end - period + 1 ||
            begin + period >= 3 * length / 2 ||
            end - period + 1 < length / 2) {
            continue;
        }
        const int square_begin = std::max(begin + period, length / 2);
        const int square_end = std::min(end - period + 1,
                                        3 * length / 2 - 1);
        ++difference[square_begin];
        --difference[square_end + 1];
    }

    std::vector<bool> indicator(length, false);
    int active = 0;
    for (int position = length / 2; position < 3 * length / 2; ++position) {
        active += difference[position];
        if (active == 0) indicator[position % length] = true;
    }
    return indicator;
}

std::vector<bool> naive_indicator(const std::string &word) {
    const int n = static_cast<int>(word.size());
    std::vector<bool> indicator(n, false);
    for (int shift = 0; shift < n; ++shift) {
        const std::string rotation =
            word.substr(shift) + word.substr(0, shift);
        indicator[shift] = KMP_is_unbordered(rotation);
    }
    return indicator;
}

const char *backend_name(RepetitionBackend backend) {
    switch (backend) {
    case RepetitionBackend::OriginalLibsais: return "original-libsais";
    case RepetitionBackend::OriginalLibsaisReusableContext:
        return "original-libsais-context";
    case RepetitionBackend::OriginalDivsufsort: return "original-divsufsort";
    case RepetitionBackend::LyndonTree: return "lyndon-tree-direct-lce";
    }
    return "unknown";
}

void verify_word(const std::string &word) {
    const std::string text = word + word + '$';
    std::vector<int> libsais_sa, libsais_lcp, div_sa, div_lcp;
    sa_lcp_construction(text, libsais_sa, libsais_lcp,
                        SuffixArrayBackend::Libsais);
    sa_lcp_construction(text, div_sa, div_lcp,
                        SuffixArrayBackend::Divsufsort);
    if (libsais_sa != div_sa || libsais_lcp != div_lcp) {
        std::cerr << "SA mismatch for " << word << '\n';
        std::exit(2);
    }

    const std::vector<bool> expected = naive_indicator(word);
    for (RepetitionBackend backend : {
             RepetitionBackend::OriginalLibsais,
             RepetitionBackend::OriginalLibsaisReusableContext,
             RepetitionBackend::OriginalDivsufsort,
             RepetitionBackend::LyndonTree}) {
        const std::vector<bool> actual = indicator_for_word(word, backend);
        if (actual != expected) {
            std::cerr << "indicator mismatch for " << word << " using "
                      << backend_name(backend) << '\n';
            std::exit(3);
        }
    }
}

void verify_exhaustive(int sigma, int max_length) {
    uint64_t checked = 0;
    for (int length = 1; length <= max_length; ++length) {
        uint64_t total = 1;
        for (int i = 0; i < length; ++i) total *= sigma;
        for (uint64_t value = 0; value < total; ++value) {
            uint64_t digits = value;
            std::string word(length, 'a');
            for (int i = length - 1; i >= 0; --i) {
                word[i] = static_cast<char>('a' + digits % sigma);
                digits /= sigma;
            }
            verify_word(word);
            ++checked;
        }
    }
    std::cout << "verified_words=" << checked << ",sigma=" << sigma
              << ",max_length=" << max_length << '\n';
}

uint64_t consume_sa(const std::vector<int> &sa, const std::vector<int> &lcp,
                    uint64_t checksum) {
    for (size_t i = 0; i < sa.size(); ++i) {
        checksum ^= static_cast<uint64_t>(sa[i] + 1) * 1315423911ULL +
                    static_cast<uint64_t>(lcp[i] + 1) * (i + 1);
        checksum *= 1099511628211ULL;
    }
    return checksum;
}

void benchmark_sa(int sigma, int length, size_t count, int rounds) {
    const std::vector<std::string> words =
        sampled_primitive_words(sigma, length, count);
    std::cout << "kind,backend,sigma,length,input_words,median_us,checksum\n";
    for (const auto &[name, backend] :
         std::vector<std::pair<const char *, SuffixArrayBackend>>{
             {"libsais", SuffixArrayBackend::Libsais},
             {"libsais-context", SuffixArrayBackend::LibsaisReusableContext},
             {"divsufsort", SuffixArrayBackend::Divsufsort}}) {
        std::vector<long long> times;
        uint64_t checksum = 1469598103934665603ULL;
        for (int round = -1; round < rounds; ++round) {
            const auto start = Clock::now();
            for (const std::string &word : words) {
                const std::string text = word + word + '$';
                std::vector<int> sa, lcp;
                sa_lcp_construction(text, sa, lcp, backend);
                checksum = consume_sa(sa, lcp, checksum);
            }
            const auto elapsed = std::chrono::duration_cast<
                std::chrono::microseconds>(Clock::now() - start).count();
            if (round >= 0) times.push_back(elapsed);
        }
        std::cout << "sa," << name << ',' << sigma << ',' << length << ','
                  << count << ',' << median(times) << ',' << checksum << '\n';
    }
}

void benchmark_runs(int sigma, int length, size_t count, int rounds) {
    const std::vector<std::string> words =
        sampled_primitive_words(sigma, length, count);
    std::cout << "kind,backend,sigma,length,input_words,median_us,"
                 "unbordered_count,checksum\n";
    for (RepetitionBackend backend : {
             RepetitionBackend::OriginalLibsais,
             RepetitionBackend::OriginalLibsaisReusableContext,
             RepetitionBackend::OriginalDivsufsort,
             RepetitionBackend::LyndonTree}) {
        std::vector<long long> times;
        uint64_t checksum = 1469598103934665603ULL;
        size_t unbordered_count = 0;
        for (int round = -1; round < rounds; ++round) {
            size_t round_count = 0;
            const auto start = Clock::now();
            for (size_t i = 0; i < words.size(); ++i) {
                const std::vector<bool> indicator =
                    indicator_for_word(words[i], backend);
                for (size_t shift = 0; shift < indicator.size(); ++shift) {
                    if (indicator[shift]) {
                        ++round_count;
                        checksum ^= (i + 1) * 1315423911ULL + shift;
                        checksum *= 1099511628211ULL;
                    }
                }
            }
            const auto elapsed = std::chrono::duration_cast<
                std::chrono::microseconds>(Clock::now() - start).count();
            unbordered_count = round_count;
            if (round >= 0) times.push_back(elapsed);
        }
        std::cout << "runs," << backend_name(backend) << ',' << sigma << ','
                  << length << ',' << count << ',' << median(times) << ','
                  << unbordered_count << ',' << checksum << '\n';
    }
}

uint64_t consume_indicators(
    const std::vector<std::vector<bool>> &indicators,
    size_t &unbordered_count) {
    uint64_t checksum = 1469598103934665603ULL;
    unbordered_count = 0;
    for (size_t word = 0; word < indicators.size(); ++word) {
        for (size_t shift = 0; shift < indicators[word].size(); ++shift) {
            if (indicators[word][shift]) {
                ++unbordered_count;
                checksum ^= (word + 1) * 1315423911ULL + shift;
                checksum *= 1099511628211ULL;
            }
        }
    }
    return checksum;
}

void benchmark_exhaustive(int sigma, int length, int rounds) {
    std::vector<std::string> words;
    enumerateLyndonWords(length, sigma, words, true);
    std::cout << "kind,backend,sigma,length,input_words,median_us,"
                 "unbordered_count,checksum\n";
    for (RepetitionBackend backend : {
             RepetitionBackend::OriginalLibsais,
             RepetitionBackend::OriginalLibsaisReusableContext,
             RepetitionBackend::OriginalDivsufsort,
             RepetitionBackend::LyndonTree}) {
        std::vector<long long> times;
        uint64_t checksum = 0;
        size_t unbordered_count = 0;
        for (int round = -1; round < rounds; ++round) {
            std::vector<std::string> representatives;
            std::vector<std::vector<bool>> indicators;
            const auto start = Clock::now();
            implicit_enumeration(words, representatives, indicators, backend);
            const auto elapsed = std::chrono::duration_cast<
                std::chrono::microseconds>(Clock::now() - start).count();
            checksum ^= consume_indicators(indicators, unbordered_count) +
                        static_cast<uint64_t>(round + 2);
            if (round >= 0) times.push_back(elapsed);
        }
        std::cout << "exhaustive," << backend_name(backend) << ',' << sigma
                  << ',' << length << ',' << words.size() << ','
                  << median(times) << ',' << unbordered_count << ','
                  << checksum << '\n';
    }

    std::vector<long long> times;
    uint64_t checksum = 1469598103934665603ULL;
    size_t unbordered_count = 0;
    for (int round = -1; round < rounds; ++round) {
        std::vector<std::string> output;
        const auto start = Clock::now();
        nielsen_enumeration(length, sigma, output);
        const auto elapsed = std::chrono::duration_cast<
            std::chrono::microseconds>(Clock::now() - start).count();
        unbordered_count = output.size();
        for (const std::string &word : output) {
            checksum ^= word.size();
            checksum *= 1099511628211ULL;
        }
        if (round >= 0) times.push_back(elapsed);
    }
    std::cout << "exhaustive,nielsen," << sigma << ',' << length << ','
              << words.size() << ',' << median(times) << ','
              << unbordered_count << ',' << checksum << '\n';
}

} // namespace

int main(int argc, char **argv) {
    if (argc == 4 && std::string(argv[1]) == "verify") {
        verify_exhaustive(std::stoi(argv[2]), std::stoi(argv[3]));
        return 0;
    }
    if (argc == 7 && std::string(argv[1]) == "sample") {
        const std::string kind = argv[2];
        const int sigma = std::stoi(argv[3]);
        const int length = std::stoi(argv[4]);
        const size_t count = std::stoull(argv[5]);
        const int rounds = std::stoi(argv[6]);
        if (kind == "sa") benchmark_sa(sigma, length, count, rounds);
        else if (kind == "runs") benchmark_runs(sigma, length, count, rounds);
        else return 1;
        return 0;
    }
    if (argc == 5 && std::string(argv[1]) == "exhaustive") {
        benchmark_exhaustive(std::stoi(argv[2]), std::stoi(argv[3]),
                             std::stoi(argv[4]));
        return 0;
    }
    std::cerr << "Usage:\n"
              << "  bench_backends verify <sigma> <max_length>\n"
              << "  bench_backends sample <sa|runs> <sigma> <length> "
                 "<count> <rounds>\n"
              << "  bench_backends exhaustive <sigma> <length> <rounds>\n";
    return 1;
}
