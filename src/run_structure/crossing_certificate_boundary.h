// Included inside repetition.cpp's anonymous namespace.
// If x+y >= p and p >= 2*q-1, then x>=q or y>=q.
// Each q-byte equality is exact; memcpy permits unaligned, alias-safe reads.
template <unsigned Q> std::uint64_t cc_load(const char *s) {
    if constexpr (Q==2) { std::uint16_t v; std::memcpy(&v,s,Q); return v; }
    else if constexpr (Q==4) { std::uint32_t v; std::memcpy(&v,s,Q); return v; }
    else { std::uint64_t v; std::memcpy(&v,s,Q); return v; }
}
template <unsigned MaxBlock> struct CcCertificate {
    const char *left, *right, *text;
    int a,b;
    std::uint64_t prefix[3]{},suffix[3]{};
    CcCertificate(std::string_view l,std::string_view r,std::string_view t)
        : left(l.data()),right(r.data()),text(t.data()),a(l.size()),b(r.size()) {
        if (a>=2) suffix[0]=cc_load<2>(left+a-2);
        if (b>=2) prefix[0]=cc_load<2>(right);
        if (a>=4) suffix[1]=cc_load<4>(left+a-4);
        if (b>=4) prefix[1]=cc_load<4>(right);
        if constexpr (MaxBlock==8) {
            if (a>=8) suffix[2]=cc_load<8>(left+a-8);
            if (b>=8) prefix[2]=cc_load<8>(right);
        }
    }
    template <unsigned Q,bool IsLeft,bool Profile>
    bool check(int v,crossing_adaptive::Profile &profile) const {
        constexpr unsigned k=Q==2?0:Q==4?1:2;
        int lp_limit,ls_limit; const char *lp,*ls;
        if constexpr (IsLeft) {
            lp_limit=v<2?b:std::min(b,a-v); ls_limit=v;
            lp=text+v; ls=text+v;
        } else {
            lp_limit=b-v; ls_limit=a; lp=right+v; ls=text+a+v;
        }
        if (lp_limit>=static_cast<int>(Q)) {
            if constexpr (Profile) ++profile.counts[crossing_adaptive::CertificateLoads];
            if (cc_load<Q>(lp)==prefix[k]) return true;
        }
        if (ls_limit>=static_cast<int>(Q)) {
            if constexpr (Profile) ++profile.counts[crossing_adaptive::CertificateLoads];
            if (cc_load<Q>(ls-Q)==suffix[k]) return true;
        }
        return false;
    }
    template <bool IsLeft,bool Profile>
    bool possible(int v,crossing_adaptive::Profile &profile) const {
        const int p=IsLeft?a-v:v;
        if constexpr (Profile) ++profile.counts[crossing_adaptive::Candidates];
        bool keep=true;
        if constexpr (MaxBlock==8) {
            if (p>=15) keep=check<8,IsLeft,Profile>(v,profile);
            else if (p>=7) keep=check<4,IsLeft,Profile>(v,profile);
            else if (p>=3) keep=check<2,IsLeft,Profile>(v,profile);
        } else {
            if (p>=7) keep=check<4,IsLeft,Profile>(v,profile);
            else if (p>=3) keep=check<2,IsLeft,Profile>(v,profile);
        }
        if constexpr (Profile) profile.counts[keep?crossing_adaptive::ExactCandidates:
                                                  crossing_adaptive::RejectedCandidates]++;
        return keep;
    }
};

template <unsigned MaxBlock,bool Profile,bool Detailed,typename Reporter,typename Stop>
void cc_boundary(int offset,std::string_view left,std::string_view right,
                 std::string_view text,int cap,CrossingWorkspace &w,
                 Reporter &report,Stop &stop,ca::Profile &profile,unsigned factor) {
    const int a=static_cast<int>(left.size()),b=static_cast<int>(right.size());
    const int left_begin=a-std::min({a,(a+b)/2,cap});
    const int right_end=std::min({b,(a+b)/2,cap});
    if (!cap) return;
    CcCertificate<MaxBlock> certificate(left,right,text);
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
            if (!certificate.template possible<true,Profile>(i,profile)) continue;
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
            if (!certificate.template possible<false,Profile>(p,profile)) continue;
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
