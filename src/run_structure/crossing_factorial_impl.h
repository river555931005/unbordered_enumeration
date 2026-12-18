// Included once at the end of repetition.cpp to reuse its private bucket type.
// Kept separate so the pre-existing production crossing functions stay intact.
#include "crossing_factorial.h"
#include <limits>
#include <memory>

namespace {
namespace cf = crossing_factorial;
using CfClock = std::chrono::steady_clock;

template <bool Enabled> class CfTimer {
    std::int64_t *target_;
    CfClock::time_point begin_;
  public:
    explicit CfTimer(std::int64_t *target) : target_(target) {
        if constexpr (Enabled) begin_ = CfClock::now();
    }
    ~CfTimer() {
        if constexpr (Enabled)
            *target_ += std::chrono::duration_cast<std::chrono::nanoseconds>(CfClock::now()-begin_).count();
    }
};

template <bool LeftCap, bool RightCap, bool Profile, typename Reporter, typename Stop>
void cf_boundary(int offset, std::string_view left, std::string_view right,
                 std::string_view text, int cap, CrossingWorkspace &w,
                 Reporter &report, Stop &stop, cf::Profile &p) {
    const int a = static_cast<int>(left.size()), b = static_cast<int>(right.size());
    w.pattern.resize(b);
    { CfTimer<Profile> t(&p.ns[cf::LPright]); KMP_LP_pattern(w.pattern, right); }
    w.lp.resize(a);
    { CfTimer<Profile> t(&p.ns[cf::LPtext]); KMP_LP_text_preprocessed(w.lp,right,text,w.pattern); }
    w.ls.resize(a);
    { CfTimer<Profile> t(&p.ns[cf::LSleft]); KMP_LS_pattern(w.ls,left); }
    const int begin = LeftCap ? std::max(0,a-cap) : 0;
    if constexpr (Profile) p.counts[cf::LeftSkipped] += begin;
    {
        CfTimer<Profile> t(&p.ns[cf::LeftLoop]);
        if (begin == 0) {
            if constexpr (Profile) ++p.counts[cf::LeftCandidates];
            if (w.lp[0] >= a) {
                report(offset-a,offset+w.lp[0]-1,a);
                if (stop()) return;
            }
        }
        for (int i=std::max(1,begin); i<a; ++i) {
            if constexpr (Profile) ++p.counts[cf::LeftCandidates];
            if (w.ls[i-1]+w.lp[i] >= a-i) {
                report(offset-w.ls[i-1]-a+i,offset+w.lp[i]-1,a-i);
                if (stop()) return;
            }
        }
    }
    w.lp.resize(b);
    { CfTimer<Profile> t(&p.ns[cf::LStext]); KMP_LS_text_preprocessed(w.lp,left,text,w.ls); }
    const int count = RightCap ? std::min(b,cap) : b;
    if constexpr (Profile) p.counts[cf::RightSkipped] += b-count;
    {
        CfTimer<Profile> t(&p.ns[cf::RightLoop]);
        for (int i=0; i<std::min(b-1,count); ++i) {
            if constexpr (Profile) ++p.counts[cf::RightCandidates];
            if (w.lp[i]+w.pattern[i+1] >= i+1) {
                report(offset-w.lp[i],offset+i+w.pattern[i+1],i+1);
                if (stop()) return;
            }
        }
        if (count == b) {
            if constexpr (Profile) ++p.counts[cf::RightCandidates];
            if (w.lp[b-1] >= b) report(offset-w.lp[b-1],offset+b-1,b);
        }
    }
}

template <bool Deferred, bool Profile> class CfCoverage {
    int n_,first_,covered_=0;
    cf::Scratch &s_;
    cf::Profile &p_;
    int next(int position) {
        if constexpr (Profile) ++p_.counts[cf::FindCalls];
        auto &v=s_.rotations.next_uncovered;
        int root=position;
        while (v[root]!=root) {
            if constexpr (Profile) ++p_.counts[cf::FindHops];
            root=v[root];
        }
        while (v[position]!=position) {
            const int parent=v[position]; v[position]=root; position=parent;
        }
        return root;
    }
  public:
    CfCoverage(int n,cf::Scratch &s,cf::Profile &p) : n_(n),first_(n/2),s_(s),p_(p) {
        if constexpr (Deferred) s.difference.assign(static_cast<std::size_t>(n)+1,0);
        else {
            s.rotations.bordered.assign(n,0);
            s.rotations.next_uncovered.resize(static_cast<std::size_t>(n)+1);
            for (int i=0;i<=n;++i) s.rotations.next_uncovered[i]=i;
        }
    }
    bool complete() const { return !Deferred && covered_==n_; }
    void add(int start,int end,int period) {
        if constexpr (Profile) ++p_.counts[cf::CoverageCalls];
        if (period>n_/2 || complete()) return;
        int l=std::max(start+period,first_)-first_;
        int r=std::min(end-period+1,first_+n_-1)-first_;
        if (l>r) return;
        if constexpr (Profile) ++p_.counts[cf::ValidIntervals];
        if constexpr (Deferred) {
            // 64-bit endpoints and active count: no 32-bit overlap overflow.
            ++s_.difference[l]; --s_.difference[r+1];
            if constexpr (Profile) p_.counts[cf::DiffUpdates]+=2;
        } else {
            for (int x=next(l);x<=r;x=next(x)) {
                s_.rotations.bordered[x]=1; ++covered_;
                if constexpr (Profile) ++p_.counts[cf::NewMarks];
                s_.rotations.next_uncovered[x]=next(x+1);
            }
        }
    }
    void finish() {
        auto &out=s_.rotations.indicator_;
        out.assign((static_cast<std::size_t>(n_)+63)/64,0);
        std::int64_t active=0;
        for (int i=0;i<n_;++i) {
            bool bordered;
            if constexpr (Deferred) { active+=s_.difference[i]; bordered=active!=0; }
            else bordered=s_.rotations.bordered[i]!=0;
            if (!bordered) {
                int rotation=first_+i;
                if (rotation>=n_) rotation-=n_;
                out[static_cast<std::size_t>(rotation)>>6] |= 1ULL<<(rotation&63);
            }
        }
    }
};

template <unsigned Mask,bool Profile,bool Detailed>
void cf_run(std::string_view word,cf::Scratch &s,cf::Profile &p) {
    static_assert(!Detailed || Profile);
    constexpr bool deferred=(Mask&4)!=0;
    const int n=static_cast<int>(word.size());
    {
        CfTimer<Profile> t(&p.ns[cf::Reset]);
        if constexpr (deferred) {
            // Do not reserve unused DSU arrays in the difference backend.
            s.rotations.word_length_=n;
            s.rotations.sparse_unbordered_rotations_valid_=false;
            s.rotations.sparse_unbordered_rotations_.clear();
            s.rotations.doubled.reserve(static_cast<std::size_t>(n)*2+1);
            s.rotations.indicator_.reserve((static_cast<std::size_t>(n)+63)/64);
        } else s.rotations.reset(n);
    }
    if (!n) { s.rotations.indicator_.clear(); return; }
    {
        CfTimer<Profile> t(&p.ns[cf::Doubled]);
        s.rotations.doubled.assign(word.begin(),word.end());
        s.rotations.doubled.append(word.begin(),word.end());
        s.rotations.doubled.push_back('$');
    }
    std::unique_ptr<CfCoverage<deferred,Profile>> coverage;
    { CfTimer<Profile> t(&p.ns[cf::CoverageInit]); coverage=std::make_unique<CfCoverage<deferred,Profile>>(n,s,p); }
    const auto &text=s.rotations.doubled;
    std::vector<int> factors,sources;
    SAParsingPhaseProfile parse;
    SA_parsing_no_lcp_stack(text,factors,sources,Profile ? &parse : nullptr);
    if constexpr (Profile) {
        p.ns[cf::SA]+=parse.suffix.sa_build_ns;
        p.ns[cf::PostSA]+=parse.factor_postprocess_ns;
        p.counts[cf::Factors]+=factors.size();
    }
    std::unique_ptr<RepetitionBuckets> buckets;
    { CfTimer<Profile> t(&p.ns[cf::BucketsInit]); buckets=std::make_unique<RepetitionBuckets>(static_cast<int>(text.size())); }
    CrossingWorkspace w;
    auto store=[&](int start,int end,int period) {
        CfTimer<Detailed> report_timer(&p.ns[cf::CrossReport]);
        if constexpr (Profile) ++p.counts[cf::CrossCalls];
        if (period>n/2) {
            if constexpr (Profile) ++p.counts[cf::PeriodRejected];
            return;
        }
        { CfTimer<Detailed> t(&p.ns[cf::CrossStore]); buckets->add(start,end,period); }
        if constexpr (Profile) ++p.counts[cf::CrossStored];
        { CfTimer<Detailed> t(&p.ns[cf::CrossCoverage]); coverage->add(start,end,period); }
    };
    auto stop=[&] { return coverage->complete(); };
    {
        CfTimer<Profile> timer(&p.ns[cf::Crossing]);
        for (int i=2;i<static_cast<int>(factors.size());++i) {
            const int length=2*(factors[i-1]-factors[i-2])+(factors[i]-factors[i-1]);
            const int begin=std::max(factors[i-1]-length+1,0), boundary=factors[i-1]+1;
            const std::string_view view(text);
            const auto left=view.substr(begin,boundary-begin);
            const auto right=view.substr(boundary,factors[i]-factors[i-1]);
            if constexpr (Profile) ++p.counts[cf::Boundaries];
            cf_boundary<(Mask&1)!=0,(Mask&2)!=0,Profile>(boundary,left,right,
                view.substr(begin,left.size()+right.size()),n/2,w,store,stop,p);
            if (stop()) break;
        }
    }
    {
        CfTimer<Profile> timer(&p.ns[cf::Propagation]);
        if (!stop()) for (int i=1;i<static_cast<int>(factors.size());++i) {
            if (sources[i]==-1) continue;
            const int end=sources[i]+factors[i]-factors[i-1]-1;
            const int offset=factors[i-1]+1-sources[i];
            for (int source=sources[i];source<end;++source) {
                buckets->for_each_at(source,[&](const RepetitionNode &node) {
                    if (stop() || node.end>end) return;
                    CfTimer<Detailed> report_timer(&p.ns[cf::PropReport]);
                    const int a=node.start+offset,b=node.end+offset;
                    { CfTimer<Detailed> t(&p.ns[cf::PropStore]); buckets->add(a,b,node.period); }
                    if constexpr (Profile) ++p.counts[cf::PropStored];
                    { CfTimer<Detailed> t(&p.ns[cf::PropCoverage]); coverage->add(a,b,node.period); }
                });
                if (stop()) break;
            }
            if (stop()) break;
        }
    }
    { CfTimer<Profile> t(&p.ns[cf::Finish]); coverage->finish(); }
    { CfTimer<Profile> t(&p.ns[cf::Release]); buckets.reset(); coverage.reset(); }
}

template <unsigned Mask> void cf_dispatch(std::string_view word,cf::Scratch &s,cf::Profile *p,bool detailed) {
    cf::Profile dummy;
    if (!p) cf_run<Mask,false,false>(word,s,dummy);
    else if (detailed) cf_run<Mask,true,true>(word,s,*p);
    else cf_run<Mask,true,false>(word,s,*p);
}
} // namespace

void crossing_factorial::find(std::string_view word,unsigned mask,Scratch &s,Profile *p,bool detailed) {
    if (word.size()>(static_cast<std::size_t>(std::numeric_limits<int>::max())-2)/4)
        throw std::length_error("factorial doubled-text index exceeds int");
    switch (mask) {
#define CF_CASE(x) case x: cf_dispatch<x>(word,s,p,detailed); break
    CF_CASE(0); CF_CASE(1); CF_CASE(2); CF_CASE(3);
    CF_CASE(4); CF_CASE(5); CF_CASE(6); CF_CASE(7);
#undef CF_CASE
    default: throw std::invalid_argument("factorial mask must be 0..7");
    }
}

void crossing_factorial::witnesses(std::string_view left,std::string_view right,int cap,
                                   unsigned mask,std::vector<std::tuple<int,int,int>> &out) {
    if (left.empty() || right.empty() || cap<0 || mask>7) throw std::invalid_argument("boundary arguments");
    std::string text(left); text.append(right);
    CrossingWorkspace w; Profile p; out.clear();
    auto report=[&](int a,int b,int period) { if (period<=cap) out.emplace_back(a,b,period); };
    auto stop=[] { return false; };
    switch (mask&3) {
#define CF_LOCAL(x,A,B) case x: cf_boundary<A,B,false>(static_cast<int>(left.size()),left,right,text,cap,w,report,stop,p); break
    CF_LOCAL(0,false,false); CF_LOCAL(1,true,false); CF_LOCAL(2,false,true); CF_LOCAL(3,true,true);
#undef CF_LOCAL
    }
}
