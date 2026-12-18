#include "../src/run_structure/crossing_demand.h"
#include "../src/string_utils/KMP_unbordered.h"
#include <gtest/gtest.h>
#include <algorithm>
#include <random>

namespace {
namespace cd=crossing_demand;
namespace ca=crossing_adaptive;
void cd_check_boundary(const std::string &word,int split,bool all_caps) {
    const auto left=word.substr(0,split),right=word.substr(split);
    std::vector<std::tuple<int,int,int>> all,expected,actual;
    find_left_repetition(split,left,right,all); find_right_repetition(split,left,right,all);
    std::vector<int> caps=all_caps?std::vector<int>{}:std::vector<int>{0,1,2,static_cast<int>(word.size()/2),static_cast<int>(word.size())};
    if (all_caps) for (int i=0;i<=static_cast<int>(word.size());++i) caps.push_back(i);
    for (int cap:caps) {
        expected.clear(); for (auto r:all) if (std::get<2>(r)<=cap) expected.push_back(r);
        for (unsigned budget:{0u,1u,2u,8u,1024u}) {
            cd::witnesses(left,right,cap,actual,budget);
            ASSERT_EQ(expected,actual) << "split=" << split << " cap=" << cap << " budget=" << budget << " word=" << word;
        }
    }
}
void cd_check_word(const std::string &word,bool brute) {
    RotationScratch original,s; std::vector<bool> expected,actual;
    find_unbordered_rotations(word,RepetitionAlgorithm::LzNoLcpStackSharedCrossing,original); original.to_vector(expected);
    if (brute) for (int i=0;i<static_cast<int>(word.size());++i)
        ASSERT_EQ(expected[i],KMP_is_unbordered(word.substr(i)+word.substr(0,i)));
    cd::Profile reference; cd::find(word,0,s,&reference);
    for (unsigned mask=0;mask<4;++mask) for (unsigned budget:{0u,1u,8u}) {
        cd::find(std::string(word.size()+13,'a')+'b',mask,s,nullptr,false,budget);
        cd::find(word,mask,s,nullptr,false,budget); s.to_vector(actual); ASSERT_EQ(expected,actual);
        for (bool detail:{false,true}) {
            cd::Profile p; cd::find(word,mask,s,&p,detail,budget); s.to_vector(actual);
            ASSERT_EQ(expected,actual) << "mask=" << mask << " budget=" << budget;
            EXPECT_EQ(reference.counts[ca::CrossStored],p.counts[ca::CrossStored]);
            EXPECT_EQ(reference.counts[ca::PropStored],p.counts[ca::PropStored]);
            EXPECT_LE(p.counts[ca::CharacterComparisons],static_cast<std::uint64_t>(budget)*p.counts[ca::WindowCharacters]);
            EXPECT_GE(p.ns[ca::Crossing],p.ns[ca::LeftPass]+p.ns[ca::RightPass]+p.ns[ca::Fallback]);
        }
    }
}
}
TEST(CrossingDemand, ExhaustiveOrderedWitnessesAndCaps) {
    for (int n=2;n<=9;++n) for (int code=0;code<(1<<n);++code) {
        std::string word(n,'a'); for (int i=0;i<n;++i) word[i]+=(code>>i)&1;
        for (int split=1;split<n;++split) cd_check_boundary(word,split,true);
    }
    for (int code=0;code<729;++code) {
        std::string word(6,'a'); int x=code; for (char &c:word) { c+=x%3; x/=3; }
        for (int split=1;split<6;++split) cd_check_boundary(word,split,true);
    }
}
TEST(CrossingDemand, RandomPeriodicAndSpillingBoxes) {
    std::mt19937 rng(161024);
    for (int n:{17,128,511,2048}) for (int sigma:{2,3,4,8,16,26,52}) {
        std::string word(n,'a');
        for (int sample=0;sample<8;++sample) {
            for (char &c:word) c=static_cast<char>('A'+rng()%sigma);
            cd_check_boundary(word,1+rng()%(n-1),false);
        }
        for (int period:{1,2,3,7}) {
            for (int i=0;i<n;++i) word[i]=static_cast<char>('a'+i%period);
            for (int split:{1,2,n/4,n/2,n-2,n-1}) cd_check_boundary(word,split,false);
            word[n/2]='z'; cd_check_boundary(word,1+rng()%(n-1),false);
        }
    }
}
TEST(CrossingDemand, ExhaustiveIndependentKmp) {
    for (int n=1;n<=8;++n) for (int code=0;code<(1<<n);++code) {
        std::string word(n,'a'); for (int i=0;i<n;++i) word[i]+=(code>>i)&1;
        cd_check_word(word,true);
    }
}
TEST(CrossingDemand, LargeAdversarialAndRandomSigma) {
    std::mt19937 rng(161025);
    for (int n:{17,1024,16384,262144}) {
        std::string word(n,'a'); cd_check_word(word,n<=1024);
        word.back()='b'; cd_check_word(word,n<=1024);
        for (int i=0;i<n;++i) word[i]="abac"[i%4];
        cd_check_word(word,n<=1024);
    }
    for (int sigma:{2,3,8,52}) {
        std::string word(1<<20,'a'); for (char &c:word) c=static_cast<char>('A'+rng()%sigma);
        cd_check_word(word,false);
    }
}
TEST(CrossingDemand, Contracts) {
    RotationScratch s; std::vector<std::tuple<int,int,int>> out;
    EXPECT_THROW(cd::find("abc",4,s),std::invalid_argument);
    EXPECT_THROW(cd::find("abc",0,s,nullptr,false,1025),std::length_error);
    EXPECT_THROW(cd::witnesses("a","b",-1,out),std::invalid_argument);
    EXPECT_THROW(cd::witnesses("","b",1,out),std::invalid_argument);
    for (unsigned mask=0;mask<4;++mask) { cd::find("",mask,s); EXPECT_TRUE(s.indicator_.empty()); }
}
