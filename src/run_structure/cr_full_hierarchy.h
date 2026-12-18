#pragma once
#include "circular_runs.h"
#include <cstring>

// Input contract: successive equal-length Lyndon words in unsigned byte order,
// with a lower bound on their common prefix length. No alphabet-size tuning.
// See benchmarks/CR_SMALL_N_CERTIFICATES.md.
namespace cr_delta {
class FullHierarchy {
  public:
    enum class Step { navigate, certify, rebuild, patch };
    struct Silent { void operator()(Step, int, bool) const {} };

  private:
    int n, root = 0, count = 0;
    // The path is contiguous: root, root/2, ..., passed. Only the next
    // smaller level may be blocked. Zero means none.
    int passed = 0, blocked = 0;
    bool started = false;
    circular_runs::Scratch scratch;

    // For each distance, slide a d-pair window over all relevant centers.
    // bad[i] means positions i and i+d are both fixed and unequal.
    // Compute it on demand rather than clearing an n-element array.
    bool certify(const char *s, int b) const {
        const int fixed = n - b;
        const int limit = std::min(4*b - 1, (n-1)/2);
        for (int d=2*b; d<=limit; ++d) {
            const int start = n-b-d+1;
            const int width = std::min(n,b+2*d-1);
            auto bad = [&](int i) {
                int j=i+d;
                if (j>=n) j-=n;
                return int(i<fixed && j<fixed && s[i]!=s[j]);
            };
            int left=start-d;
            if (left<0) left+=n;
            int mismatch=0, c=start;
            for (int i=left; i!=c; ) {
                mismatch+=bad(i);
                if (++i==n) i=0;
            }
            for (int j=0; j<width; ++j) {
                // c=0 is Lyndon. Equal fixed neighbors permanently block c.
                if (!mismatch && c && !(c<fixed && s[c-1]==s[c])) return false;
                mismatch+=bad(c)-bad(left);
                if (++left==n) left=0;
                if (++c==n) c=0;
            }
        }
        return true;
    }

    bool square(const char *s,int c,int d) const {
        if (c<d)
            return !std::memcmp(s,s+d,c) && !std::memcmp(s+n-d+c,s+c,d-c);
        if (c+d>n)
            return !std::memcmp(s+c-d,s+c,n-c) && !std::memcmp(s+n-d,s,d+c-n);
        return !std::memcmp(s+c-d,s+c,d);
    }

    void put(int c, bool good) {
        auto &v=scratch.indicator[c>>6];
        const auto mask=std::uint64_t(1)<<(c&63);
        count+=int(good)-int(bool(v&mask));
        v=good ? v|mask : v&~mask;
    }

    void repair(const char *s,int b) {
        if (b==1) {
            put(n-1,s[n-2]!=s[n-1]);
            return;
        }
        const int width=std::min(n,5*b-3);
        int c=n-3*b+2;
        for (int j=0;j<width;++j) {
            if (c) {
                bool good=s[c-1]!=s[c];
                for (int d=2;good && d<2*b;++d) good=!square(s,c,d);
                put(c,good);
            }
            if (++c==n) c=0;
        }
    }

  public:
    explicit FullHierarchy(int length):n(length) {
        if (n<1 || n>std::numeric_limits<int>::max()/8)
            throw std::invalid_argument("full hierarchy length");
        if (n>=4) {
            root=1;
            while (root<=n/8) root*=2;
        }
    }

    const std::vector<std::uint64_t>& bits() const {return scratch.indicator;}

    template<class Trace=Silent>
    int update(std::string_view w, unsigned same, Trace &&trace=Trace{}) {
        if (w.size()!=static_cast<std::size_t>(n) || same>unsigned(n))
            throw std::invalid_argument("invalid hierarchy input");
        const int changed=n-int(same);
        if (started && root && changed<=root) {
            if (blocked<changed) blocked=0;
            while (passed && passed<changed)
                passed=passed==root ? 0 : 2*passed;
            trace(Step::navigate,0,false);
            // Lazy: enter a group only on its first INTERNAL transition.
            // A new prefix may not certify the transition into itself.
            if (!blocked) {
                for (int b=passed ? passed/2 : root; b && b>=changed; b/=2) {
                    const bool ok=certify(w.data(),b);
                    trace(Step::certify,b,ok);
                    if (!ok) {blocked=b;break;}
                    passed=b;
                }
            }
            if (passed) {
                repair(w.data(),passed);
                trace(Step::patch,passed,blocked!=0);
                return count;
            }
        } else {
            passed=blocked=0;
            started=true;
            trace(Step::navigate,0,false);
        }
        circular_runs::detail::compute_rotations(w,scratch,nullptr,nullptr,true);
        count=0;
        for (auto v:scratch.indicator) count+=__builtin_popcountll(v);
        trace(Step::rebuild,0,blocked!=0);
        return count;
    }
};
} // namespace cr_delta

