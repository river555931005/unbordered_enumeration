// Bit-for-bit check of the circular-runs indicator against legacy sieve4
// (crossing_certificate::find) and the Ellert-Fischer runs backend on the
// doubled text.  Also exercises the forced-Z-table path.  Prints JSON lines.
#include "bench_common.h"
#include "run_structure/circular_runs.h"
#include "run_structure/crossing_certificate.h"
#include <iostream>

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
    RotationScratch ref, ef;
    crossing_certificate::find(w.word, ref);
    find_unbordered_rotations(w.word, RepetitionAlgorithm::EllertFischerRuns, ef);
    circular_runs::Scratch cr;
    std::uint64_t k = 0, mismatch_ef = 0, mismatch_cr = 0, mismatch_cr_tables = 0;
    for (int i = 0; i < n; ++i) k += ref.is_unbordered(i);
    for (int i = 0; i < n; ++i) mismatch_ef += ef.is_unbordered(i) != ref.is_unbordered(i);
    circular_runs::unbordered_rotations(w.word, cr);
    const auto runs = cr.runs, wraps = cr.wraps, tables = cr.z_tables;
    for (int i = 0; i < n; ++i) mismatch_cr += circular_runs::is_unbordered(cr, i) != ref.is_unbordered(i);
    cr.wrap_budget = 0;
    circular_runs::unbordered_rotations(w.word, cr);
    for (int i = 0; i < n; ++i) mismatch_cr_tables += circular_runs::is_unbordered(cr, i) != ref.is_unbordered(i);
    const bool all = mismatch_ef == 0 && mismatch_cr == 0 && mismatch_cr_tables == 0;
    std::cout << "{\"n\":" << n << ",\"sigma\":" << bench::effective_sigma(family, sigma) << ",\"family\":\""
              << argv[3] << "\",\"seed\":" << seed << ",\"input_hash\":" << w.word_hash << ",\"K\":" << k
              << ",\"cr_runs\":" << runs << ",\"cr_wraps\":" << wraps << ",\"cr_z_tables\":" << tables
              << ",\"mismatch_ef\":" << mismatch_ef << ",\"mismatch_cr\":" << mismatch_cr
              << ",\"mismatch_cr_forced_tables\":" << mismatch_cr_tables
              << ",\"all_equal\":" << (all ? "true" : "false") << "}\n";
    return all ? 0 : 1;
}
