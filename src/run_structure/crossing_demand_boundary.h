// Included inside repetition.cpp's anonymous namespace, after CaBudget.
// All comparisons and fallback tables use exactly the original witness rules.
template <typename Reporter, typename Stop>
void cd_full_boundary(int offset,std::string_view left,std::string_view right,
                      std::string_view text,int cap,CrossingWorkspace &w,
                      Reporter &report,Stop &stop) {
    const int a=static_cast<int>(left.size()),b=static_cast<int>(right.size());
    w.pattern.resize(b); KMP_LP_pattern(w.pattern,right);
    w.lp.resize(a); KMP_LP_text_preprocessed(w.lp,right,text,w.pattern);
    w.ls.resize(a); KMP_LS_pattern(w.ls,left);
    for (int i=std::max(0,a-cap);i<a;++i) {
        const int ls=i?w.ls[i-1]:0;
        if (ls+w.lp[i]>=a-i) {
            report(offset-ls-a+i,offset+w.lp[i]-1,a-i);
            if (stop()) return;
        }
    }
    w.lp.resize(b); KMP_LS_text_preprocessed(w.lp,left,text,w.ls);
    for (int p=1;p<=std::min(b,cap);++p) {
        const int lp=p==b?0:w.pattern[p];
        if (w.lp[p-1]+lp>=p) {
            report(offset-w.lp[p-1],offset+p+lp-1,p);
            if (stop()) return;
        }
    }
}

template <bool Profile,bool Detailed,typename Reporter,typename Stop>
void cd_boundary(int offset,std::string_view left,std::string_view right,
                 std::string_view text,int cap,CrossingWorkspace &w,
                 Reporter &report,Stop &stop,ca::Profile &profile,unsigned factor) {
    const int a=static_cast<int>(left.size()),b=static_cast<int>(right.size());
    const int left_begin=a-std::min({a,(a+b)/2,cap});
    const int right_end=std::min({b,(a+b)/2,cap});
    if (!cap) return;
    CaBudget<Profile> budget(static_cast<std::uint64_t>(factor)*(a+b),profile);
    int pending_left=a, cached_lp1=-1;
    {
        CaTimer<Detailed> timer(&profile.ns[ca::LeftPass]);
        // Crucial exactness invariant: if LP_text[1] <= a-1, the initial
        // Z box ends at/before a. All later boxes stay within a, and for i>=2
        // LP_text[i] == min(LCP(right,text[i:]), a-i). LP[0] is never read.
        // b<a guarantees the invariant without a probe. Otherwise test it;
        // an overflowing box takes the legacy fallback before any output.
        bool ready=true;
        if (a>=3 && b>=a) {
            if (!budget.template match<false>(right.data(),text.data()+1,a,cached_lp1) ||
                cached_lp1==a) ready=false;
        }
        if (!ready) pending_left=left_begin;
        else for (int i=left_begin;i<a;++i) {
            const int period=a-i;
            int lp,ls=0;
            if (i==1 && cached_lp1>=0) lp=cached_lp1;
            else if (!budget.template match<false>(right.data(),text.data()+i,
                                                    i<2?b:std::min(b,period),lp)) {
                pending_left=i; break;
            }
            if (lp+i<period) continue;
            if (i && !budget.template match<true>(left.data()+a-1,left.data()+i-1,i,ls)) {
                pending_left=i; break;
            }
            if (ls+lp>=period) {
                report(offset-ls-period,offset+lp-1,period);
                if (stop()) return;
            }
        }
    }
    if (pending_left!=a) {
        if constexpr (Profile) {
            ++profile.counts[ca::LeftFallbacks];
            profile.counts[ca::TableEntries]+=2ULL*(a+b);
        }
        CaTimer<Detailed> timer(&profile.ns[ca::Fallback]);
        w.pattern.resize(b); KMP_LP_pattern(w.pattern,right);
        w.lp.resize(a); KMP_LP_text_preprocessed(w.lp,right,text,w.pattern);
        w.ls.resize(a); KMP_LS_pattern(w.ls,left);
        for (int i=pending_left;i<a;++i) {
            const int ls=i?w.ls[i-1]:0;
            if (ls+w.lp[i]>=a-i) {
                report(offset-ls-a+i,offset+w.lp[i]-1,a-i);
                if (stop()) return;
            }
        }
        w.lp.resize(b); KMP_LS_text_preprocessed(w.lp,left,text,w.ls);
        for (int p=1;p<=right_end;++p) {
            const int lp=p==b?0:w.pattern[p];
            if (w.lp[p-1]+lp>=p) {
                report(offset-w.lp[p-1],offset+p+lp-1,p);
                if (stop()) return;
            }
        }
        return;
    }
    int pending_right=right_end+1;
    {
        CaTimer<Detailed> timer(&profile.ns[ca::RightPass]);
        for (int p=1;p<=right_end;++p) {
            int ls,lp;
            if (!budget.template match<true>(left.data()+a-1,text.data()+a+p-1,a,ls) ||
                !budget.template match<false>(right.data(),right.data()+p,b-p,lp)) {
                pending_right=p; break;
            }
            if (ls+lp>=p) {
                report(offset-ls,offset+p+lp-1,p);
                if (stop()) return;
            }
        }
    }
    if (pending_right<=right_end) {
        if constexpr (Profile) {
            ++profile.counts[ca::RightFallbacks];
            profile.counts[ca::TableEntries]+=static_cast<std::uint64_t>(a)+2ULL*b;
        }
        CaTimer<Detailed> timer(&profile.ns[ca::Fallback]);
        w.pattern.resize(b); KMP_LP_pattern(w.pattern,right);
        w.ls.resize(a); KMP_LS_pattern(w.ls,left);
        w.lp.resize(b); KMP_LS_text_preprocessed(w.lp,left,text,w.ls);
        for (int p=pending_right;p<=right_end;++p) {
            const int lp=p==b?0:w.pattern[p];
            if (w.lp[p-1]+lp>=p) {
                report(offset-w.lp[p-1],offset+p+lp-1,p);
                if (stop()) return;
            }
        }
    }
}
