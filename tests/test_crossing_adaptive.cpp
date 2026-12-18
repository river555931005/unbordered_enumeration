#include "../src/run_structure/crossing_adaptive.h"
#include "../src/string_utils/KMP_unbordered.h"
#include <gtest/gtest.h>
#include <random>

namespace {
namespace ca=crossing_adaptive;
void check_boundary(const std::string &text,int split) {
    const auto left=text.substr(0,split),right=text.substr(split);
    std::vector<std::tuple<int,int,int>> expected,actual;
    find_left_repetition(split,left,right,expected);
    find_right_repetition(split,left,right,expected);
    for (unsigned budget : {0u,1u,2u,4u,8u,16u,1024u}) {
        ca::witnesses(left,right,actual,budget);
        ASSERT_EQ(expected,actual) << "text=" << text << " split=" << split << " budget=" << budget;
    }
}
void check_word(const std::string &word,bool brute) {
    RotationScratch s,original;
    find_unbordered_rotations(word,RepetitionAlgorithm::LzNoLcpStackSharedCrossing,original);
    std::vector<bool> expected,actual; original.to_vector(expected);
    if (brute) for (int i=0;i<static_cast<int>(word.size());++i)
        ASSERT_EQ(expected[i],KMP_is_unbordered(word.substr(i)+word.substr(0,i))) << word << " rotation=" << i;
    ca::Profile reference;
    ca::find(word,ca::Method::SharedControl,s,&reference); s.to_vector(actual);
    ASSERT_EQ(expected,actual);
    for (unsigned budget : {0u,1u,8u}) {
        ca::find(std::string(word.size()+17,'a')+'b',ca::Method::Adaptive,s,nullptr,false,budget);
        ca::find(word,ca::Method::Adaptive,s,nullptr,false,budget); s.to_vector(actual);
        ASSERT_EQ(expected,actual) << "budget=" << budget;
        for (bool detail : {false,true}) {
            ca::Profile p; ca::find(word,ca::Method::Adaptive,s,&p,detail,budget); s.to_vector(actual);
            ASSERT_EQ(expected,actual);
            EXPECT_EQ(reference.counts[ca::CrossStored],p.counts[ca::CrossStored]);
            EXPECT_EQ(reference.counts[ca::PropStored],p.counts[ca::PropStored]);
            EXPECT_LE(p.counts[ca::CharacterComparisons],static_cast<std::uint64_t>(budget)*p.counts[ca::WindowCharacters]);
        }
    }
}
} // namespace

TEST(CrossingAdaptive, ExhaustiveOrderedWitnesses) {
    for (int n=2;n<=11;++n) for (int code=0;code<(1<<n);++code) {
        std::string word(n,'a');
        for (int i=0;i<n;++i) word[i]+=(code>>i)&1;
        for (int split=1;split<n;++split) check_boundary(word,split);
    }
}
TEST(CrossingAdaptive, RandomAndPeriodicOrderedWitnesses) {
    std::mt19937 rng(20261016);
    for (int n : {2,3,17,128,511,2048}) for (int sigma : {2,3,4,8,26,52}) {
        std::string word(n,'a');
        for (int sample=0;sample<8;++sample) {
            for (char &c:word) c=static_cast<char>('A'+rng()%sigma);
            check_boundary(word,1+rng()%(n-1));
        }
        for (int period : {1,2,3,7}) {
            for (int i=0;i<n;++i) word[i]=static_cast<char>('a'+i%period);
            check_boundary(word,1+rng()%(n-1));
            word[n/2]='z'; check_boundary(word,1+rng()%(n-1));
        }
    }
}
TEST(CrossingAdaptive, ExhaustiveIndependentKmp) {
    for (int n=1;n<=10;++n) for (int code=0;code<(1<<n);++code) {
        std::string word(n,'a');
        for (int i=0;i<n;++i) word[i]+=(code>>i)&1;
        check_word(word,true);
    }
}
TEST(CrossingAdaptive, LargeRandomAndAdversarial) {
    std::mt19937 rng(24791);
    for (int n : {17,129,1024,16384,262144}) {
        std::string word(n,'a'); check_word(word,n<=1024);
        word.back()='b'; check_word(word,n<=1024);
        for (int i=0;i<n;++i) word[i]="abac"[i%4];
        check_word(word,n<=1024);
    }
    for (int sigma : {2,3,8,52}) {
        std::string word(1<<20,'a');
        for (char &c:word) c=static_cast<char>('A'+rng()%sigma);
        check_word(word,false);
    }
}
TEST(CrossingAdaptive, ContractsAndFallback) {
    RotationScratch s; ca::Profile p;
    ca::find("",ca::Method::Adaptive,s,&p);
    EXPECT_EQ(s.word_length(),0); EXPECT_TRUE(s.indicator_.empty());
    EXPECT_THROW(ca::find("ab",ca::Method::Adaptive,s,nullptr,false,1025),std::length_error);
    std::vector<std::tuple<int,int,int>> out;
    EXPECT_THROW(ca::witnesses("","a",out),std::invalid_argument);
    ca::witnesses(std::string(1024,'a'),std::string(1024,'a'),out,8,&p);
    EXPECT_EQ(p.counts[ca::LeftFallbacks]+p.counts[ca::RightFallbacks],1u);
    EXPECT_LE(p.counts[ca::CharacterComparisons],8u*2048);
}
