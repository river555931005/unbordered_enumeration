// Additional starts only diagnose the leading-run test, no time measurements.
#define CR_HIERARCHY_CHECK_STREAMS
#include "benchmark.cpp"
int main(int argc, char **argv) {
    if (argc == 2 && Word(argv[1]) == "--active") {
        std::cout << "sigma,n,seed,candidates\n";
        for (int s : {2, 3, 4, 8, 16, 26}) {
            auto cfg = plan(8192, s, Parameters::Log);
            HeadIntervals head;
            for (int seed = 517901; seed < 518925; ++seed) {
                auto word = start_word(8192, s, seed);
                head.prepare(word, cfg);
                if (head.size())
                    std::cout << s << ",8192," << seed << ',' << head.size() << '\n';
            }
        }
        return 0;
    }
    std::cout << "sigma,n,r,h,seeds,short_run,repeat_run,original_eight_fail,extra_active,original_"
                 "eight_active,total_candidates,verified_words,interval_updates,nonzero_delta\n";
    for (int s : {2, 3, 4, 8, 16, 26}) {
        for (int k = 12; k <= 18; ++k) {
            int n = 1 << k;
            auto cfg = plan(n, s, Parameters::Log);
            int r = (cfg.k + 3) / 4;
            int missing = 0, repeated = 0, orig = 0, active = 0, orig_active = 0, cuts = 0;
            HeadIntervals head;
            Audit audit;
            U verified = 0;
            for (int j = 0; j < 1032; ++j) {
                auto word = start_word(n, s, j < 8 ? 291031 + j : 517901 + j - 8);
                int lead = 0;
                while (lead < r && word[lead] == 'a')
                    ++lead;
                bool short_run = lead < r;
                bool repeat =
                    !short_run && word.find(std::string(r, 'a'), r) < std::size_t(cfg.h());
                head.prepare(word, cfg);
                require(short_run || repeat || !head.size(), "old safe -> no active cuts");
                if (j < 8) {
                    orig += short_run || repeat;
                    orig_active += head.size() != 0;
                } else {
                    if (head.size()) {
                        Engine ref(cfg);
                        IntervalHierarchy hi(cfg);
                        int seen = 0;
                        cr::detail::visit_lyndon_words(
                            n, alphabet.substr(0, s), word, [&](Word w, unsigned same) {
                                const int count = hi.update(w, same, audit);
                                const int expected =
                                    ref.update<Parameters::Log, Patch::EF, Output::Incremental>(
                                        w, same);
                                require(count == expected &&
                                            ref.scratch.indicator == hi.state.scratch.indicator,
                                        "active interval verification");
                                ++verified;
                                return ++seen == 256;
                            });
                        require(seen == 256, "short probe");
                    }
                    active += head.size() != 0;
                    cuts += head.size();
                    missing += short_run;
                    repeated += repeat;
                }
            }
            std::cout << s << ',' << n << ',' << r << ',' << cfg.h() << ",1024," << missing << ','
                      << repeated << ',' << orig << ',' << active << ',' << orig_active << ','
                      << cuts << ',' << verified << ',' << audit.intervals << ',' << audit.nonzero
                      << '\n'
                      << std::flush;
        }
    }
}
