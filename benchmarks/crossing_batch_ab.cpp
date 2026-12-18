// Development-only interleaved A/B: same process, same input, methods run
// round-robin; prints median crossing / backend time per method.  Not used for
// the formal sweep (which runs one method per process).
#include "bench_common.h"
#include "run_structure/crossing_batch.h"
#include <iostream>
#include <map>
namespace cb = crossing_batch;
int main(int argc, char **argv) {
    if (argc < 7) { std::cerr << "n sigma family seed rounds method...\n"; return 2; }
    const int n = std::stoi(argv[1]), sigma = std::stoi(argv[2]), rounds = std::stoi(argv[5]);
    bench::Family family; bench::parse_family(argv[3], family);
    bench::pin_to_core(2);
    auto w = bench::make_workload(family, sigma, n, static_cast<unsigned>(std::stoul(argv[4])));
    std::vector<std::string> methods(argv + 6, argv + argc);
    std::map<std::string, std::vector<double>> cross, backend, prop;
    RotationScratch s;
    for (int k = 0; k < rounds + 1; ++k)
        for (std::size_t j = 0; j < methods.size(); ++j) {
            const auto &m = methods[(j + k) % methods.size()];
            cb::Config c; cb::parse_method(m, c);
            cb::Profile p;
            auto t0 = bench::Clock::now();
            cb::find(w.word, c, s, &p, cb::Timers);
            double total = std::chrono::duration<double, std::milli>(bench::Clock::now() - t0).count();
            if (!k) continue;
            cross[m].push_back(p.ns[cb::Crossing] / 1e6);
            prop[m].push_back((p.ns[cb::Propagation] + p.ns[cb::Paint]) / 1e6);
            backend[m].push_back(total);
        }
    auto med = [](std::vector<double> v) { std::sort(v.begin(), v.end()); return v[v.size() / 2]; };
    auto lo = [](const std::vector<double> &v) { return *std::min_element(v.begin(), v.end()); };
    for (const auto &m : methods)
        std::cout << m << " cross med " << med(cross[m]) << " min " << lo(cross[m]) << " | prop+paint med "
                  << med(prop[m]) << " min " << lo(prop[m]) << " | backend med " << med(backend[m])
                  << " min " << lo(backend[m]) << '\n';
}
