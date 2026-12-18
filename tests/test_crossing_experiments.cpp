#include "../src/run_structure/crossing_experimental.h"
#include "../src/string_utils/KMP_unbordered.h"
#include <gtest/gtest.h>
#include <random>
#include <stdexcept>

namespace {
using Alg = RepetitionAlgorithm;
const std::vector<Alg> experimental = {Alg::LzStackSharedLogical, Alg::LzStackSharedReuse, Alg::LzStackSharedFused,
    Alg::LzStackSharedReuseFused, Alg::EllertFischerRuns};

std::string encoded_word(int n, int code, int sigma) {
    std::string word(n, 'a');
    for (char &c : word) {
        c += code % sigma;
        code /= sigma;
    }
    return word;
}

void check_indicators(const std::string &word, bool brute) {
    RotationScratch baseline;
    find_unbordered_rotations(word, Alg::LzNoLcpStackSharedCrossing, baseline);
    std::vector<bool> expected;
    baseline.to_vector(expected);
    if (brute) {
        for (std::size_t i = 0; i < word.size(); ++i)
            ASSERT_EQ(expected[i], KMP_is_unbordered(word.substr(i) + word.substr(0,i)))
                << "baseline differs from KMP: " << word << " rotation=" << i;
    }
    for (Alg alg : experimental) {
        RotationScratch scratch;
        // Warm large buffers with a different word before checking this input.
        find_unbordered_rotations(std::string(word.size()+17,'b') + 'a', alg, scratch);
        find_unbordered_rotations(word, alg, scratch);
        std::vector<bool> actual;
        scratch.to_vector(actual);
        ASSERT_EQ(expected, actual) << "algorithm=" << static_cast<int>(alg) << " word=" << word;
        MasterPhaseProfile phase;
        find_unbordered_rotations_profiled_master(word, scratch, phase, alg);
        scratch.to_vector(actual);
        ASSERT_EQ(expected, actual) << "profiled algorithm=" << static_cast<int>(alg);
        find_unbordered_rotation_indicators(word+word+'$',static_cast<int>(word.size()),alg,actual);
        ASSERT_EQ(expected, actual) << "vector indicator API algorithm=" << static_cast<int>(alg);
    }
}
} // namespace

TEST(CrossingExperiments, ExactWitnessSequenceAndEarlyStop) {
    CrossingWorkspace reused;
    for (int a = 1; a <= 5; ++a) {
        for (int b = 1; b <= 5; ++b) {
            for (int code = 0; code < (1 << (a+b)); ++code) {
                const auto text = encoded_word(a+b,code,2);
                const auto left = text.substr(0,a), right = text.substr(a);
                std::vector<std::tuple<int,int,int>> expected;
                find_left_repetition(a,left,right,expected);
                find_right_repetition(a,left,right,expected);
                for (bool reuse : {false,true}) {
                    for (bool fused : {false,true}) {
                        CrossingWorkspace local;
                        auto &w = reuse ? reused : local;
                        std::vector<std::tuple<int,int,int>> actual;
                        auto report = [&](int s,int t,int p) { actual.emplace_back(s,t,p); };
                        auto stop = [] { return false; };
                        crossing_experimental::both(a,left,right,text,w,report,stop,reuse,fused);
                        ASSERT_EQ(expected,actual) << text << " split=" << a;
                        actual.clear();
                        auto stop_one = [&] { return !actual.empty(); };
                        crossing_experimental::both(a,left,right,text,w,report,stop_one,reuse,fused);
                        if (expected.empty()) ASSERT_TRUE(actual.empty());
                        else ASSERT_EQ(actual, (std::vector<std::tuple<int,int,int>>{expected.front()}));
                    }
                }
            }
        }
    }
}

TEST(CrossingExperiments, ExhaustiveIndicatorsAgainstKmp) {
    for (int sigma : {2,3}) {
        int count = 1;
        for (int n = 1; n <= (sigma == 2 ? 10 : 7); ++n) {
            count *= sigma;
            for (int code = 0; code < count; ++code)
                check_indicators(encoded_word(n,code,sigma), true);
        }
    }
}

TEST(CrossingExperiments, UnequalLargeWindowsPreserveWitnesses) {
    std::mt19937 random(640015);
    CrossingWorkspace reused;
    for (int sample = 0; sample < 150; ++sample) {
        const int a = 1 + random()%4096, b = 1 + random()%4096;
        const int period = 1 + random()%31;
        std::string pattern(period,'a'), text(a+b,'a');
        for (char &c : pattern) c += random()%4;
        for (int i=0; i<a+b; ++i) text[i] = sample%2 ? pattern[i%period] : 'a'+random()%4;
        const auto left=text.substr(0,a), right=text.substr(a);
        std::vector<std::tuple<int,int,int>> expected;
        find_left_repetition(a,left,right,expected);
        find_right_repetition(a,left,right,expected);
        for (bool reuse : {false,true}) {
            for (bool fused : {false,true}) {
                CrossingWorkspace local;
                auto &w = reuse ? reused : local;
                std::vector<std::tuple<int,int,int>> actual;
                auto report=[&](int s,int t,int p) { actual.emplace_back(s,t,p); };
                auto stop=[] { return false; };
                crossing_experimental::both(a,left,right,text,w,report,stop,reuse,fused);
                ASSERT_EQ(expected,actual) << "sample=" << sample << " split=" << a;
            }
        }
    }
}

TEST(CrossingExperiments, RandomAndHighlyPeriodic) {
    std::mt19937 random(20261015);
    for (int sigma : {2,3,4,26}) {
        for (int sample = 0; sample < 30; ++sample) {
            std::string word(1 + random()%300,'a');
            for (char &c : word) c += random()%sigma;
            check_indicators(word,true);
        }
    }
    for (int n : {2,3,16,127,1024,16384,262144}) {
        std::string unary(n,'a');
        check_indicators(unary,n <= 1024);
        unary.back() = 'b';
        check_indicators(unary,n <= 1024);
        std::string periodic(n,'a');
        for (int i = 0; i < n; ++i) periodic[i] = "abac"[i%4];
        check_indicators(periodic,n <= 1024);
    }
}

TEST(CrossingExperiments, EfSentinelContractAndUnsignedSymbols) {
    RotationScratch scratch;
    EXPECT_THROW(find_unbordered_rotations(std::string("a\0b",3),Alg::EllertFischerRuns,scratch),
                 std::invalid_argument);
    find_unbordered_rotations("",Alg::EllertFischerRuns,scratch);
    EXPECT_EQ(scratch.word_length(),0);
    const unsigned char letters[] = {1,17,128,255};
    std::mt19937 random(151015);
    for (int n=1; n<=64; ++n) {
        std::string word(n,'a');
        for (char &c:word) c=static_cast<char>(letters[random()%4]);
        find_unbordered_rotations(word,Alg::EllertFischerRuns,scratch);
        for (int i=0; i<n; ++i)
            ASSERT_EQ(scratch.is_unbordered(i),KMP_is_unbordered(word.substr(i)+word.substr(0,i)));
    }
}
