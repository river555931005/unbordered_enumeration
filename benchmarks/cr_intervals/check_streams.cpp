// Deliberately outside the timed runner: compare every emitted bitmap byte.
#define CR_HIERARCHY_CHECK_STREAMS
#include "benchmark.cpp"

int main() try {
    U words = 0, cuts = 0, streams = 0, snapshots = 0, snapshot_cuts = 0;
    for (int k = 8; k <= 18; ++k) {
        int n = 1 << k;
        for (int s : {2, 3, 4, 8, 16, 26}) {
            const auto cfg = plan(n, s, Parameters::Log);
            for (unsigned seed = 291031; seed < 291039; ++seed) {
                Engine ref(cfg);
                IntervalHierarchy h(cfg);
                int pos = 0, paired = std::max(256, n / 64), target = k >= 12 ? n : paired;
                const auto start = start_word(n, s, seed);
                cr::Scratch full;
                cr::detail::visit_lyndon_words(
                    n, alphabet.substr(0, s), start, [&](Word w, unsigned pre) {
                        int count = h.update(w, pre);
                        if (pos < paired) {
                            int old =
                                ref.update<Parameters::Log, Patch::EF, Output::Incremental>(w, pre);
                            require(count == old &&
                                        ref.scratch.indicator == h.state.scratch.indicator,
                                    "paired bitmap mismatch");
                            ++words;
                            cuts += n;
                        } else if (pos == paired || pos == target / 2 || pos == target - 1) {
                            cr::unbordered_rotations(w, full);
                            int cnt = 0;
                            for (auto v : full.indicator)
                                cnt += __builtin_popcountll(v);
                            require(cnt == count && full.indicator == h.state.scratch.indicator,
                                    "long batch snapshot mismatch");
                            ++snapshots;
                            snapshot_cuts += n;
                        }
                        return ++pos == target;
                    });
                require(pos == target, "short stream");
                ++streams;
            }
        }
        std::cout << "verified n=" << n << " streams=" << streams << " paired_words=" << words
                  << "\n"
                  << std::flush;
    }
    std::cout << "PASS paired_streams=" << streams << " paired_words=" << words
              << " paired_cuts=" << cuts << " long_snapshots=" << snapshots
              << " snapshot_cuts=" << snapshot_cuts << "\n";
    return 0;
} catch (const std::exception &e) {
    std::cerr << e.what() << "\n";
    return 1;
}
