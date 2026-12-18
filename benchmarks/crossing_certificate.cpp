#include "bench_common.h"
#include "run_structure/crossing_adaptive.h"
#include "run_structure/crossing_certificate.h"
#if defined(CROSSING_DEMAND_FACTORIAL)
#include "run_structure/crossing_demand.h"
#endif
#include <iostream>
#include <limits>
#if defined(_WIN32)
#include <psapi.h>
#endif
namespace {
namespace ca=crossing_adaptive;
struct Result {
    std::uint64_t outputs=0,checksum=bench::kFnvOffset,input_hash=bench::kFnvOffset;
    std::int64_t generation=0,backend=0,scan=0;
    ca::Profile phase;
};
Result run(int n,int sigma,int samples,unsigned seed,const std::string &method,
           bench::Family family,RotationScratch &s,int mode,unsigned budget) {
    Result r;
    for (int sample=0;sample<samples;++sample) {
        auto begin=mode?bench::Clock::now():bench::Clock::time_point{};
        auto workload=bench::make_workload(family,sigma,n,seed+static_cast<unsigned>(sample)*7919u);
        if (mode) r.generation+=std::chrono::duration_cast<std::chrono::nanoseconds>(bench::Clock::now()-begin).count();
        r.input_hash=bench::hash_u64(r.input_hash,workload.word_hash);
        begin=mode?bench::Clock::now():bench::Clock::time_point{};
        if (method=="base") {
            if (!mode) find_unbordered_rotations(workload.word,RepetitionAlgorithm::LzNoLcpStackSharedCrossing,s);
            else {
                MasterPhaseProfile old;
                find_unbordered_rotations_profiled_master(workload.word,s,old,RepetitionAlgorithm::LzNoLcpStackSharedCrossing);
                const std::array<std::int64_t,10> values={old.scratch_reset_ns,old.doubled_text_ns,
                    old.coverage_init_ns,old.sa_build_ns,old.lz_factor_postprocess_ns,
                    old.lz_bucket_init_ns,old.lz_crossing_ns,old.lz_propagation_ns,old.indicator_finish_ns,0};
                for (std::size_t i=0;i<values.size();++i) r.phase.ns[i]+=values[i];
            }
        } else if (method=="sieve4" || method=="sieve8") {
            crossing_certificate::find(workload.word,s,mode?&r.phase:nullptr,mode==2,budget,method=="sieve4"?4:8);
        } else {
#if defined(CROSSING_DEMAND_FACTORIAL)
            const unsigned mask=static_cast<unsigned>(method[0]-'0')+2u*static_cast<unsigned>(method[1]-'0');
            crossing_demand::find(workload.word,mask,s,mode?&r.phase:nullptr,mode==2,budget);
#else
            ca::find(workload.word,method=="adaptive"?ca::Method::Adaptive:ca::Method::SharedControl,
                     s,mode?&r.phase:nullptr,mode==2,budget);
#endif
        }
        if (mode) r.backend+=std::chrono::duration_cast<std::chrono::nanoseconds>(bench::Clock::now()-begin).count();
        begin=mode?bench::Clock::now():bench::Clock::time_point{};
        for (int i=0;i<n;++i) if (s.is_unbordered(i)) {
            ++r.outputs; r.checksum=bench::hash_u64(r.checksum,static_cast<std::uint64_t>(sample)*n+i);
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
        if (argc!=11) throw std::invalid_argument("usage: benchmark n sigma samples repeats seed core method family detailed budget");
        int n=std::stoi(argv[1]),sigma=std::stoi(argv[2]),samples=std::stoi(argv[3]),repeats=std::stoi(argv[4]);
        unsigned seed=static_cast<unsigned>(std::stoul(argv[5])),budget=static_cast<unsigned>(std::stoul(argv[10]));
        int core=std::stoi(argv[6]),detailed=std::stoi(argv[9]);
        std::string method=argv[7],family_name=argv[8]; bench::Family family;
#if defined(CROSSING_DEMAND_FACTORIAL)
        const bool valid_method=method=="base" || method=="sieve4" || method=="sieve8" || (method.size()==2 && method.find_first_not_of("01")==std::string::npos);
#else
        const bool valid_method=method=="base" || method=="control" || method=="adaptive";
#endif
        if (n<2 || n>(std::numeric_limits<int>::max()-2)/4 || sigma<2 || sigma>52 || samples<1 ||
            repeats<1 || core<0 || core>=static_cast<int>(sizeof(std::uintptr_t)*8) ||
            (detailed!=0 && detailed!=1) || budget>1024 ||
            !valid_method || !bench::parse_family(family_name,family))
            throw std::invalid_argument("invalid arguments");
        if (!bench::pin_to_core(core)) throw std::runtime_error("cannot pin process");
        RotationScratch s;
        auto expected=run(n,sigma,samples,seed,method,family,s,0,budget);
        std::vector<std::int64_t> times;
        for (int i=0;i<repeats;++i) {
            auto begin=bench::Clock::now(); auto r=run(n,sigma,samples,seed,method,family,s,0,budget);
            times.push_back(std::chrono::duration_cast<std::chrono::nanoseconds>(bench::Clock::now()-begin).count());
            check(expected,r);
        }
        std::vector<Result> coarse_rounds;
        for (int i=0;i<repeats;++i) {
            coarse_rounds.push_back(run(n,sigma,samples,seed,method,family,s,1,budget));
            check(expected,coarse_rounds.back());
            if (coarse_rounds.front().phase.counts!=coarse_rounds.back().phase.counts)
                throw std::runtime_error("coarse count mismatch");
        }
        auto coarse=coarse_rounds.front();
        for (std::size_t i=1;i<coarse_rounds.size();++i) {
            coarse.generation+=coarse_rounds[i].generation;
            coarse.backend+=coarse_rounds[i].backend; coarse.scan+=coarse_rounds[i].scan;
            for (int j=0;j<ca::PhaseCount;++j) coarse.phase.ns[j]+=coarse_rounds[i].phase.ns[j];
        }
        coarse.generation/=repeats; coarse.backend/=repeats; coarse.scan/=repeats;
        for (auto &v:coarse.phase.ns) v/=repeats;
        Result detail;
        if (detailed) {
            detail=run(n,sigma,samples,seed,method,family,s,2,budget); check(expected,detail);
            if (coarse.phase.counts!=detail.phase.counts) throw std::runtime_error("profile count mismatch");
        }
        std::sort(times.begin(),times.end()); std::uint64_t ws=0,commit=0;
#if defined(_WIN32)
        PROCESS_MEMORY_COUNTERS pmc{};
        if (!GetProcessMemoryInfo(GetCurrentProcess(),&pmc,sizeof(pmc))) throw std::runtime_error("memory query failed");
        ws=pmc.PeakWorkingSetSize; commit=pmc.PeakPagefileUsage;
#endif
        std::cout<<"{\"n\":"<<n<<",\"sigma\":"<<bench::effective_sigma(family,sigma)<<",\"samples\":"<<samples
            <<",\"repeats\":"<<repeats<<",\"seed\":"<<seed<<",\"method\":\""<<method<<"\",\"family\":\""<<family_name
            <<"\",\"budget\":"<<budget<<",\"detailed\":"<<detailed<<",\"total_ns\":"<<times[times.size()/2]
            <<",\"min_repeat_ns\":"<<times.front()<<",\"max_repeat_ns\":"<<times.back()<<",\"outputs\":"<<expected.outputs
            <<",\"checksum\":"<<expected.checksum<<",\"input_hash\":"<<expected.input_hash
            <<",\"peak_working_set_bytes\":"<<ws<<",\"peak_commit_bytes\":"<<commit;
        for (int mode=0;mode<2;++mode) {
            auto &r=mode?detail:coarse; std::string prefix=mode?"detail_":"coarse_";
            std::cout<<",\""<<prefix<<"generation_ns\":"<<r.generation<<",\""<<prefix<<"backend_ns\":"<<r.backend
                <<",\""<<prefix<<"scan_ns\":"<<r.scan;
            for (int i=0;i<ca::PhaseCount;++i) std::cout<<",\""<<prefix<<ca::phase_names[i]<<"_ns\":"<<r.phase.ns[i];
        }
        for (int i=0;i<ca::CounterCount;++i) std::cout<<",\"count_"<<ca::counter_names[i]<<"\":"<<coarse.phase.counts[i];
        std::cout<<",\"coarse_rounds\":[";
        for (std::size_t k=0;k<coarse_rounds.size();++k) {
            const auto &r=coarse_rounds[k];
            if (k) std::cout<<',';
            std::cout<<"{\"generation_ns\":"<<r.generation<<",\"backend_ns\":"<<r.backend<<",\"scan_ns\":"<<r.scan;
            for (int j=0;j<ca::PhaseCount;++j) std::cout<<",\""<<ca::phase_names[j]<<"_ns\":"<<r.phase.ns[j];
            std::cout<<'}';
        }
        std::cout<<"],\"total_repeats_ns\":[";
        for (std::size_t k=0;k<times.size();++k) { if (k) std::cout<<','; std::cout<<times[k]; }
        std::cout<<"]}\n";
    } catch (const std::exception &e) { std::cerr<<e.what()<<'\n'; return 2; }
}
