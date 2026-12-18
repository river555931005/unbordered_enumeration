// Bit-for-bit check of complete indicator bitvectors on large inputs.
// Reference: legacy sieve4 (crossing_certificate::find) and, independently,
// the Ellert-Fischer runs backend (no LZ, no crossing).  Prints JSON lines.
#include "bench_common.h"
#include "run_structure/crossing_batch.h"
#include "run_structure/crossing_certificate.h"
#include <iostream>

namespace cb = crossing_batch;

int main(int argc, char **argv) {
    if (argc != 5) {
        std::cerr << "usage: n sigma family seed\n";
        return 2;
    }
    const int n = std::stoi(argv[1]), sigma = std::stoi(argv[2]);
    bench::Family family;
    if (!bench::parse_family(argv[3], family)) return 2;
    const unsigned seed = static_cast<unsigned>(std::stoul(argv[4]));
    const auto w = bench::make_workload(family, sigma, n, seed);
    RotationScratch ref, ef, s;
    crossing_certificate::find(w.word, ref);
    find_unbordered_rotations(w.word, RepetitionAlgorithm::EllertFischerRuns, ef);
    std::uint64_t k = 0;
    for (int i = 0; i < n; ++i) k += ref.is_unbordered(i);
    bool all = ef.indicator_ == ref.indicator_;
    std::cout << "{\"n\":" << n << ",\"sigma\":" << bench::effective_sigma(family, sigma) << ",\"family\":\""
              << argv[3] << "\",\"seed\":" << seed << ",\"input_hash\":" << w.word_hash << ",\"K\":" << k
              << ",\"ef_equal\":" << (all ? "true" : "false");
    for (const char *name : {"shared", "demand", "sieve4", "c000", "c001", "c010", "c011", "c100", "c101",
                             "c110", "c111"}) {
        cb::Config c;
        cb::parse_method(name, c);
        cb::find(w.word, c, s);
        const bool equal = s.indicator_ == ref.indicator_;
        all = all && equal;
        std::cout << ",\"" << name << "\":" << (equal ? "true" : "false");
    }
    std::cout << ",\"all_equal\":" << (all ? "true" : "false") << "}\n";
    return all ? 0 : 1;
}
