#include "bench_common.h"
#include "run_structure/crossing_factorial.h"
#include <array>
#include <iostream>
#include <limits>
#if defined(_WIN32)
#include <psapi.h>
#endif

namespace {
namespace cf=crossing_factorial;
struct Result {
    std::uint64_t outputs=0,checksum=bench::kFnvOffset,input_hash=bench::kFnvOffset;
    std::int64_t generation=0,backend=0,scan=0;
    cf::Profile phase;
};
Result run(int n,int sigma,int samples,unsigned seed,int mask,bench::Family family,
           cf::Scratch &s,int mode) {
    Result r;
    for (int sample=0;sample<samples;++sample) {
        auto begin=mode?bench::Clock::now():bench::Clock::time_point{};
        auto workload=bench::make_workload(family,sigma,n,seed+static_cast<unsigned>(sample)*7919u);
        if (mode) r.generation+=std::chrono::duration_cast<std::chrono::nanoseconds>(bench::Clock::now()-begin).count();
        r.input_hash=bench::hash_u64(r.input_hash,workload.word_hash);
        begin=mode?bench::Clock::now():bench::Clock::time_point{};
        if (mask<0) {
            if (!mode) find_unbordered_rotations(workload.word,RepetitionAlgorithm::LzNoLcpStackSharedCrossing,s.rotations);
            else {
                MasterPhaseProfile old;
                find_unbordered_rotations_profiled_master(workload.word,s.rotations,old,
                    RepetitionAlgorithm::LzNoLcpStackSharedCrossing);
                const std::array<std::int64_t,10> values={old.scratch_reset_ns,old.doubled_text_ns,
                    old.coverage_init_ns,old.sa_build_ns,old.lz_factor_postprocess_ns,
                    old.lz_bucket_init_ns,old.lz_crossing_ns,old.lz_propagation_ns,
                    old.indicator_finish_ns,0};
                for (std::size_t i=0;i<values.size();++i) r.phase.ns[i]+=values[i];
            }
        } else cf::find(workload.word,static_cast<unsigned>(mask),s,mode?&r.phase:nullptr,mode==2);
        if (mode) r.backend+=std::chrono::duration_cast<std::chrono::nanoseconds>(bench::Clock::now()-begin).count();
        begin=mode?bench::Clock::now():bench::Clock::time_point{};
        for (int i=0;i<n;++i) if (s.rotations.is_unbordered(i)) {
            ++r.outputs;
            r.checksum=bench::hash_u64(r.checksum,static_cast<std::uint64_t>(sample)*n+i);
        }
        if (mode) r.scan+=std::chrono::duration_cast<std::chrono::nanoseconds>(bench::Clock::now()-begin).count();
    }
    return r;
}
void check(const Result &a,const Result &b) {
    if (a.outputs!=b.outputs || a.checksum!=b.checksum || a.input_hash!=b.input_hash)
        throw std::runtime_error("repeated input/output mismatch");
}
}
int main(int argc,char **argv) {
    try {
        if (argc!=10) throw std::invalid_argument("usage: crossing_factorial n sigma samples repeats seed core method family detailed(0|1)");
        const int n=std::stoi(argv[1]),sigma=std::stoi(argv[2]),samples=std::stoi(argv[3]);
        const int repeats=std::stoi(argv[4]),core=std::stoi(argv[6]),detailed=std::stoi(argv[9]);
        const unsigned seed=static_cast<unsigned>(std::stoul(argv[5]));
        const std::string method=argv[7],family_name=argv[8];
        int mask=-1;
        if (method!="base") {
            if (method.size()!=3 || method.find_first_not_of("01")!=std::string::npos)
                throw std::invalid_argument("method must be base or 000..111 (A,B,C)");
            mask=(method[0]-'0')+2*(method[1]-'0')+4*(method[2]-'0');
        }
        bench::Family family;
        if (n<2 || n>(std::numeric_limits<int>::max()-2)/4 || sigma<2 || sigma>52 ||
            samples<1 || repeats<1 || core<0 || core>=static_cast<int>(sizeof(std::uintptr_t)*8) ||
            (detailed!=0 && detailed!=1) || !bench::parse_family(family_name,family))
            throw std::invalid_argument("invalid arguments");
        if (!bench::pin_to_core(core)) throw std::runtime_error("cannot pin process");
        cf::Scratch scratch;
        const auto expected=run(n,sigma,samples,seed,mask,family,scratch,0);
        std::vector<std::int64_t> times;
        for (int i=0;i<repeats;++i) {
            const auto begin=bench::Clock::now();
            const auto r=run(n,sigma,samples,seed,mask,family,scratch,0);
            times.push_back(std::chrono::duration_cast<std::chrono::nanoseconds>(bench::Clock::now()-begin).count());
            check(expected,r);
        }
        const auto coarse=run(n,sigma,samples,seed,mask,family,scratch,1);
        check(expected,coarse);
        Result detail;
        if (detailed) {
            detail=run(n,sigma,samples,seed,mask,family,scratch,2);
            check(expected,detail);
            if (detail.phase.counts!=coarse.phase.counts) throw std::runtime_error("profile operation-count mismatch");
        }
        std::sort(times.begin(),times.end());
        std::uint64_t ws=0,commit=0;
#if defined(_WIN32)
        PROCESS_MEMORY_COUNTERS pmc{};
        if (!GetProcessMemoryInfo(GetCurrentProcess(),&pmc,sizeof(pmc))) throw std::runtime_error("memory query failed");
        ws=pmc.PeakWorkingSetSize; commit=pmc.PeakPagefileUsage;
#endif
        std::cout<<"{\"n\":"<<n<<",\"sigma\":"<<bench::effective_sigma(family,sigma)
            <<",\"samples\":"<<samples<<",\"repeats\":"<<repeats<<",\"seed\":"<<seed
            <<",\"method\":\""<<method<<"\",\"family\":\""<<family_name<<"\",\"mask\":"<<mask
            <<",\"detailed\":"<<detailed<<",\"total_ns\":"<<times[times.size()/2]
            <<",\"min_repeat_ns\":"<<times.front()<<",\"max_repeat_ns\":"<<times.back()
            <<",\"outputs\":"<<expected.outputs<<",\"checksum\":"<<expected.checksum
            <<",\"input_hash\":"<<expected.input_hash<<",\"peak_working_set_bytes\":"<<ws
            <<",\"peak_commit_bytes\":"<<commit;
        for (int mode=0;mode<2;++mode) {
            const auto &r=mode?detail:coarse;
            const std::string prefix=mode?"detail_":"coarse_";
            std::cout<<",\""<<prefix<<"generation_ns\":"<<r.generation
                <<",\""<<prefix<<"backend_ns\":"<<r.backend
                <<",\""<<prefix<<"scan_ns\":"<<r.scan;
            for (int i=0;i<cf::PhaseCount;++i)
                std::cout<<",\""<<prefix<<cf::phase_names[i]<<"_ns\":"<<r.phase.ns[i];
        }
        for (int i=0;i<cf::CounterCount;++i)
            std::cout<<",\"count_"<<cf::counter_names[i]<<"\":"<<coarse.phase.counts[i];
        std::cout<<"}\n";
    } catch (const std::exception &e) { std::cerr<<e.what()<<'\n'; return 2; }
}
