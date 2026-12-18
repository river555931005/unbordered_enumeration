#include "bench_common.h"
#include "run_structure/crossing_certificate.h"
#include "run_structure/crossing_demand.h"
#include <iostream>
int main() {
    if (!bench::pin_to_core(2)) return 2;
    try {
        for (int sigma:{2,3,4,8,16,26,52}) {
            const auto input=bench::make_workload(bench::Family::Uniform,sigma,1<<24,171300);
            RotationScratch s;
            crossing_demand::find(input.word,0,s);
            const auto expected=s.indicator_;
            crossing_demand::find(input.word,3,s);
            if (s.indicator_!=expected) throw std::runtime_error("demand bitvector mismatch");
            crossing_certificate::find(input.word,s,nullptr,false,8,4);
            if (s.indicator_!=expected) throw std::runtime_error("certificate bitvector mismatch");
            std::cout<<"{\"n\":16777216,\"sigma\":"<<sigma<<",\"seed\":171300,\"compared_bits\":16777216,\"exact_equal\":true}\n"<<std::flush;
        }
    } catch (const std::exception &e) { std::cerr<<e.what()<<'\n'; return 1; }
}
