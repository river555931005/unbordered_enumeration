#include "../src/run_structure/crossing_factorial.h"
#include "../src/string_utils/KMP_unbordered.h"
#include <gtest/gtest.h>
#include <algorithm>
#include <random>

namespace {
namespace cf=crossing_factorial;
std::string cf_word(int n,int code,int sigma) {
    std::string word(n,'a');
    for (char &c:word) { c+=code%sigma; code/=sigma; }
    return word;
}
void cf_check(const std::string &word,bool brute) {
    RotationScratch original;
    find_unbordered_rotations(word,RepetitionAlgorithm::LzNoLcpStackSharedCrossing,original);
    std::vector<bool> expected; original.to_vector(expected);
    if (brute) for (std::size_t i=0;i<word.size();++i)
        ASSERT_EQ(expected[i],KMP_is_unbordered(word.substr(i)+word.substr(0,i))) << word;
    cf::Scratch s;
    for (unsigned mask=0;mask<8;++mask) {
        cf::find(std::string(word.size()+19,'b')+'a',mask,s);
        cf::find(word,mask,s);
        std::vector<bool> actual; s.rotations.to_vector(actual);
        ASSERT_EQ(expected,actual) << "mask=" << mask << " n=" << word.size();
        for (bool detailed:{false,true}) {
            cf::Profile p; cf::find(word,mask,s,&p,detailed);
            s.rotations.to_vector(actual);
            ASSERT_EQ(expected,actual) << "profile mask=" << mask;
            const auto table=p.ns[cf::LPright]+p.ns[cf::LPtext]+p.ns[cf::LSleft]+p.ns[cf::LStext];
            ASSERT_GE(p.ns[cf::Crossing],table+p.ns[cf::LeftLoop]+p.ns[cf::RightLoop]);
            ASSERT_GE(p.ns[cf::LeftLoop]+p.ns[cf::RightLoop],p.ns[cf::CrossReport]);
            ASSERT_GE(p.ns[cf::CrossReport],p.ns[cf::CrossStore]+p.ns[cf::CrossCoverage]);
            ASSERT_GE(p.ns[cf::Propagation],p.ns[cf::PropReport]);
            ASSERT_GE(p.ns[cf::PropReport],p.ns[cf::PropStore]+p.ns[cf::PropCoverage]);
        }
    }
}
} // namespace

TEST(CrossingFactorial, FilteredWitnessesAllCaps) {
    for (int a=1;a<=4;++a) for (int b=1;b<=4;++b)
        for (int code=0;code<(1<<(a+b));++code) {
            const auto text=cf_word(a+b,code,2), left=text.substr(0,a),right=text.substr(a);
            std::vector<std::tuple<int,int,int>> all;
            find_left_repetition(a,left,right,all); find_right_repetition(a,left,right,all);
            for (int cap=0;cap<=std::max(a,b);++cap) {
                std::vector<std::tuple<int,int,int>> expected;
                for (auto r:all) if (std::get<2>(r)<=cap) expected.push_back(r);
                for (unsigned mask=0;mask<4;++mask) {
                    std::vector<std::tuple<int,int,int>> actual;
                    cf::witnesses(left,right,cap,mask,actual);
                    ASSERT_EQ(expected,actual) << "split=" << a << " cap=" << cap << " mask=" << mask;
                }
            }
        }
}
TEST(CrossingFactorial, ExhaustiveIndependentKmp) {
    for (int sigma:{2,3}) {
        int count=1;
        for (int n=1;n<=(sigma==2?9:6);++n) {
            count*=sigma;
            for (int code=0;code<count;++code) cf_check(cf_word(n,code,sigma),true);
        }
    }
}
TEST(CrossingFactorial, RandomSigmaAndWarmScratch) {
    std::mt19937 rng(20261016);
    for (int sigma:{2,3,4,8,16,26,52}) for (int sample=0;sample<10;++sample) {
        std::string word(1+rng()%513,'a');
        for (char &c:word) { const int x=rng()%sigma; c=x<26?'a'+x:'A'+x-26; }
        cf_check(word,true);
    }
}
TEST(CrossingFactorial, PeriodicAndLargePrimitive) {
    for (int n:{2,3,17,129,1024,16384,262144}) {
        std::string word(n,'a'); cf_check(word,n<=1024);
        word.back()='b'; cf_check(word,n<=1024);
        for (int i=0;i<n;++i) word[i]="abac"[i%4];
        cf_check(word,n<=1024);
    }
    std::mt19937 rng(926151);
    for (int sigma:{2,8,52}) {
        std::string word(1<<20,'a');
        for (char &c:word) { const int x=rng()%sigma; c=x<26?'a'+x:'A'+x-26; }
        cf_check(word,false);
    }
}
TEST(CrossingFactorial, ContractsAndStoredWitnessInvariance) {
    cf::Scratch s;
    EXPECT_THROW(cf::find("abc",8,s),std::invalid_argument);
    for (unsigned mask=0;mask<8;++mask) {
        cf::find("",mask,s); EXPECT_EQ(s.rotations.word_length(),0);
        EXPECT_TRUE(s.rotations.indicator_.empty());
    }
    std::mt19937 rng(102451);
    for (int sigma:{2,3,8,26,52}) {
        std::string word(32768,'a');
        for (char &c:word) { int x=rng()%sigma; c=x<26?'a'+x:'A'+x-26; }
        cf::Profile base; cf::find(word,0,s,&base);
        for (unsigned mask=1;mask<8;++mask) {
            cf::Profile p; cf::find(word,mask,s,&p);
            EXPECT_EQ(base.counts[cf::CrossStored],p.counts[cf::CrossStored]);
            EXPECT_EQ(base.counts[cf::PropStored],p.counts[cf::PropStored]);
            EXPECT_EQ(base.counts[cf::Boundaries],p.counts[cf::Boundaries]);
            EXPECT_EQ(base.counts[cf::LeftCandidates],p.counts[cf::LeftCandidates]+p.counts[cf::LeftSkipped]);
            EXPECT_EQ(base.counts[cf::RightCandidates],p.counts[cf::RightCandidates]+p.counts[cf::RightSkipped]);
        }
    }
}
