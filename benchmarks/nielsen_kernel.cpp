// Nielsen's per-output cost at any length, by sampling parents instead of
// enumerating levels.
//
// Nielsen builds level n from level n-2 by center insertion, and expands every
// parent independently.  Level m is exactly the set of unbordered words of
// length m, and a uniform unbordered word can be drawn by rejection sampling
// (accepted with probability u(m)/sigma^m, about 0.55 at sigma=3).  So a
// uniform sample of parents is available at any length, with no enumeration and
// no memory wall -- which is what lets the comparison run past n = 17, where
// holding a whole level stops being possible.
//
// Two variants are measured.  `faithful` reproduces the shipped enumerator,
// including the two substr allocations its condition check performs.  `tuned`
// is the same algorithm with the allocations removed.  The opponent should be
// judged on its better implementation, so the tuned column is the one to quote.

#include "bench_common.h"
#include "string_utils/KMP_unbordered.h"

#include <cstdint>
#include <cstring>
#include <iostream>
#include <random>
#include <string>
#include <vector>

namespace {

using bench::Clock;

std::string sample_unbordered(int length, int sigma, std::mt19937_64 &generator) {
    std::uniform_int_distribution<int> letter(0, sigma - 1);
    std::string word(length, 'a');
    for (;;) {
        for (char &value : word) value = static_cast<char>('a' + letter(generator));
        if (KMP_is_unbordered(word)) return word;
    }
}

// Even target: two characters inserted at the centre, guarded by Nielsen's
// condition.  `parent` has length m = n - 2.
std::uint64_t expand_even_faithful(const std::string &parent, int sigma,
                                   std::vector<std::string> &level,
                                   std::uint64_t &children) {
    const int m = static_cast<int>(parent.size());
    const int half = m / 2;
    std::uint64_t checksum = 0;
    for (int j = 0; j < sigma; ++j) {
        for (int k = 0; k < sigma; ++k) {
            const char first = static_cast<char>('a' + j);
            const char second = static_cast<char>('a' + k);
            // Reproduced from src/enumeration.cc, including the two substr
            // allocations the condition performs for every one of the sigma^2
            // candidates even though it does not depend on them.
            if (first != parent[m - 1] || second != parent[0] ||
                parent.substr(1, half - 1) != parent.substr(half, half - 1)) {
                std::string child = parent.substr(0, half);
                child.push_back(first);
                child.push_back(second);
                child += parent.substr(half, half);
                checksum += static_cast<unsigned char>(child[0]) + child.size();
                // The shipped enumerator keeps the level, so the push and the
                // memory it touches are part of what it costs.
                level.push_back(std::move(child));
                ++children;
            }
        }
    }
    return checksum;
}

std::uint64_t expand_even_tuned(const std::string &parent, int sigma,
                                std::vector<char> &out, std::uint64_t &children) {
    const int m = static_cast<int>(parent.size());
    const int half = m / 2;
    const char *data = parent.data();
    // The interior comparison does not depend on the inserted pair, so it is
    // hoisted out of both loops; the shipped version reruns it inside them.
    const bool interior_equal =
        half >= 1 && std::memcmp(data + 1, data + half,
                                 static_cast<std::size_t>(half - 1)) == 0;
    std::uint64_t checksum = 0;
    for (int j = 0; j < sigma; ++j) {
        const char first = static_cast<char>('a' + j);
        const bool first_blocks = (first == data[m - 1]);
        for (int k = 0; k < sigma; ++k) {
            const char second = static_cast<char>('a' + k);
            if (first_blocks && second == data[0] && interior_equal) continue;
            // Each child is a distinct output, so it costs a distinct copy.
            // Writing them all into one reused buffer would measure a rotation
            // of two characters rather than an enumeration.
            const std::size_t at = out.size();
            out.resize(at + static_cast<std::size_t>(m) + 2);
            char *dst = out.data() + at;
            std::memcpy(dst, data, static_cast<std::size_t>(half));
            dst[half] = first;
            dst[half + 1] = second;
            std::memcpy(dst + half + 2, data + half, static_cast<std::size_t>(half));
            checksum += static_cast<unsigned char>(dst[0]);
            ++children;
        }
    }
    return checksum;
}

// Odd target: one character inserted, no condition.  `parent` has length n - 1.
std::uint64_t expand_odd_tuned(const std::string &parent, int sigma,
                               std::vector<char> &out, std::uint64_t &children) {
    const int m = static_cast<int>(parent.size());
    const int half = m / 2;
    const char *data = parent.data();
    std::uint64_t checksum = 0;
    for (int j = 0; j < sigma; ++j) {
        const std::size_t at = out.size();
        out.resize(at + static_cast<std::size_t>(m) + 1);
        char *dst = out.data() + at;
        std::memcpy(dst, data, static_cast<std::size_t>(half));
        dst[half] = static_cast<char>('a' + j);
        std::memcpy(dst + half + 1, data + half, static_cast<std::size_t>(half));
        checksum += static_cast<unsigned char>(dst[0]);
        ++children;
    }
    return checksum;
}

std::uint64_t expand_odd_faithful(const std::string &parent, int sigma,
                                  std::vector<std::string> &level,
                                  std::uint64_t &children) {
    const int m = static_cast<int>(parent.size());
    const int half = m / 2;
    std::uint64_t checksum = 0;
    for (int j = 0; j < sigma; ++j) {
        std::string child = parent.substr(0, half);
        child.push_back(static_cast<char>('a' + j));
        child += parent.substr(half, half);
        checksum += static_cast<unsigned char>(child[0]) + child.size();
        level.push_back(std::move(child));
        ++children;
    }
    return checksum;
}

}  // namespace

int main(int argc, char **argv) {
    int sigma = 3;
    int samples = 200000;
    int repeats = 5;
    int pin_core = 2;
    std::vector<int> lengths;
    for (int n = 8; n <= 64; n += 2) lengths.push_back(n);

    for (int i = 1; i + 1 < argc; i += 2) {
        const std::string key = argv[i], value = argv[i + 1];
        if (key == "--sigma") sigma = std::stoi(value);
        else if (key == "--pin-core") pin_core = std::stoi(value);
        else if (key == "--samples") samples = std::stoi(value);
        else if (key == "--repeats") repeats = std::stoi(value);
        else if (key == "--lengths") {
            lengths.clear();
            std::size_t start = 0;
            while (start < value.size()) {
                std::size_t comma = value.find(',', start);
                if (comma == std::string::npos) comma = value.size();
                lengths.push_back(std::stoi(value.substr(start, comma - start)));
                start = comma + 1;
            }
        } else {
            std::cerr << "usage: nielsen_kernel [--sigma S] [--samples M]"
                         " [--repeats R] [--lengths 8,16,32]\n";
            return 2;
        }
    }

    if (!bench::pin_to_core(pin_core)) {
        return 5;
    }

    std::cout << "sigma,n,parents,variant,ns_per_parent,children_per_parent,"
                 "ns_per_child\n";

    for (int n : lengths) {
        const bool even = (n % 2) == 0;
        const int parent_length = even ? n - 2 : n - 1;
        if (parent_length < 2) continue;

        std::mt19937_64 generator(401017u + static_cast<unsigned>(n) * 7919u);
        std::vector<std::string> parents;
        parents.reserve(samples);
        for (int i = 0; i < samples; ++i) {
            parents.push_back(sample_unbordered(parent_length, sigma, generator));
        }

        for (int variant = 0; variant < 2; ++variant) {
            const char *name = variant == 0 ? "faithful" : "tuned";
            double best = 1e300;
            std::uint64_t children = 0, checksum = 0;

            for (int repeat = 0; repeat < repeats + 1; ++repeat) {
                std::uint64_t local_children = 0, sum = 0;
                std::vector<char> out;
                out.reserve(static_cast<std::size_t>(n + 2) * 16);
                // The level the shipped enumerator would be filling.  Keeping
                // it for the whole batch is what makes the memory traffic
                // resemble a real level rather than one hot cache line.
                std::vector<std::string> level;
                level.reserve(parents.size() * 9);
                const auto begin = Clock::now();
                for (const std::string &parent : parents) {
                    if (variant == 0) {
                        sum += even ? expand_even_faithful(parent, sigma, level, local_children)
                                    : expand_odd_faithful(parent, sigma, level, local_children);
                    } else {
                        out.clear();
                        sum += even ? expand_even_tuned(parent, sigma, out, local_children)
                                    : expand_odd_tuned(parent, sigma, out, local_children);
                    }
                }
                const auto end = Clock::now();
                if (repeat == 0) { children = local_children; checksum = sum; continue; }
                if (local_children != children) {
                    std::cerr << "variant " << name << " produced a different "
                                 "child count at n=" << n << "\n";
                    return 3;
                }
                (void)checksum;
                best = std::min(best,
                    std::chrono::duration<double, std::nano>(end - begin).count()
                        / static_cast<double>(parents.size()));
            }

            const double per_parent =
                static_cast<double>(children) / static_cast<double>(parents.size());
            std::cout << sigma << ',' << n << ',' << parents.size() << ','
                      << name << ',' << best << ',' << per_parent << ','
                      << best / per_parent << '\n';
            std::cout.flush();
        }
    }
    return 0;
}
