#include "../src/run_structure/crossing_certificate.h"
#include "../src/run_structure/crossing_demand.h"
#include "../src/string_utils/KMP_unbordered.h"
#include <gtest/gtest.h>
#include <random>

namespace {
namespace cc=crossing_certificate;
namespace ca=crossing_adaptive;
void boundary(const std::string &s,int split,bool all_caps) {
    const auto left=s.substr(0,split),right=s.substr(split);
    std::vector<std::tuple<int,int,int>> full,expected,actual;
    find_left_repetition(split,left,right,full); find_right_repetition(split,left,right,full);
    std::vector<int> caps{0,1,2,3,7,15,static_cast<int>(s.size()/2),static_cast<int>(s.size())};
    if (all_caps) { caps.clear(); for (int p=0;p<=static_cast<int>(s.size());++p) caps.push_back(p); }
    for (int cap:caps) {
        expected.clear(); for (auto r:full) if (std::get<2>(r)<=cap) expected.push_back(r);
        for (unsigned block:{4u,8u}) for (unsigned budget:{0u,1u,8u,1024u}) {
            ca::Profile profile;
            cc::witnesses(left,right,cap,actual,budget,block,&profile);
            ASSERT_EQ(expected,actual) << "split=" << split << " cap=" << cap << " block=" << block;
            EXPECT_LE(profile.counts[ca::CharacterComparisons],budget*s.size());
            EXPECT_LE(profile.counts[ca::CertificateLoads],2*profile.counts[ca::Candidates]);
            EXPECT_EQ(profile.counts[ca::Candidates],profile.counts[ca::RejectedCandidates]+profile.counts[ca::ExactCandidates]);
            for (std::size_t limit:{0u,1u,3u}) {
                cc::witnesses(left,right,cap,actual,budget,block,nullptr,limit);
                auto prefix=expected; prefix.resize(std::min(prefix.size(),limit));
                ASSERT_EQ(prefix,actual);
            }
        }
    }
}
void word(const std::string &s,bool brute) {
    RotationScratch reference,actual; std::vector<bool> e,a;
    crossing_demand::Profile p;
    crossing_demand::find(s,3,reference,&p); reference.to_vector(e);
    if (brute) for (int i=0;i<static_cast<int>(s.size());++i)
        ASSERT_EQ(e[i],KMP_is_unbordered(s.substr(i)+s.substr(0,i)));
    for (unsigned block:{4u,8u}) for (unsigned budget:{0u,1u,8u}) {
        cc::find(std::string(s.size()+19,'a')+'b',actual,nullptr,false,budget,block);
        cc::find(s,actual,nullptr,false,budget,block); actual.to_vector(a); ASSERT_EQ(e,a);
        for (bool detailed:{false,true}) {
            ca::Profile q;
            cc::find(s,actual,&q,detailed,budget,block); actual.to_vector(a);
            ASSERT_EQ(e,a); EXPECT_EQ(p.counts[ca::CrossStored],q.counts[ca::CrossStored]);
            EXPECT_EQ(p.counts[ca::PropStored],q.counts[ca::PropStored]);
            EXPECT_LE(q.counts[ca::CharacterComparisons],budget*q.counts[ca::WindowCharacters]);
            EXPECT_GE(q.ns[ca::Crossing],q.ns[ca::LeftPass]+q.ns[ca::RightPass]+q.ns[ca::Fallback]);
        }
    }
}
}
TEST(CrossingCertificate, ExhaustiveWitnessesCapsAndEarlyStop) {
    for (int n=2;n<=9;++n) for (int code=0;code<(1<<n);++code) {
        std::string s(n,'a'); for (int i=0;i<n;++i) s[i]+=(code>>i)&1;
        for (int split=1;split<n;++split) boundary(s,split,true);
    }
    for (int code=0;code<729;++code) {
        std::string s(6,'a'); int x=code; for (char &c:s) { c+=x%3; x/=3; }
        for (int split=1;split<6;++split) boundary(s,split,true);
    }
}
TEST(CrossingCertificate, BlockEdgesSpillingBoxesAndPeriodic) {
    std::mt19937 rng(171024);
    for (int n:{15,16,17,31,32,33,128,511,2048}) {
        for (int sigma:{2,3,4,8,16,26,52,256}) for (int sample=0;sample<6;++sample) {
            std::string s(n,'a'); for (char &c:s) c=static_cast<char>(rng()%sigma);
            boundary(s,1+rng()%(n-1),false);
        }
        for (int period:{1,2,3,7,15}) {
            std::string s(n,'a'); for (int i=0;i<n;++i) s[i]=static_cast<char>('a'+i%period);
            for (int split:{1,2,n/4,n/2,n-2,n-1}) boundary(s,split,false);
            s[n/2]='z'; boundary(s,n/2,false);
        }
    }
}
TEST(CrossingCertificate, IndependentKmpAndBufferReuse) {
    for (int n=1;n<=9;++n) for (int code=0;code<(1<<n);++code) {
        std::string s(n,'a'); for (int i=0;i<n;++i) s[i]+=(code>>i)&1; word(s,true);
    }
}
TEST(CrossingCertificate, LargeRandomAndAdversarial) {
    std::mt19937 rng(171025);
    for (int n:{1024,16384,262144}) {
        std::string s(n,'a'); word(s,n<=1024); s.back()='b'; word(s,n<=1024);
        for (int i=0;i<n;++i) s[i]="abac"[i%4]; word(s,n<=1024);
    }
    for (int sigma:{2,3,4,8,16,26,52}) {
        std::string s(1<<18,'a'); for (char &c:s) c=static_cast<char>('A'+rng()%sigma);
        word(s,false);
    }
}
TEST(CrossingCertificate, Contracts) {
    RotationScratch s; std::vector<std::tuple<int,int,int>> out;
    EXPECT_THROW(cc::find("abc",s,nullptr,false,1025),std::length_error);
    EXPECT_THROW(cc::find("abc",s,nullptr,false,8,3),std::invalid_argument);
    EXPECT_THROW(cc::witnesses("a","b",-1,out),std::invalid_argument);
    EXPECT_THROW(cc::witnesses("","b",1,out),std::invalid_argument);
    for (unsigned b:{4u,8u}) { cc::find("",s,nullptr,false,8,b); EXPECT_TRUE(s.indicator_.empty()); }
}
