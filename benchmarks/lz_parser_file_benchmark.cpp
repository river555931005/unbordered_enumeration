#include "string_utils/suffix_tree.h"

#include <chrono>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

std::uint64_t mix(std::uint64_t hash, std::uint64_t value) {
    hash ^= value + 0x9e3779b97f4a7c15ULL + (hash << 6) + (hash >> 2);
    return hash;
}

} // namespace

int main(int argc, char **argv) {
    if (argc != 4) {
        std::cerr << "usage: lz_parser_file_benchmark <original|no-lcp> <input> <repeats>\n";
        return 2;
    }

    const std::string method = argv[1];
    const std::string path = argv[2];
    const int repeats = std::stoi(argv[3]);
    if (repeats <= 0) {
        throw std::invalid_argument("repeats must be positive");
    }

    std::ifstream input(path, std::ios::binary);
    if (!input) {
        throw std::runtime_error("cannot open input: " + path);
    }
    const std::string text((std::istreambuf_iterator<char>(input)),
                           std::istreambuf_iterator<char>());

    std::uint64_t checksum = 1469598103934665603ULL;
    std::size_t factor_count = 0;
    const auto begin = std::chrono::steady_clock::now();
    for (int repeat = 0; repeat < repeats; ++repeat) {
        std::vector<int> boundaries;
        std::vector<int> sources;
        if (method == "original") {
            SA_parsing(text, boundaries, sources);
        } else if (method == "no-lcp") {
            SA_parsing_no_lcp(text, boundaries, sources);
        } else {
            throw std::invalid_argument("unknown method: " + method);
        }
        factor_count = boundaries.empty() ? 0 : boundaries.size() - 1;
        checksum = mix(checksum, factor_count);
        for (std::size_t i = 1; i < boundaries.size(); ++i) {
            checksum = mix(checksum, static_cast<std::uint64_t>(boundaries[i] + 1));
            checksum = mix(checksum, static_cast<std::uint64_t>(sources[i] + 1));
        }
    }
    const auto total_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
                              std::chrono::steady_clock::now() - begin)
                              .count();
    std::cout << text.size() << ',' << method << ',' << repeats << ',' << total_ns << ','
              << static_cast<double>(total_ns) / repeats << ',' << factor_count << ','
              << checksum << '\n';
}
