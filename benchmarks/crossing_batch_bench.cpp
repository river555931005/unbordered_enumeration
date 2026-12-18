// One method, one input group, one process.  Prints one JSON line.
//
//   total    : `repeats` uninstrumented runs of generation+backend+scan over all
//              samples (median reported, every repeat kept).
//   timers   : `repeats` separate runs with mutually exclusive phase timers only.
//   counters : one separate run with work counters only (no timers).
//   core     : `repeats` separate runs of SA+parse+crossing with a null
//              reporter (LZ methods only); crossing(timers) - crossing(core)
//              estimates the reporter/representation cost inside crossing.
// Nothing measured in one kind is added to another.
#include "bench_common.h"
#include "run_structure/crossing_batch.h"
#include "run_structure/circular_runs.h"
#include <iostream>
#include <limits>
#if defined(_WIN32)
#include <psapi.h>
#endif

namespace {
namespace cb = crossing_batch;

struct Result {
    std::uint64_t outputs = 0, checksum = bench::kFnvOffset, input_hash = bench::kFnvOffset;
    std::int64_t generation = 0, backend = 0, scan = 0;
    cb::Profile phase;
    std::int64_t ef_runs = 0, ef_coverage = 0;
    std::int64_t cr[circular_runs::PhaseCount] = {};
    std::uint64_t cr_runs = 0, cr_wraps = 0, cr_wrap_chars = 0, cr_z_tables = 0;
};

Result run(int n, int sigma, int samples, unsigned seed, const std::string &method,
           bench::Family family, RotationScratch &s, unsigned mode, unsigned budget) {
    Result r;
    const bool ef = method == "ef", cr = method == "cr";
    static circular_runs::Scratch crs;
    cb::Config config;
    if (!ef && !cr && !cb::parse_method(method, config)) throw std::invalid_argument("method");
    const bool timed = mode == cb::Timers || mode == cb::CoreOnly;
    for (int sample = 0; sample < samples; ++sample) {
        auto begin = timed ? bench::Clock::now() : bench::Clock::time_point{};
        auto workload = bench::make_workload(family, sigma, n, seed + static_cast<unsigned>(sample) * 7919u);
        if (timed)
            r.generation += std::chrono::duration_cast<std::chrono::nanoseconds>(bench::Clock::now() - begin).count();
        r.input_hash = bench::hash_u64(r.input_hash, workload.word_hash);
        begin = timed ? bench::Clock::now() : bench::Clock::time_point{};
        if (cr) {
            circular_runs::Profile cp;
            circular_runs::unbordered_rotations(workload.word, crs, mode == cb::Timers ? &cp : nullptr);
            for (int j = 0; j < circular_runs::PhaseCount; ++j) r.cr[j] += cp.ns[j];
            r.cr_runs += crs.runs;
            r.cr_wraps += crs.wraps;
            r.cr_wrap_chars += crs.wrap_chars;
            r.cr_z_tables += crs.z_tables;
        } else if (ef) {
            if (mode == cb::Timers) {
                MasterPhaseProfile old;
                find_unbordered_rotations_profiled_master(workload.word, s, old,
                                                          RepetitionAlgorithm::EllertFischerRuns);
                r.phase.ns[cb::Reset] += old.scratch_reset_ns;
                r.phase.ns[cb::Doubled] += old.doubled_text_ns;
                r.phase.ns[cb::Init] += old.coverage_init_ns;
                r.phase.ns[cb::Finish] += old.indicator_finish_ns;
                r.ef_runs += old.runs_build_ns;
                r.ef_coverage += old.runs_coverage_ns;
            } else {
                find_unbordered_rotations(workload.word, RepetitionAlgorithm::EllertFischerRuns, s);
            }
        } else {
            cb::find(workload.word, config, s, mode == cb::Plain ? nullptr : &r.phase, mode, budget);
        }
        if (timed)
            r.backend += std::chrono::duration_cast<std::chrono::nanoseconds>(bench::Clock::now() - begin).count();
        if (mode == cb::CoreOnly) continue; // indicator intentionally invalid
        begin = timed ? bench::Clock::now() : bench::Clock::time_point{};
        for (int i = 0; i < n; ++i)
            if (cr ? circular_runs::is_unbordered(crs, i) : s.is_unbordered(i)) {
                ++r.outputs;
                r.checksum = bench::hash_u64(r.checksum, static_cast<std::uint64_t>(sample) * n + i);
            }
        if (timed)
            r.scan += std::chrono::duration_cast<std::chrono::nanoseconds>(bench::Clock::now() - begin).count();
    }
    return r;
}

void same_output(const Result &a, const Result &b) {
    if (a.outputs != b.outputs || a.checksum != b.checksum || a.input_hash != b.input_hash)
        throw std::runtime_error("repeated input/output mismatch");
}

void print_phases(const Result &r) {
    std::cout << "{\"generation_ns\":" << r.generation << ",\"backend_ns\":" << r.backend
              << ",\"scan_ns\":" << r.scan;
    for (int j = 0; j < cb::PhaseCount; ++j) std::cout << ",\"" << cb::phase_names[j] << "_ns\":" << r.phase.ns[j];
    std::cout << ",\"ef_runs_ns\":" << r.ef_runs << ",\"ef_coverage_ns\":" << r.ef_coverage;
    for (int j = 0; j < circular_runs::PhaseCount; ++j)
        std::cout << ",\"cr_" << circular_runs::phase_names[j] << "_ns\":" << r.cr[j];
    std::cout << ",\"cr_runs\":" << r.cr_runs << ",\"cr_wraps\":" << r.cr_wraps << ",\"cr_wrap_chars\":" << r.cr_wrap_chars
              << ",\"cr_z_tables\":" << r.cr_z_tables << '}';
}
} // namespace

int main(int argc, char **argv) {
    try {
        if (argc != 10)
            throw std::invalid_argument("usage: n sigma samples repeats seed core method family budget");
        const int n = std::stoi(argv[1]), sigma = std::stoi(argv[2]), samples = std::stoi(argv[3]),
                  repeats = std::stoi(argv[4]), core = std::stoi(argv[6]);
        const unsigned seed = static_cast<unsigned>(std::stoul(argv[5]));
        const unsigned budget = static_cast<unsigned>(std::stoul(argv[9]));
        const std::string method = argv[7], family_name = argv[8];
        bench::Family family;
        cb::Config probe;
        if (n < 2 || n > (std::numeric_limits<int>::max() - 2) / 4 || sigma < 2 || sigma > 52 ||
            samples < 1 || repeats < 1 || core < -1 || budget > 1024 ||
            (method != "ef" && method != "cr" && !cb::parse_method(method, probe)) || !bench::parse_family(family_name, family))
            throw std::invalid_argument("invalid arguments");
        if (!bench::pin_to_core(core)) throw std::runtime_error("cannot pin process");
        const bool lz = method != "ef" && method != "cr";
        RotationScratch s;
        const Result expected = run(n, sigma, samples, seed, method, family, s, cb::Plain, budget); // warm-up
        std::vector<std::int64_t> totals;
        for (int k = 0; k < repeats; ++k) {
            const auto begin = bench::Clock::now();
            const Result r = run(n, sigma, samples, seed, method, family, s, cb::Plain, budget);
            totals.push_back(std::chrono::duration_cast<std::chrono::nanoseconds>(bench::Clock::now() - begin).count());
            same_output(expected, r);
        }
        std::vector<Result> timer_rounds;
        for (int k = 0; k < repeats; ++k) {
            timer_rounds.push_back(run(n, sigma, samples, seed, method, family, s, cb::Timers, budget));
            same_output(expected, timer_rounds.back());
        }
        Result counted;
        if (lz) {
            counted = run(n, sigma, samples, seed, method, family, s, cb::Counters, budget);
            same_output(expected, counted);
        }
        std::vector<Result> core_rounds;
        if (lz)
            for (int k = 0; k < repeats; ++k)
                core_rounds.push_back(run(n, sigma, samples, seed, method, family, s, cb::CoreOnly, budget));
        std::vector<std::int64_t> sorted = totals;
        std::sort(sorted.begin(), sorted.end());
        std::uint64_t ws = 0, commit = 0;
#if defined(_WIN32)
        PROCESS_MEMORY_COUNTERS pmc{};
        if (!GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc)))
            throw std::runtime_error("memory query failed");
        ws = pmc.PeakWorkingSetSize;
        commit = pmc.PeakPagefileUsage;
#endif
        std::cout << "{\"n\":" << n << ",\"sigma\":" << bench::effective_sigma(family, sigma)
                  << ",\"samples\":" << samples << ",\"repeats\":" << repeats << ",\"seed\":" << seed
                  << ",\"method\":\"" << method << "\",\"family\":\"" << family_name
                  << "\",\"budget\":" << budget << ",\"total_ns\":" << sorted[sorted.size() / 2]
                  << ",\"min_total_ns\":" << sorted.front() << ",\"max_total_ns\":" << sorted.back()
                  << ",\"outputs\":" << expected.outputs << ",\"checksum\":" << expected.checksum
                  << ",\"input_hash\":" << expected.input_hash << ",\"peak_working_set_bytes\":" << ws
                  << ",\"peak_commit_bytes\":" << commit;
        for (int j = 0; j < cb::CounterCount; ++j)
            std::cout << ",\"count_" << cb::counter_names[j] << "\":" << counted.phase.counts[j];
        std::cout << ",\"total_repeats_ns\":[";
        for (std::size_t k = 0; k < totals.size(); ++k) std::cout << (k ? "," : "") << totals[k];
        std::cout << "],\"timer_rounds\":[";
        for (std::size_t k = 0; k < timer_rounds.size(); ++k) {
            if (k) std::cout << ',';
            print_phases(timer_rounds[k]);
        }
        std::cout << "],\"core_rounds\":[";
        for (std::size_t k = 0; k < core_rounds.size(); ++k) {
            if (k) std::cout << ',';
            print_phases(core_rounds[k]);
        }
        std::cout << "]}\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 2;
    }
}
