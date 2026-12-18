// Reuse the exact benchmark templates. Only additional instrumented passes.
#include "core.hpp"

int main() try {
    int s,n,reps;
    std::ofstream profile("repeats.csv");
    profile<<"round,sigma,n,method,loops,outputs,generation,navigate,certify,rebuild,patch,lz,terminal,output,sa,factor,crossing,propagation,init,rotation,order0,order1,finish\n";
    while(std::cin>>s>>n>>reps) {
        check(n>=2 && n<=30 && s>=2 && s<=26 && reps>=1,"dimensions");
        U u[31]={},p[31]={},size=1;
        for(int i=1;i<=n;++i) {
            size*=s;
            check(size<=(1ULL<<31),"space");
            u[i]=(i==1?s:u[i-1]*s)-(i%2==0?u[i/2]:0);
            p[i]=size;
            for(int d=1;d<i;++d) if(i%d==0) p[i]-=p[d];
        }
        U parents=p[n]/n;
        auto validate=[&](int m,Stats st) {
            check(st.out==u[n],"wrong U");
            if(m>=1 && m<=4) check(st.parents==parents,"wrong Lyndon count");
            if(m==3) check(st.full+st.patch==parents,"wrong update counts");
        };

        for(int round=2;round<=3;++round) {
        for(int m=0;m<5;++m) {
            int loops=std::max<U>(1,(m==1?700:50000)/u[n]);
            Profile pr;
            pr.last=Clock::now();
            for(int k=0;k<loops;++k) {
                auto z=methods<false,true>[m](n,s,nullptr,&pr);
                pr.lap(Gen);
                validate(m,z);
            }
            profile<<round<<','<<s<<','<<n<<','<<names[m]<<','<<loops<<','<<u[n];
            for(auto x:pr.ns) profile<<','<<x;
            auto &l=pr.lz;
            profile<<','<<l.sa_build_ns<<','<<l.lz_candidate_build_ns+l.lz_phrase_compare_ns+l.lz_factor_postprocess_ns
                   <<','<<l.lz_crossing_ns<<','<<l.lz_propagation_ns;
            for(auto x:pr.crp.ns) profile<<','<<x;
            profile<<'\n';
        }

            profile.flush();
        }
    }
    return 0;
} catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
