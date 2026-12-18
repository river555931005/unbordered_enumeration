#include "bench_common.h"
#include "run_structure/repetition.h"
#include <algorithm>
#include <iomanip>
#include <iostream>
#include <limits>
#if defined(_WIN32)
#include <psapi.h>
#endif

namespace {
using Alg = RepetitionAlgorithm;
Alg algorithm(const std::string &name) {
    if (name == "AB-linked") return Alg::LzNoLcpSharedCrossing;
    if (name == "AB-stack") return Alg::LzNoLcpStackSharedCrossing;
    if (name == "logical") return Alg::LzStackSharedLogical;
    if (name == "reuse") return Alg::LzStackSharedReuse;
    if (name == "fused") return Alg::LzStackSharedFused;
    if (name == "reuse-fused") return Alg::LzStackSharedReuseFused;
    if (name == "EF-author") return Alg::EllertFischerRuns;
    throw std::invalid_argument("unknown method");
}
struct Result {
    std::uint64_t outputs = 0, checksum = bench::kFnvOffset, input_hash = bench::kFnvOffset;
    std::int64_t generation_ns = 0, backend_ns = 0, scan_ns = 0;
    MasterPhaseProfile phase;
};
Result run(int n, int sigma, int samples, unsigned seed, bench::Family family,
           Alg alg, RotationScratch &scratch, bool profile) {
    Result result;
    for (int sample = 0; sample < samples; ++sample) {
        auto begin = profile ? bench::Clock::now() : bench::Clock::time_point{};
        auto workload = bench::make_workload(family,sigma,n,seed+static_cast<unsigned>(sample)*7919u);
        if (profile) result.generation_ns += std::chrono::duration_cast<std::chrono::nanoseconds>(
            bench::Clock::now()-begin).count();
        result.input_hash = bench::hash_u64(result.input_hash,workload.word_hash);
        begin = profile ? bench::Clock::now() : bench::Clock::time_point{};
        if (profile) find_unbordered_rotations_profiled_master(workload.word,scratch,result.phase,alg);
        else find_unbordered_rotations(workload.word,alg,scratch);
        if (profile) result.backend_ns += std::chrono::duration_cast<std::chrono::nanoseconds>(
            bench::Clock::now()-begin).count();
        begin = profile ? bench::Clock::now() : bench::Clock::time_point{};
        for (int i = 0; i < n; ++i) {
            if (scratch.is_unbordered(i)) {
                ++result.outputs;
                result.checksum = bench::hash_u64(result.checksum,static_cast<std::uint64_t>(sample)*n+i);
            }
        }
        if (profile) result.scan_ns += std::chrono::duration_cast<std::chrono::nanoseconds>(
            bench::Clock::now()-begin).count();
    }
    return result;
}
void check(const Result &a, const Result &b) {
    if (a.outputs != b.outputs || a.checksum != b.checksum || a.input_hash != b.input_hash)
        throw std::runtime_error("input/output mismatch across repetitions");
}
} // namespace

int main(int argc, char **argv) {
    try {
        if (argc != 10) throw std::invalid_argument(
            "usage: crossing_runs_experiment n sigma samples repeats seed core method profile-repeats family");
        const int n=std::stoi(argv[1]), sigma=std::stoi(argv[2]), samples=std::stoi(argv[3]);
        const int repeats=std::stoi(argv[4]), core=std::stoi(argv[6]), profiles=std::stoi(argv[8]);
        const unsigned seed=static_cast<unsigned>(std::stoul(argv[5]));
        const std::string method=argv[7], family_name=argv[9];
        bench::Family family;
        if (!bench::parse_family(family_name,family) || n<2 ||
            n>(std::numeric_limits<int>::max()-2)/2 || sigma<2 || sigma>52 || samples<1 ||
            repeats<1 || profiles<1 || core>=static_cast<int>(sizeof(std::uintptr_t)*8))
            throw std::invalid_argument("invalid arguments");
        if (!bench::pin_to_core(core)) throw std::runtime_error("cannot pin benchmark process");
        const auto alg=algorithm(method);
        RotationScratch scratch;
        const auto expected=run(n,sigma,samples,seed,family,alg,scratch,false);
        std::vector<std::int64_t> durations;
        for (int i=0; i<repeats; ++i) {
            const auto begin=bench::Clock::now();
            const auto current=run(n,sigma,samples,seed,family,alg,scratch,false);
            durations.push_back(std::chrono::duration_cast<std::chrono::nanoseconds>(
                bench::Clock::now()-begin).count());
            check(expected,current);
        }
        std::vector<Result> profiled;
        for (int i=0; i<profiles; ++i) {
            profiled.push_back(run(n,sigma,samples,seed,family,alg,scratch,true));
            check(expected,profiled.back());
        }
        std::sort(durations.begin(),durations.end());
        auto phase = [&](auto selector) {
            std::vector<std::int64_t> values;
            for (const auto &r:profiled) values.push_back(selector(r));
            std::sort(values.begin(),values.end());
            return values[values.size()/2];
        };
        std::uint64_t peak_rss=0,peak_commit=0;
#if defined(_WIN32)
        PROCESS_MEMORY_COUNTERS pmc{};
        if (!GetProcessMemoryInfo(GetCurrentProcess(),&pmc,sizeof(pmc)))
            throw std::runtime_error("GetProcessMemoryInfo failed");
        peak_rss=pmc.PeakWorkingSetSize;
        peak_commit=pmc.PeakPagefileUsage;
#endif
        std::cout << "{\"n\":" << n << ",\"sigma\":" << bench::effective_sigma(family,sigma)
                  << ",\"samples\":" << samples << ",\"repeats\":" << repeats
                  << ",\"seed\":" << seed << ",\"method\":\"" << method
                  << "\",\"family\":\"" << family_name << "\",\"profile_repeats\":" << profiles
                  << ",\"total_ns\":" << durations[durations.size()/2]
                  << ",\"min_repeat_ns\":" << durations.front()
                  << ",\"max_repeat_ns\":" << durations.back()
                  << ",\"outputs\":" << expected.outputs
                  << ",\"checksum\":" << expected.checksum << ",\"input_hash\":" << expected.input_hash
                  << ",\"peak_working_set_bytes\":" << peak_rss
                  << ",\"peak_commit_bytes\":" << peak_commit;
        auto field=[&](const char *key,auto selector) { std::cout << ",\"" << key << "\":" << phase(selector); };
        field("generation_ns",[](const Result &r) { return r.generation_ns; });
        field("backend_ns",[](const Result &r) { return r.backend_ns; });
        field("scan_ns",[](const Result &r) { return r.scan_ns; });
#define PHASE_FIELD(key, member) field(key,[](const Result &r) { return r.phase.member; })
        PHASE_FIELD("reset_ns",scratch_reset_ns);
        PHASE_FIELD("doubled_ns",doubled_text_ns);
        PHASE_FIELD("coverage_ns",coverage_init_ns);
        PHASE_FIELD("sa_ns",sa_build_ns);
        PHASE_FIELD("plcp_ns",plcp_build_ns);
        PHASE_FIELD("lcp_ns",lcp_build_ns);
        PHASE_FIELD("candidate_ns",lz_candidate_build_ns);
        PHASE_FIELD("phrase_ns",lz_phrase_compare_ns);
        PHASE_FIELD("factor_postprocess_ns",lz_factor_postprocess_ns);
        PHASE_FIELD("bucket_ns",lz_bucket_init_ns);
        PHASE_FIELD("crossing_ns",lz_crossing_ns);
        PHASE_FIELD("propagation_ns",lz_propagation_ns);
        PHASE_FIELD("finish_ns",indicator_finish_ns);
        PHASE_FIELD("runs_build_ns",runs_build_ns);
        PHASE_FIELD("runs_coverage_ns",runs_coverage_ns);
#undef PHASE_FIELD
        std::cout << "}\n";
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 2;
    }
}
