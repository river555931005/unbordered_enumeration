#include "run_structure/cr_hierarchy.h"
#include "run_structure/repetition.h"
#include "run_structure/cr_full_hierarchy.h"
#include <fstream>
#include <chrono>
#include <iostream>
#include <random>
#include <array>
#include <algorithm>

using namespace cr_delta;
namespace cr = circular_runs;
using U = std::uint64_t;
using Clock = std::chrono::steady_clock;
constexpr Word abc="abcdefghijklmnopqrstuvwxyz";
static void check(bool ok,const char *msg) { if(!ok) throw std::runtime_error(msg); }
using H=FullHierarchy;
struct Stats {
    U out=0,parents=0,full=0,patch=0,cert=0,pass=0,up=0,root_fail=0,empty=0;
    U level[32][3]={}; // attempted, certified, used
    void event(H::Step step,int b,bool flag) {
        int i=b ? __builtin_ctz(unsigned(b)) : 0;
        if (step==H::Step::certify) {
            ++cert;pass+=flag;++level[i][0];level[i][1]+=flag;
        } else if(step==H::Step::patch) {
            ++patch;up+=flag;++level[i][2];
        } else if(step==H::Step::rebuild) {++full;root_fail+=flag;}
    }
};
enum Part {Gen,Nav,Cert,Rebuild,PatchTime,LZtime,Terminal,OutputTime,Parts};
struct Profile {
    U ns[Parts]={};
    Clock::time_point last;
    MasterPhaseProfile lz;
    cr::Profile crp;
    void lap(Part p){
        auto now=Clock::now();
        ns[p]+=std::chrono::duration_cast<std::chrono::nanoseconds>(now-last).count();
        last=now;
    }
};

// Exact-length depth-first traversal. Use the string operations in
// benchmarks/nielsen_generated_explicit.cpp, without sampling parents.
template<bool profile,class F> void native(int n,int s,F emit,Profile *pr) {
    auto visit=[&](auto &&self,const std::string &p)->void {
        if(int(p.size())==n) {emit(p);return;}
        int h=int(p.size())/2;
        const bool terminal=2*h+2>=n;
        if constexpr(profile) if(terminal) pr->lap(Gen);
        if(2*h+1==n) {
            for(int x=0;x<s;++x) {
                std::string w=p.substr(0,h);
                w.push_back('a'+x);
                w+=p.substr(h,h);
                emit(w);
            }
            if constexpr(profile) pr->lap(Terminal);
            return;
        }
        for(int x=0;x<s;++x) for(int y=0;y<s;++y) {
            char a='a'+x,b='a'+y;
            if(a!=p.back() || b!=p.front() || p.substr(1,h-1)!=p.substr(h,h-1)) {
                std::string w=p.substr(0,h);
                w.push_back(a);
                w.push_back(b);
                w+=p.substr(h,h);
                self(self,w);
            }
        }
        if constexpr(profile) if(terminal) pr->lap(Terminal);
    };
    for(int x=0;x<s;++x) for(int y=0;y<s;++y)
        if(x!=y) visit(visit,std::string{char('a'+x),char('a'+y)});
    if constexpr(profile) pr->lap(n==2 ? Terminal : Gen);
}

// One injective base-s index per length-n word. Audit runs outside timed passes.
struct Audit {
    Bits seen;
    int s,n;
    U place;
    Audit(int n,int s,U space):seen((space+63)/64),s(s),n(n),place(space/s){}
    U encode(Word w) {
        check(int(w.size())==n,"length");
        U id=0;
        for(char c:w) {check(c>='a' && c<'a'+s,"letter");id=id*s+(c-'a');}
        return id;
    }
    void put(U id) {
        U mask=U(1)<<(id%64);
        check(!(seen.at(id/64)&mask),"duplicate");
        seen[id/64]|=mask;
    }
    void unpack(Word w,const Bits &bits,int expected) {
        U id=encode(w);
        int count=0;
        for(int i=0;i<n;++i) {
            if((bits.at(i/64)>>(i%64))&1) {put(id);++count;}
            U digit=w[i]-'a';
            id=(id-digit*place)*s+digit;
        }
        check(count==expected,"rotation count");
    }
};
static int count_bits(const Bits& b) {
    int r=0;
    for(auto x:b) r+=__builtin_popcountll(x);
    return r;
}
template<int M,bool verify,bool profile> static Stats enumerate(int n,int s,Audit *audit,Profile *pr) {
    Stats st;
    if constexpr(M==0) {
        native<profile>(n,s,[&](Word w){
            asm volatile(""::"r"(w.data()),"r"(w.size()):"memory");
            ++st.out;
            if constexpr(verify) audit->put(audit->encode(w));
        },pr);
    } else {
        struct Empty {};
        std::conditional_t<M==1,RotationScratch,Empty> lz;
        std::conditional_t<M==2,cr::Scratch,Empty> crs;
        auto make=[&](){
            if constexpr(M==3) return IntervalHierarchy(plan(n,s,Parameters::Log));
            else if constexpr(M==4) return H(n);
            else return Empty{};
        };
        auto hi=make();
        cr::detail::visit_lyndon_words(n,abc.substr(0,s),abc.substr(0,1),[&](Word w,unsigned same) {
            if constexpr(profile) pr->lap(Gen);
            const Bits *b;
            int count;
            if constexpr(M==1) {
                auto alg=RepetitionAlgorithm::LzNoLcpStackSharedCrossing;
                if constexpr(profile) find_unbordered_rotations_profiled_master(w,lz,pr->lz,alg);
                else find_unbordered_rotations(w,alg,lz);
                b=&lz.indicator_;
                if constexpr(profile) pr->lap(LZtime);
                count=count_bits(*b);
            } else if constexpr(M==2) {
                cr::detail::compute_rotations(w,crs,profile ? &pr->crp : nullptr,nullptr,true);
                b=&crs.indicator;
                if constexpr(profile) pr->lap(Rebuild);
                count=count_bits(*b);
            } else if constexpr(M==3) {
                if constexpr(profile) {
                    auto trace=[&](Stage step,int entries=0,int failures=0){
                        switch(step) {
                            case Stage::full: pr->lap(Rebuild);break;
                            case Stage::head: case Stage::navigate: pr->lap(Nav);break;
                            case Stage::certify: pr->lap(Cert);break;
                            default: pr->lap(PatchTime);
                        }
                    };
                    count=hi.update(w,same,trace);
                } else count=hi.update(w,same);
                b=&hi.state.scratch.indicator;
            } else {
                if constexpr(verify || profile) {
                    auto trace=[&](H::Step step,int width,bool flag){
                        if constexpr(profile) {
                            const Part parts[]={Nav,Cert,Rebuild,PatchTime};
                            pr->lap(parts[static_cast<int>(step)]);
                        }
                        if constexpr(verify) {
                            st.event(step,width,flag);
                            if(step==H::Step::certify && 2*width>(n-1)/2) ++st.empty;
                            if(step==H::Step::patch) check(int(same)>=n-width,"unshared certificate");
                        }
                    };
                    count=hi.update(w,same,trace);
                } else count=hi.update(w,same);
                b=&hi.bits();
            }
            asm volatile(""::"r"(w.data()),"r"(b->data()):"memory");
            st.out+=count;
            ++st.parents;
            if constexpr(verify) audit->unpack(w,*b,count);
            if constexpr(profile) pr->lap(OutputTime);
            return false;
        });
        if constexpr(M==3) {st.full=hi.state.full;st.patch=hi.state.patches;}
    }
    return st;
}
using Fn=Stats(*)(int,int,Audit*,Profile*);
template<bool V,bool P> constexpr Fn methods[]={enumerate<0,V,P>,enumerate<1,V,P>,enumerate<2,V,P>,enumerate<3,V,P>,enumerate<4,V,P>};
constexpr const char *names[]={"Nielsen","LZ","CR","Interval","Full"};
int main() try {
    int s,n,reps;
    std::mt19937 gen(18122026);
    std::ofstream profile("phases.csv"),levels("levels.csv");
    profile<<"sigma,n,method,loops,outputs,generation,navigate,certify,rebuild,patch,lz,terminal,output,sa,factor,crossing,propagation,init,rotation,order0,order1,finish\n";
    levels<<"sigma,n,b,attempts,successes,patches\n";
    std::cout<<"sigma,n,method,repeat,order,loops,elapsed_ns,outputs,parents,full,patch,attempts,successes,trivial,blocked_parent,blocked_full,verified\n";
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
        Bits ref;
        Stats auditstats[5];
        for(int m=0;m<5;++m) {
            Audit audit(n,s,size);
            auto z=methods<true,false>[m](n,s,&audit,nullptr);
            validate(m,z);
            auditstats[m]=z;
            if(m==4) {
                check(z.full+z.patch==parents && z.pass>=z.empty && z.cert>=z.pass,"trace");
                for(int i=0;i<30;++i) if((1<<i)<=n/4)
                    levels<<s<<','<<n<<','<<(1<<i)<<','<<z.level[i][0]<<','<<z.level[i][1]<<','<<z.level[i][2]<<'\n';
            }
            if(m==0) ref=std::move(audit.seen);
            else check(ref==audit.seen,"unequal output sets");
        }
        std::array<int,5> order={0,1,2,3,4};
        std::shuffle(order.begin(),order.end(),gen);
        for(int rep=1;rep<=reps;++rep) {
            for(int pos=0;pos<5;++pos) {
                int m=order[pos];
                int loops=std::max<U>(1,(m==1?700:50000)/u[n]);
                auto fn=methods<false,false>[m];
                Stats st;
                U total=0;
                auto begin=Clock::now();
                for(int i=0;i<loops;++i) {st=fn(n,s,nullptr,nullptr);total+=st.out;}
                auto ns=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-begin).count();
                validate(m,st);
                check(total==u[n]*loops,"wrong total");
                std::cout<<s<<','<<n<<','<<names[m]<<','<<rep<<','<<pos<<','<<loops<<','<<ns<<','
                         <<st.out<<','<<st.parents<<','<<auditstats[m].full<<','<<auditstats[m].patch<<','
                         <<auditstats[m].cert<<','<<auditstats[m].pass<<','<<auditstats[m].empty<<','
                         <<auditstats[m].up<<','<<auditstats[m].root_fail<<",1\n";
            }
            std::rotate(order.begin(),order.begin()+1,order.end());
        }
        for(int m=0;m<5;++m) {
            int loops=std::max<U>(1,(m==1?700:50000)/u[n]);
            Profile pr;
            pr.last=Clock::now();
            for(int k=0;k<loops;++k) {
                auto z=methods<false,true>[m](n,s,nullptr,&pr);
                pr.lap(Gen);
                validate(m,z);
            }
            profile<<s<<','<<n<<','<<names[m]<<','<<loops<<','<<u[n];
            for(auto x:pr.ns) profile<<','<<x;
            auto &l=pr.lz;
            profile<<','<<l.sa_build_ns<<','<<l.lz_candidate_build_ns+l.lz_phrase_compare_ns+l.lz_factor_postprocess_ns
                   <<','<<l.lz_crossing_ns<<','<<l.lz_propagation_ns;
            for(auto x:pr.crp.ns) profile<<','<<x;
            profile<<'\n';
        }
        profile.flush();levels.flush();std::cout.flush();
    }
} catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}


