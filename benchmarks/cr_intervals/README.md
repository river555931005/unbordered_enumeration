# Exact head intervals for hierarchical CR local

This experimental target compares four incremental implementations on identical Duval streams. Production enumeration is unchanged. See the [interval proof](../cr_delta/head_crossing_intervals.md), [tail hierarchy](../cr_delta/hierarchical_patch.md), and [measured report](../results/cr_head_intervals_2026-12-17/report.md).

## API

Use one cr_delta::IntervalHierarchy with plan(n, sigma, Parameters::Log). Call update(w, unchanged) on successive length-n Lyndon words with positive byte symbols, passing the unchanged prefix from Duval. Read the returned count and state.scratch.indicator before the next update. As with the previous engine, underestimating the prefix is conservative. Never overestimate it. No notice or copy per represented rotation is made.

The new policy shares tail descent, certificate caching, root fallback and the outer CR implementation with Hierarchy. It builds the fixed head information once per certified outer prefix. It uses the prefix Z array, excludes already covered centers, filters by fixed suffix positions, and enforces the Lyndon requirement that each nonempty proper suffix exceeds the equal-length prefix. These tests never inspect a variable symbol when constructing the list. On a nonempty list it computes reverse Z on the two ends separated by zero, using the maximum retained d as a sufficient span. It marks inclusive intervals in a difference array and overwrites the candidate bits and live count. A root fallback already handles both sides. Unsupported dimensions get the safe original handling.

## Run

Linux with Python 3.10+, GCC or Clang with GNU extensions and C++17. Start at the repository root. Use new output paths. The runner pins one logical CPU, builds the binary and runs --test before collecting any timings. The local stream checker and independent probe can be run separately. The analysis uses pandas and NumPy, and the plots require Matplotlib and a Traditional Chinese font.

~~~sh
g++ -Isrc -O3 -DNDEBUG -std=c++17 benchmarks/cr_intervals/benchmark.cpp -o intervals
./intervals --test
g++ -Isrc -O3 -DNDEBUG -std=c++17 benchmarks/cr_intervals/check_streams.cpp -o verify
./verify
g++ -Isrc -O3 -DNDEBUG -std=c++17 benchmarks/cr_intervals/probe_head.cpp -o probe
python3 -B benchmarks/cr_intervals/run.py /tmp/intervals-results
./probe > /tmp/intervals-results/head_probe.csv
./probe --active
python3 -B benchmarks/cr_intervals/active.py /tmp/intervals-results/active
python3 -B benchmarks/cr_intervals/analyze.py /tmp/intervals-results
python3 -B benchmarks/cr_intervals/plot.py /tmp/intervals-results
~~~

The probe's --active output reproduces active_inputs.csv. The active runner intentionally measures only those inputs. It is optional and independent of the primary runner. Use --smoke on run.py for a small pipeline check. Analysis assumes the full data set. Example for one profiled sequence, in order of policy, n, alphabet size, seed, representatives, profile flag:

~~~sh
./intervals 9 8192 26 518167 8192 1
~~~

## Measurement design

- Policy 5 uses logarithmic brute force. Policy 7 uses logarithmic EF. Policy 8 uses the original hierarchical guard. Policy 9 uses exact head intervals. Paired runs use all four methods at n = 2^8 to 2^18 and K = max(256,n/64), five timed launches per seed. Long runs use policies 8 and 9 at n = 2^12 to 2^18 and K = n, three timed launches. Each cell has seeds 291031 through 291038. The alphabet sizes are 2, 3, 4, 8, 16, 26. Method order rotates, case order is shuffled in each pass.
- Repeat 0 is an extra instrumented pass. Time buckets include generation and loop overhead, first full CR, later full CR, ordinary repair (plain), group head preprocessing, navigating the hierarchy, new certificates, head-triggered EF, root-triggered EF, parent and leaf patches, as well as the new interval update. Counter and clock overhead can noticeably raise profile times. Phases are separate from uninstrumented measurements. Values ending in _ns are totals, bare timing names in phases.csv are ns per implicit output. The nonzero field counts interval updates with a nonzero net change in the head count, not all changed bits.
- Total timing begins after the random start is prepared and includes initialization and the first full computation. Warm timing starts after the first output and uses the matching reduced output count. For each metric sum the individual seed median durations and divide by the sum of the corresponding observed counts. No repeated expansion, serialization, whole-mask checksums or per-rotation callbacks. The analysis resamples eight seed indices 10,000 times for descriptive 95% percentile intervals. The log-log slope uses the final five lengths. Diagnostics retain all measured points, including local maxima.
- The separate probe screens 1,024 additional starts per long cell (517901 through 518924) and verifies 256 consecutive masks against EF for each active start. This screening measures the head condition independently of other reasons for fallback. It is not an estimate of the duration of a complete enumeration.
- The stream checker compares all paired interval masks with EF, plus full CR at three further positions on each long stream. Small-word tests also compare against the definition of every possible nonempty proper border. No random-start timing can establish an asymptotic bound.
