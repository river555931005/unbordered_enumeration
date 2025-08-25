// Linear-time Suffix Array via SA-IS (O(n))
// - Works on general integer alphabets in [0..K] where 0 is the unique sentinel and smallest symbol.
// - For std::string input, we shift chars by +1 and append 0 sentinel automatically.
// - Also provides O(n) Kasai LCP construction.
//
// References for the idea: Nong, Zhang, Chan (2009) SA-IS.
// Implementation notes
//   * SA-IS core works on vector<int> s that ends with 0 and all s[i] > 0 for i<n-1.
//   * K is the maximum symbol value in s.
//   * Stable induced sorting using bucket heads/tails.
//   * Clear and defensive coding, suitable for competitive programming and research prototypes.
//
// Public API:
//   vector<int> suffix_array(const string& str);
//   vector<int> suffix_array(const vector<int>& a, int K); // a has values >=1; 0 reserved for sentinel
//   vector<int> lcp_kasai(const string& s, const vector<int>& sa);
//   vector<int> lcp_kasai(const vector<int>& s, const vector<int>& sa); // s with no sentinel (values >=1)
//
// Compile: g++ -O2 -std=c++17 suffix_array_sais.cpp -DTEST_SAIS -o sais
//
#include <bits/stdc++.h>
#include "sa_construction.h"
#include <divsufsort.h>
#include <string_view>

extern "C" {
    #include "libsais.h"   // 若 n 可能 > 2^31-1，改用 libsais64.h，型別也用 int64_t
}

using namespace std;

// struct SAISCore {
//     // Class types: L = 0, S = 1
//     static void classify_types(const vector<int>& s, vector<uint8_t>& t) {
//         int n = (int)s.size();
//         t.assign(n, 0);
//         t[n-1] = 1; // sentinel is S-type by convention
//         for (int i = n-2; i >= 0; --i) {
//             if (s[i] < s[i+1]) t[i] = 1; 
//             else if (s[i] > s[i+1]) t[i] = 0; 
//             else t[i] = t[i+1];
//         }
//     }

//     static bool is_LMS(int i, const vector<uint8_t>& t) {
//         return i>0 && t[i] == 1 && t[i-1] == 0; // S preceded by L
//     }

//     static void bucket_sizes(const vector<int>& s, int K, vector<int>& bsz) {
//         bsz.assign(K+1, 0);
//         for (int x : s) ++bsz[x];
//     }

//     static void bucket_heads(const vector<int>& bsz, vector<int>& head) {
//         int K = (int)bsz.size()-1; head.resize(K+1);
//         int sum = 0;
//         for (int c=0;c<=K;++c){ head[c]=sum; sum += bsz[c]; }
//     }

//     static void bucket_tails(const vector<int>& bsz, vector<int>& tail) {
//         int K = (int)bsz.size()-1; tail.resize(K+1);
//         int sum = 0;
//         for (int c=0;c<=K;++c){ sum += bsz[c]; tail[c]=sum-1; }
//     }

//     // Induced sorting helpers
//     static void induce_L(const vector<int>& s, const vector<uint8_t>& t, vector<int>& sa, const vector<int>& bsz) {
//         vector<int> head; bucket_heads(bsz, head);
//         int n = (int)s.size();
//         for (int i=0;i<n;++i){
//             int j = sa[i]-1;
//             if (j>=0 && t[j]==0) { sa[ head[s[j]]++ ] = j; }
//         }
//     }

//     static void induce_S(const vector<int>& s, const vector<uint8_t>& t, vector<int>& sa, const vector<int>& bsz) {
//         vector<int> tail; bucket_tails(bsz, tail);
//         int n = (int)s.size();
//         for (int i=n-1;i>=0;--i){
//             int j = sa[i]-1;
//             if (j>=0 && t[j]==1) { sa[ tail[s[j]]-- ] = j; }
//         }
//     }

//     static vector<int> SA_IS(const vector<int>& s, int K){
//         int n = (int)s.size();
//         vector<uint8_t> t; classify_types(s, t);
//         vector<int> bsz; bucket_sizes(s, K, bsz);

//         // Collect LMS positions
//         vector<int> lms_pos; lms_pos.reserve(n);
//         for (int i=1;i<n;++i) if (is_LMS(i,t)) lms_pos.push_back(i);

//         // Step 1: Place LMS in their buckets by tails, others = -1
//         vector<int> sa(n, -1);
//         {
//             vector<int> tail; bucket_tails(bsz, tail);
//             for (int i=(int)lms_pos.size()-1;i>=0;--i) {
//                 int p = lms_pos[i];
//                 sa[ tail[s[p]]-- ] = p;
//             }
//         }
//         // Induce L then S
//         induce_L(s,t,sa,bsz);
//         induce_S(s,t,sa,bsz);

//         // Step 2: Name LMS substrings
//         int nLMS = (int)lms_pos.size();
//         vector<int> lms_idx(n, -1);
//         int m = 0; // number of unique names
//         if (nLMS){
//             for (int i=0;i<nLMS;++i) lms_idx[lms_pos[i]] = i;

//             vector<int> lms_sorted; lms_sorted.reserve(nLMS);
//             for (int x: sa) if (x>=0 && is_LMS(x,t)) lms_sorted.push_back(x);

//             vector<int> name(nLMS, 0);
//             m = 0; name[ lms_idx[lms_sorted[0]] ] = 0; ++m;
//             auto equal_LMS = [&](int a, int b){
//                 if (a==b) return true;
//                 int i=a, j=b;
//                 while (true){
//                     bool aLMS = is_LMS(i,t), bLMS = is_LMS(j,t);
//                     if (s[i]!=s[j] || aLMS!=bLMS) return false;
//                     if (aLMS && bLMS && i!=a && j!=b) return true; // reached next LMS strictly after start
//                     ++i; ++j;
//                 }
//             };
//             int prev = lms_sorted[0];
//             for (int k=1;k<nLMS;++k){
//                 int cur = lms_sorted[k];
//                 if (!equal_LMS(prev, cur)) ++m;
//                 name[ lms_idx[cur] ] = m-1;
//                 prev = cur;
//             }

//             // Step 3: Recurse if names are not unique
//             vector<int> s1(nLMS);
//             for (int i=0;i<nLMS;++i) s1[i] = name[i];
//             vector<int> sa1;
//             if (m < nLMS) {
//                 sa1 = SA_IS(s1, m-1);
//             } else {
//                 sa1.resize(nLMS);
//                 iota(sa1.begin(), sa1.end(), 0);
//             }

//             // Step 4: Induce again using the order of LMS from sa1
//             // Reset SA
//             fill(sa.begin(), sa.end(), -1);
//             vector<int> tail; bucket_tails(bsz, tail);
//             for (int i=nLMS-1;i>=0;--i){
//                 int p = lms_pos[ sa1[i] ];
//                 sa[ tail[s[p]]-- ] = p;
//             }
//             induce_L(s,t,sa,bsz);
//             induce_S(s,t,sa,bsz);
//         } else {
//             // no LMS: only sentinel exists
//             sa[0] = n-1;
//         }
//         return sa;
//     }
// };

// // Public wrappers
// vector<int> build_sa_from_ints(vector<int> a, int K){
//     // a must have values >=1; append 0 sentinel
//     a.push_back(0);
//     return SAISCore::SA_IS(a, K);
// }

// vector<int> suffix_array(const string& str){
//     int K = 0, n = str.size();
//     vector<int> s(n);
//     for (int i = 0; i < n; i++){
//         s[i] = (unsigned char)str[i] + 1;
//         K = max(K, s[i]);
//     }
//     auto sa = build_sa_from_ints(s, K);
//     // SA-IS returns SA over s with the sentinel included; positions refer to indices in s including last 0.
//     // We remove the sentinel position (n) if present at SA[0]. For strings of length n, sentinel at index n.
//     // Many definitions keep it; here we drop it to return size n array with starting positions [0..n-1].
//     vector<int> ans; ans.reserve(n);
//     for (int p: sa) if (p!=n) ans.push_back(p);
//     return ans;
// }

// vector<int> suffix_array(const vector<int>& a, int K){
//     // a: values in [0..K?] but must be shifted to >=1. We'll shift here if needed.
//     int n = (int)a.size();
//     int minv = INT_MAX, maxv = INT_MIN;
//     for (int x: a){ minv=min(minv,x); maxv=max(maxv,x);}    
//     vector<int> b(n);
//     if (minv <= 0){
//         // shift by 1 - minv to ensure >=1
//         int shift = 1 - minv;
//         for (int i=0;i<n;++i) b[i] = a[i] + shift;
//         K = maxv + shift;
//     } else {
//         for (int i=0;i<n;++i) b[i] = a[i];
//         if (K <= 0) K = maxv; // best effort
//     }
//     auto sa = build_sa_from_ints(b, K);
//     vector<int> ans; ans.reserve(n);
//     for (int p: sa) if (p!=n) ans.push_back(p);
//     return ans;
// }

// // Kasai LCP (O(n))
// vector<int> lcp_kasai(const vector<int>& s, const vector<int>& sa){
//     int n = (int)sa.size();
//     vector<int> rank(n,0); for (int i=0;i<n;++i) rank[sa[i]] = i;
//     vector<int> lcp(n,0);
//     int h = 0;
//     for (int i=0;i<n;++i){
//         int r = rank[i];
//         if (r > 0){
//             int j = sa[r-1];
//             while (i+h<n && j+h<n && s[i+h]==s[j+h]) ++h;
//             lcp[r] = h;
//             if (h>0) --h;
//         }
//     }
//     return lcp; // lcp[0]=0
// }

// vector<int> lcp_kasai(const string& s, const vector<int>& sa){
//     vector<int> a(s.size());
//     for (size_t i=0;i<s.size();++i) a[i] = (unsigned char)s[i];
//     return lcp_kasai(a, sa);
// }

std::vector<int> build_lcp_kasai(const std::string &s, const std::vector<int> &sa) {
    int n = s.size();
    std::vector<int> rank(n, 0), lcp(n, 0);
    for (int i = 0; i < n; ++i) rank[sa[i]] = i;
    int h = 0;
    for (int i = 0; i < n; ++i) {
        if (rank[i] > 0) {
            int j = sa[rank[i] - 1];
            while (i + h < n && j + h < n && s[i + h] == s[j + h]) ++h;
            lcp[rank[i]] = h;
            if (h > 0) --h;
        }
    }
    return lcp;
}

void sa_lcp_construction(const std::string &text, std::vector<int> &sa, std::vector<int> &lcp){
    // int n = text.size();
    // sdsl::int_vector<8> ls(n+1), sa_tmp;
    // ls[n] = 0;
    // for (int i = 0; i < n; i++) { ls[i] = text[i]+1; }
    // sdsl::qsufsort::construct_sa(sa_tmp, ls);

    // sa.resize(n);
    // for (int i = 0; i < n; i++) { sa[i] = (int) sa_tmp[i+1]; }

    // lcp = build_lcp_kasai(text, sa);

    // ------------------------------------------------------------------
    // const char *T = text.c_str();
    // int n = strlen(T);
    // int *sa_tmp = (int *)malloc(n * sizeof(int));
    // divsufsort((unsigned char *)T, sa_tmp, n);

    // sa.resize(n);
    // for (int i = 0; i < n; i++) { sa[i] = (int) sa_tmp[i]; }

    // free(sa_tmp);
    // lcp = build_lcp_kasai(text, sa);

    // ------------------------------------------------------------------
    const int32_t n = static_cast<int32_t>(text.size());
    const uint8_t* T = reinterpret_cast<const uint8_t*>(text.data());
    std::vector<int32_t> SA(n, 0);
    libsais(T, SA.data(), n, /*fs=*/0, /*freq=*/nullptr);

    std::vector<int32_t> PLCP(n, 0);
    libsais_plcp(T, SA.data(), PLCP.data(), n);
    std::vector<int32_t> LCP(n, 0);
    libsais_lcp(PLCP.data(), SA.data(), LCP.data(), n);

    sa.resize(n);
    lcp.resize(n);
    for (int i = 0; i < n; i++) {
        sa[i] = SA[i];
        lcp[i] = LCP[i];
    }
}

template<class Ty>
void updateIndex(Ty &Index, const Ty&SA, int k) {
    int n = SA.size();
    Index.clear();
    for (int i = n-k; i < n; ++i)
        Index.emplace_back(i);
    for (auto x: SA)
        if(x >= k)
            Index.emplace_back(x-k);
}

template<class Ty>
int updateRank(Ty &NewRank, const Ty &Rank, const Ty &SA, int k) {
    int n= SA.size();
    int Idx= 0;
    NewRank[SA[0]] = 0;
    auto Compare = [&](int a, int b) {
        return Rank[a] != Rank[b] || a + k >= n || Rank[a+k] != Rank[b+k];
    };
    for (int i = 1; i < n; ++i)
        NewRank[SA[i]] = (Idx += Compare(SA[i-1], SA[i]));
    return Idx+ 1;// size of Bucket
}

template<class Ty, class BucketTy, class FuncTy>
void counting_sort(const Ty &Input, Ty &Output, BucketTy &Bucket, FuncTy getKey) {
    fill(Bucket.begin(), Bucket.end(), 0);
    for (auto x: Input)
        ++Bucket[getKey(x)];
    std::partial_sum(Bucket.begin(), Bucket.end(), Bucket.begin());
    for (auto Iter = Input.rbegin(); Iter != Input.rend(); ++Iter)
        Output[--Bucket[getKey(*Iter)]] = std::move(*Iter);
}

void sa_lcp_construction_small(const std::string &text, std::vector<int> &sa, std::vector<int> &lcp) {
    // int n = text.size();
    // sa.resize(n);
    // iota(sa.begin(), sa.end(), 0);

    // // SA, O(n^2 log n)
    // stable_sort(sa.begin(), sa.end(), [&](int i, int j) {
    //     if (i == j) return false;
    //     int x = i, y = j, N = n;
    //     while (x < N && y < N) {
    //         if (text[x] != text[y]) return text[x] < text[y];
    //         ++x; ++y;
    //     }

    //     return y < N;
    // });

    // // LCP
    // lcp.resize(n);
    // for (int k = 1; k < n; ++k) {
    //     int i = sa[k-1], j = sa[k], h = 0;
    //     while (i + h < n && j + h < n && text[i + h] == text[j + h]) ++h;
    //     lcp[k] = h;
    // }

    // ------------------------------------------------------------------
    // SA, O(n log n)
    int n = text.size(), BucketSize = 1 << (sizeof(char) * 8);
    std::vector<int> Rank(n), Index(n), Bucket(max(n+ 1, BucketSize));
    sa.resize(n);
    for (int i= 0; i < n; ++i)
    Rank[Index[i] = i] = text[i];
    counting_sort(Index, sa, Bucket, [&](int x) { return Rank[x]; });
    for (int k= 1; ; k*= 2) {
        updateIndex(Index, sa, k);
        counting_sort(Index, sa, Bucket, [&](int x) { return Rank[x]; });
        Rank.swap(Index);
        BucketSize = updateRank(Rank, Index, sa, k);
        if(BucketSize>= n) break;
        Bucket.resize(BucketSize);
    }
    lcp = build_lcp_kasai(text, sa);

    // ------------------------------------------------------------------
    // SA, O(n^2 log n)
    // const int n = static_cast<int>(text.size());
    // std::vector<std::pair<std::string_view, int>> suff;
    // suff.reserve(n);

    // for (int i = 0; i < n; ++i) {
    //     suff.emplace_back(std::string_view(text.data() + i, n - i), i);
    // }

    // std::sort(suff.begin(), suff.end(),
    //           [](const auto& a, const auto& b) { return a.first < b.first; });

    // sa.reserve(n);
    // for (const auto& p : suff) sa.push_back(p.second);

    // lcp = build_lcp_kasai(text, sa);
}