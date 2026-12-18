// Correctness only. No timers. Compile with -std=c++17 -I src.
#include "run_structure/cr_full_hierarchy.h"
#include <iostream>
#include <random>
using H=cr_delta::FullHierarchy;
using Word=std::string_view;
namespace cr=circular_runs;
struct Oracle {
    H h;
    cr::Scratch scratch;
    int n;
    std::string prev;
    long long words=0,patches=0,parents=0,failed=0,flips=0,rebuild=0;
    Oracle(int n):h(n),n(n){}
    void accept(Word w,unsigned same,bool brute=true) {
        if (prev.size() && w.substr(0,same)!=Word(prev).substr(0,same)) throw std::logic_error("prefix");
        auto old=h.bits();
        int cnt=h.update(w,same,[&](H::Step step,int b,bool flag){
            if (step==H::Step::patch) {
                if (b<n-int(same) || prev.empty()) throw std::logic_error("unshared");
                ++patches;
                parents+=flag;
            }
            if (step==H::Step::rebuild) rebuild+=flag;
            if (step==H::Step::certify) failed+=!flag;
        });
        cr::unbordered_rotations(w,scratch);
        if (h.bits()!=scratch.indicator) throw std::logic_error("CR mismatch: "+std::string(w));
        for (auto block:h.bits()) cnt-=__builtin_popcountll(block);
        if (cnt) throw std::logic_error("count");
        if (brute) {
            std::string ww=std::string(w)+std::string(w);
            for(int c=0;c<n;++c) {
                bool good=true;
                for(int d=1;d<n;++d)
                    if (!ww.compare(c,d,ww,c+n-d,d)) {good=false;break;}
                if (bool((h.bits()[c>>6]>>(c&63))&1)!=good)
                    throw std::logic_error("direct mismatch");
            }
        }
        if (!old.empty() && old!=h.bits()) ++flips;
        prev=w;
        ++words;
    }
};
int main(){
    long long total=0,p=0,a=0,f=0,r=0;
    std::string abc;
    for(int i=1;i<=255;++i) abc.push_back(char(i));
    for (auto [s,limit]:std::vector<std::pair<int,int>>{{2,19},{3,12},{4,9},{5,8},{8,6},{16,5},{26,4}}) {
        for(int n=1;n<=limit;++n){
            Oracle test(n);
            cr::detail::visit_lyndon_words(n,Word(abc).substr(0,s),Word(abc).substr(0,1),
                [&](Word w,unsigned same){test.accept(w,same);return false;});
            total+=test.words;p+=test.patches;a+=test.parents;f+=test.failed;r+=test.rebuild;
        }
    }
    std::cout<<"direct+CR "<<total<<" patches "<<p<<" parent "<<a<<" fail "<<f<<" blocked full "<<r<<'\n';
    if (!p || !a || !f || !r) return 1;
    Oracle ex(8);
    ex.accept("aaabbbcb",0); ex.accept("aaabbbcc",7); ex.accept("aaabbbcb",7);
    if(ex.flips!=2 || ex.patches!=2) return 2;

    std::mt19937 gen(99571);
    long long large=0,pat=0;
    for(int n:{15,16,17,31,32,33,63,64,65,96,127,128,129,256,513,1024}) {
        for(int sig:{2,3,8,26,64,255}){
            Oracle test(n);
            for(int i=0;i<256;++i) {
                // A unique minimal initial letter makes every extension Lyndon.
                int change=i ? 1+gen()%(n-1) : n-1;
                if (i%2) change=1+gen()%std::min(8,n-1);
                std::string w=i ? test.prev : std::string(n,1);
                for(int j=n-change;j<n;++j) w[j]=char(2+gen()%std::min(254,sig));
                test.accept(w,i && i%19 ? n-change : 0,n<=65);
            }
            large+=test.words;pat+=test.patches;
        }
    }
    std::cout<<"structured+CR "<<large<<" patches "<<pat<<'\n';
}
