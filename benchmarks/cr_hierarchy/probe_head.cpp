// Additional starts only diagnose the leading-run test, no time measurements.
#define CR_HIERARCHY_CHECK_STREAMS
#include "benchmark.cpp"
int main() {
    std::cout << "sigma,n,r,h,seeds,short_run,repeat_run,original_eight_fail\n";
    for (int s : {2, 3, 4, 8, 16, 26}) {
        for (int k = 12; k <= 18; ++k) {
            int n = 1 << k;
            auto cfg = plan(n, s, Parameters::Log);
            int r = (cfg.k + 3) / 4;
            int missing = 0, repeated = 0, orig = 0;
            for (int j = 0; j < 1032; ++j) {
                auto word = start_word(n, s, j < 8 ? 291031 + j : 517901 + j - 8);
                int lead = 0;
                while (lead < r && word[lead] == 'a')
                    ++lead;
                bool short_run = lead < r;
                bool repeat =
                    !short_run && word.find(std::string(r, 'a'), r) < std::size_t(cfg.h());
                if (j < 8)
                    orig += short_run || repeat;
                else {
                    missing += short_run;
                    repeated += repeat;
                }
            }
            std::cout << s << ',' << n << ',' << r << ',' << cfg.h() << ",1024," << missing << ','
                      << repeated << ',' << orig << '\n'
                      << std::flush;
        }
    }
}
