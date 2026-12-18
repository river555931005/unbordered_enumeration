// Included once at the end of repetition.cpp, using the unchanged private
// RotationCoverage / RepetitionBuckets and shared-boundary implementation.
#include "crossing_adaptive.h"
#include "crossing_demand.h"
#include "crossing_certificate.h"
#include <limits>
#include <memory>

namespace {
namespace ca = crossing_adaptive;
template <bool Enabled> class CaTimer {
    std::int64_t *target_;
    std::chrono::steady_clock::time_point begin_;
  public:
    explicit CaTimer(std::int64_t *target) : target_(target) {
        if constexpr (Enabled) begin_ = std::chrono::steady_clock::now();
    }
    ~CaTimer() {
        if constexpr (Enabled)
            *target_ += std::chrono::duration_cast<std::chrono::nanoseconds>(
                std::chrono::steady_clock::now() - begin_).count();
    }
};

// Literal comparisons only: no hashes, vector instructions, SA/LCP index, or
// probabilistic answers. Exhaustion is not a failed match; it requests fallback.
template <bool Profile> class CaBudget {
    std::uint64_t remaining_, initial_;
    ca::Profile &p_;
  public:
    CaBudget(std::uint64_t remaining, ca::Profile &p) : remaining_(remaining), initial_(remaining), p_(p) {}
    ~CaBudget() {
        // Aggregate once per boundary, not once per character/match call.
        if constexpr (Profile) p_.counts[ca::CharacterComparisons] += initial_-remaining_;
    }
    template <bool Backward>
    bool match(const char *a, const char *b, int limit, int &length) {
        const int allowed = static_cast<int>(std::min<std::uint64_t>(remaining_, limit));
        length = 0;
        while (length < allowed) {
            const bool equal = Backward ? a[-length] == b[-length] : a[length] == b[length];
            if (!equal) break;
            ++length;
        }
        const auto used = static_cast<unsigned>(length + (length < allowed));
        remaining_ -= used;
        return length != allowed || allowed == limit;
    }
};

template <bool Profile, bool Detailed, typename Reporter, typename Stop>
void ca_boundary(int offset, std::string_view left, std::string_view right,
                 std::string_view text, CrossingWorkspace &w, Reporter &report,
                 Stop &stop, ca::Profile &profile, unsigned budget_factor) {
    const int a = static_cast<int>(left.size()), b = static_cast<int>(right.size());
    CaBudget<Profile> budget(static_cast<std::uint64_t>(budget_factor) * (a + b), profile);
    int pending_left = a;
    {
        CaTimer<Detailed> timer(&profile.ns[ca::LeftPass]);
        // Preserve the original LP_text Z-box recurrence, including its working-
        // length clipping. Only a pattern Z value actually requested is compared.
        // k_value replaces the sole previously-written LP[k] ever read.
        int k = 1, k_value = 0;
        for (int i = 0; i < a; ++i) {
            int lp = 0, ls = 0;
            bool reuse = false;
            if (i >= 2) {
                const int len = k + k_value - i;
                if (len > 0 && i-k < b) {
                    int z;
                    if (!budget.template match<false>(right.data(), right.data()+i-k,
                                                       std::min(len, b-i+k), z)) {
                        pending_left = i; break;
                    }
                    if (z < len) { lp = z; reuse = true; }
                }
                if (!reuse) {
                    const int start = i >= k+k_value-1 ? 0 : len-1;
                    const int limit = std::min(b, a-i);
                    lp = start;
                    if (start < limit) {
                        int extra;
                        if (!budget.template match<false>(right.data()+start, text.data()+i+start,
                                                           limit-start, extra)) {
                            pending_left = i; break;
                        }
                        lp += extra;
                    }
                    k = i; k_value = lp;
                }
            } else {
                if (!budget.template match<false>(right.data(), text.data()+i,
                                                   std::min(b, a+b-i), lp)) {
                    pending_left = i; break;
                }
                if (i == 1) k_value = lp;
            }
            // LS(left)[i-1] <= i. Even the longest possible suffix cannot
            // complete this period, so neither its value nor a table entry
            // is needed. LP's rolling state above is still maintained.
            if (lp+i < a-i) continue;
            if (i && !budget.template match<true>(left.data()+a-1, left.data()+i-1, i, ls)) {
                pending_left = i; break;
            }
            if (lp+ls >= a-i) {
                report(offset-ls-a+i, offset+lp-1, a-i);
                if (stop()) return;
            }
        }
    }
    if (pending_left != a) {
        if constexpr (Profile) {
            ++profile.counts[ca::LeftFallbacks];
            profile.counts[ca::TableEntries] += 2ULL * (a+b);
        }
        // No partial candidate was reported. Restart the table construction,
        // not the output: skip all already-committed candidates exactly once.
        CaTimer<Detailed> timer(&profile.ns[ca::Fallback]);
        w.pattern.resize(b); KMP_LP_pattern(w.pattern, right);
        w.lp.resize(a); KMP_LP_text_preprocessed(w.lp, right, text, w.pattern);
        w.ls.resize(a); KMP_LS_pattern(w.ls, left);
        for (int i=pending_left; i<a; ++i) {
            const int ls = i ? w.ls[i-1] : 0;
            if (ls+w.lp[i] >= a-i) {
                report(offset-ls-a+i, offset+w.lp[i]-1, a-i);
                if (stop()) return;
            }
        }
        w.lp.resize(b); KMP_LS_text_preprocessed(w.lp, left, text, w.ls);
        for (int period=1; period<=b; ++period) {
            const int lp = period == b ? 0 : w.pattern[period];
            if (w.lp[period-1]+lp >= period) {
                report(offset-w.lp[period-1], offset+period+lp-1, period);
                if (stop()) return;
            }
        }
        return;
    }
    int pending_right = b+1;
    {
        CaTimer<Detailed> timer(&profile.ns[ca::RightPass]);
        for (int period=1; period<=b; ++period) {
            if (period > (a+b)/2) break; // a + (b-period) < period
            int ls, lp;
            if (!budget.template match<true>(left.data()+a-1, text.data()+a+period-1, a, ls) ||
                !budget.template match<false>(right.data(), right.data()+period, b-period, lp)) {
                pending_right = period; break;
            }
            if (ls+lp >= period) {
                report(offset-ls, offset+period+lp-1, period);
                if (stop()) return;
            }
        }
    }
    if (pending_right <= b) {
        if constexpr (Profile) {
            ++profile.counts[ca::RightFallbacks];
            profile.counts[ca::TableEntries] += static_cast<std::uint64_t>(a)+2ULL*b;
        }
        CaTimer<Detailed> timer(&profile.ns[ca::Fallback]);
        w.pattern.resize(b); KMP_LP_pattern(w.pattern, right);
        w.ls.resize(a); KMP_LS_pattern(w.ls, left);
        w.lp.resize(b); KMP_LS_text_preprocessed(w.lp, left, text, w.ls);
        for (int period=pending_right; period<=b; ++period) {
            const int lp = period == b ? 0 : w.pattern[period];
            if (w.lp[period-1]+lp >= period) {
                report(offset-w.lp[period-1], offset+period+lp-1, period);
                if (stop()) return;
            }
        }
    }
}

#include "crossing_demand_boundary.h"
#include "crossing_certificate_boundary.h"

// 0=old shared control, 1=streaming prototype, 2=old shared with period cap,
// 3=direct demand, 4=direct demand with period cap. One common pipeline.
template <unsigned Strategy, bool Profile, bool Detailed>
void ca_run(std::string_view word, RotationScratch &s, ca::Profile &p, unsigned budget) {
    const int n = static_cast<int>(word.size());
    { CaTimer<Profile> t(&p.ns[ca::Reset]); s.reset(n); }
    if (!n) { s.indicator_.clear(); return; }
    {
        CaTimer<Profile> t(&p.ns[ca::Doubled]);
        s.doubled.assign(word); s.doubled.append(word); s.doubled.push_back('$');
    }
    std::unique_ptr<RotationCoverage> coverage;
    { CaTimer<Profile> t(&p.ns[ca::CoverageInit]); coverage = std::make_unique<RotationCoverage>(n,s.bordered,s.next_uncovered); }
    std::vector<int> factors, sources;
    SAParsingPhaseProfile parse;
    SA_parsing_no_lcp_stack(s.doubled, factors, sources, Profile ? &parse : nullptr);
    if constexpr (Profile) {
        p.ns[ca::SA] += parse.suffix.sa_build_ns;
        p.ns[ca::PostSA] += parse.factor_postprocess_ns;
        p.counts[ca::Factors] += factors.size();
    }
    std::unique_ptr<RepetitionBuckets> buckets;
    { CaTimer<Profile> t(&p.ns[ca::BucketsInit]); buckets = std::make_unique<RepetitionBuckets>(static_cast<int>(s.doubled.size())); }
    CrossingWorkspace w;
    auto store = [&](int start, int end, int period) {
        if (period > n/2) return;
        buckets->add(start,end,period); coverage->add(start,end,period);
        if constexpr (Profile) ++p.counts[ca::CrossStored];
    };
    auto stop = [&] { return coverage->complete(); };
    {
        CaTimer<Profile> t(&p.ns[ca::Crossing]);
        const std::string_view text(s.doubled);
        for (int i=2; i<static_cast<int>(factors.size()); ++i) {
            const int length=2*(factors[i-1]-factors[i-2])+(factors[i]-factors[i-1]);
            const int begin=std::max(factors[i-1]-length+1,0), boundary=factors[i-1]+1;
            const auto left=text.substr(begin,boundary-begin);
            const auto right=text.substr(boundary,factors[i]-factors[i-1]);
            const auto view=text.substr(begin,left.size()+right.size());
            if constexpr (Profile) {
                ++p.counts[ca::Boundaries];
                p.counts[ca::WindowCharacters] += left.size()+right.size();
            }
            if constexpr (Strategy>=5)
                cc_boundary<Strategy==5?4:8,Profile,Detailed>(boundary,left,right,view,n/2,w,store,stop,p,budget);
            else if constexpr (Strategy>=3)
                cd_boundary<Profile,Detailed>(boundary,left,right,view,Strategy==4?n/2:std::numeric_limits<int>::max(),w,store,stop,p,budget);
            else if constexpr (Strategy==1) ca_boundary<Profile,Detailed>(boundary,left,right,view,w,store,stop,p,budget);
            else {
                if constexpr (Profile) p.counts[ca::TableEntries] += 2*(left.size()+right.size());
                if constexpr (Strategy==2) cd_full_boundary(boundary,left,right,view,n/2,w,store,stop);
                else find_both_repetitions_shared_impl(boundary,left,right,view,w,store,stop);
            }
            if (stop()) break;
        }
    }
    {
        CaTimer<Profile> t(&p.ns[ca::Propagation]);
        if (!stop()) for (int i=1; i<static_cast<int>(factors.size()); ++i) {
            if (sources[i] == -1) continue;
            const int end=sources[i]+factors[i]-factors[i-1]-1;
            const int offset=factors[i-1]+1-sources[i];
            for (int source=sources[i]; source<end; ++source) {
                buckets->for_each_at(source,[&](const RepetitionNode &node) {
                    if (stop() || node.end > end) return;
                    const int start=node.start+offset, finish=node.end+offset;
                    buckets->add(start,finish,node.period); coverage->add(start,finish,node.period);
                    if constexpr (Profile) ++p.counts[ca::PropStored];
                });
                if (stop()) break;
            }
            if (stop()) break;
        }
    }
    { CaTimer<Profile> t(&p.ns[ca::Finish]); coverage->finish(s.indicator_); }
    { CaTimer<Profile> t(&p.ns[ca::Release]); buckets.reset(); coverage.reset(); }
}
template <unsigned Strategy> void ca_dispatch(std::string_view word,RotationScratch &s,ca::Profile *p,bool detailed,unsigned budget) {
    ca::Profile dummy;
    if (!p) ca_run<Strategy,false,false>(word,s,dummy,budget);
    else if (detailed) ca_run<Strategy,true,true>(word,s,*p,budget);
    else ca_run<Strategy,true,false>(word,s,*p,budget);
}
} // namespace

void crossing_adaptive::find(std::string_view word,Method method,RotationScratch &s,Profile *p,bool detailed,unsigned budget) {
    if (word.size() > (static_cast<std::size_t>(std::numeric_limits<int>::max())-2)/4 || budget > 1024)
        throw std::length_error("adaptive index/budget limit");
    if (method == Method::Adaptive) ca_dispatch<true>(word,s,p,detailed,budget);
    else if (method == Method::SharedControl) ca_dispatch<false>(word,s,p,detailed,budget);
    else throw std::invalid_argument("adaptive method");
}
void crossing_adaptive::witnesses(std::string_view left,std::string_view right,
                                  std::vector<std::tuple<int,int,int>> &out,unsigned budget,Profile *p) {
    if (left.empty() || right.empty() || left.size()+right.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()) || budget>1024)
        throw std::invalid_argument("adaptive boundary arguments");
    std::string text(left); text.append(right);
    CrossingWorkspace w; Profile dummy; out.clear();
    auto report=[&](int a,int b,int period) { out.emplace_back(a,b,period); };
    auto stop=[] { return false; };
    if (p) ca_boundary<true,false>(static_cast<int>(left.size()),left,right,text,w,report,stop,*p,budget);
    else ca_boundary<false,false>(static_cast<int>(left.size()),left,right,text,w,report,stop,dummy,budget);
}

void crossing_demand::find(std::string_view word,unsigned mask,RotationScratch &s,Profile *p,bool detailed,unsigned budget) {
    if (word.size()>(static_cast<std::size_t>(std::numeric_limits<int>::max())-2)/4 || budget>1024)
        throw std::length_error("demand index/budget limit");
    switch (mask) {
    case 0: ca_dispatch<0>(word,s,p,detailed,budget); break;
    case 1: ca_dispatch<3>(word,s,p,detailed,budget); break;
    case 2: ca_dispatch<2>(word,s,p,detailed,budget); break;
    case 3: ca_dispatch<4>(word,s,p,detailed,budget); break;
    default: throw std::invalid_argument("demand mask must be 0..3");
    }
}
void crossing_demand::witnesses(std::string_view left,std::string_view right,int cap,
                                std::vector<std::tuple<int,int,int>> &out,unsigned budget,Profile *p) {
    if (left.empty() || right.empty() || cap<0 || left.size()+right.size()>static_cast<std::size_t>(std::numeric_limits<int>::max()) || budget>1024)
        throw std::invalid_argument("demand boundary arguments");
    std::string text(left); text.append(right); CrossingWorkspace w; Profile dummy; out.clear();
    auto report=[&](int a,int b,int period) { out.emplace_back(a,b,period); };
    auto stop=[] { return false; };
    if (p) cd_boundary<true,false>(static_cast<int>(left.size()),left,right,text,cap,w,report,stop,*p,budget);
    else cd_boundary<false,false>(static_cast<int>(left.size()),left,right,text,cap,w,report,stop,dummy,budget);
}

void crossing_certificate::find(std::string_view word,RotationScratch &s,
    ca::Profile *p,bool detailed,unsigned budget,unsigned max_block) {
    if (word.size()>(static_cast<std::size_t>(std::numeric_limits<int>::max())-2)/4 || budget>1024)
        throw std::length_error("certificate index/budget limit");
    if (max_block==4) ca_dispatch<5>(word,s,p,detailed,budget);
    else if (max_block==8) ca_dispatch<6>(word,s,p,detailed,budget);
    else throw std::invalid_argument("certificate max_block must be 4 or 8");
}
void crossing_certificate::witnesses(std::string_view left,std::string_view right,int cap,
    std::vector<std::tuple<int,int,int>> &out,unsigned budget,unsigned max_block,
    ca::Profile *p,std::size_t limit) {
    if (left.empty() || right.empty() || cap<0 ||
        left.size()+right.size()>static_cast<std::size_t>(std::numeric_limits<int>::max()) ||
        budget>1024 || (max_block!=4 && max_block!=8))
        throw std::invalid_argument("certificate boundary arguments");
    std::string text(left); text.append(right); CrossingWorkspace w; ca::Profile dummy; out.clear();
    if (!limit) return;
    auto report=[&](int a,int b,int period) { out.emplace_back(a,b,period); };
    auto stop=[&] { return out.size()>=limit; };
    auto &profile=p?*p:dummy;
    if (max_block==4) {
        if (p) cc_boundary<4,true,false>(left.size(),left,right,text,cap,w,report,stop,profile,budget);
        else cc_boundary<4,false,false>(left.size(),left,right,text,cap,w,report,stop,profile,budget);
    } else {
        if (p) cc_boundary<8,true,false>(left.size(),left,right,text,cap,w,report,stop,profile,budget);
        else cc_boundary<8,false,false>(left.size(),left,right,text,cap,w,report,stop,profile,budget);
    }
}
