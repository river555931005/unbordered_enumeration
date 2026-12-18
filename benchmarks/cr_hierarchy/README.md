# Hierarchical CR local

This isolated research target uses the existing Duval traversal, logarithmic plan, outer certificate, and in-place incremental bitmap from [CR delta](../cr_delta/README.md). It leaves the ordinary enumerator unchanged. See the [counting argument](../cr_delta/hierarchical_patch.md) and [measurement report](../results/cr_hierarchy_2026-12-17/report.md).

## Use

Construct one cr_delta::Hierarchy with the logarithmic Plan, alphabet size and least symbol. Supply successive positive-byte Lyndon words and the unchanged prefix length reported by the generator. The first update must rebuild. Later lengths can conservatively underestimate the true common prefix. The returned count and state.scratch.indicator are valid until the next update. No per-rotation event or bitmap copy is performed.

The hierarchy requires h >= 2t in addition to the existing outer bounds. Unsafe configurations and failed head checks use the original EF patch on a certified outer group. Nonunique outer anchors force full CR. Child certificates ignore wildcard positions and are cached for the lifetime of their group, including failures. Transitions use the deepest certified common ancestor before entering new children. A failed root uses EF. A failed child allows its certified parent to handle the update.

## Reproduce

Run from the repository root on Linux with GCC or Clang, C++17, 128-bit integers, and GNU inline assembly. Use a new directory for the runner. It pins one logical CPU and refuses to begin measurements unless the built-in tests pass.

~~~sh
g++ -O3 -std=c++17 -DNDEBUG -Wall -Wextra -Isrc benchmarks/cr_hierarchy/benchmark.cpp -o hier
./hier --test
g++ -O3 -std=c++17 -DNDEBUG -Wall -Wextra -Isrc benchmarks/cr_hierarchy/check_streams.cpp -o verify
./verify
python3 -B benchmarks/cr_hierarchy/run.py /tmp/hier-results
g++ -O3 -std=c++17 -DNDEBUG -Isrc benchmarks/cr_hierarchy/probe_head.cpp -o probe
./probe > /tmp/hier-results/head_probe.csv
python3 -B benchmarks/cr_hierarchy/analyze.py /tmp/hier-results
python3 -B benchmarks/cr_hierarchy/plot.py /tmp/hier-results
~~~

Analysis uses Python 3.10+, NumPy and pandas. Charts require Matplotlib and a supported Traditional Chinese font. Use --smoke with run.py for a small pipeline check. The analysis script requires a full experiment. The independent stream check compiles with CR_HIERARCHY_CHECK_STREAMS to reuse the sampler. The archived measured sources predate the conditional around main. The default preprocessed benchmark is identical.

## Records

- Policy IDs 5 and 7 are the previous brute and EF incremental methods. ID 8 is the hierarchical method. They share the plan and denominator. A sample command is ./hier 8 16384 3 291031 256 0. The last argument selects stage instrumentation.
- Paired runs use max(256,n/64) representatives per seed, five independent launches per method, over lengths 2^8 to 2^18. Long runs use n representatives, three launches of ID 8 only, over 2^12 to 2^18. Both include eight seeds and alphabet sizes 2,3,4,8,16,26.
- Repeat 0 instruments stages once per seed. Repeats 1 onward provide elapsed_ns and warm_ns. The latter starts immediately after the first callback has consumed its result. Its matching denominator is outputs minus first_count. It still includes subsequent rebuilds and all later generation and updates. Input preparation and random-start canonicalization precede timing.
- Reported times sum the per-seed medians, then divide by the sum of the corresponding observed output counts. Bootstrap intervals use 10,000 resamples of eight seed indices paired across methods and lengths. The intervals are descriptive. Large lengths use consecutive samples rather than exhaustive enumeration.
- In phases.csv counts use the suffix _count when their names conflict with time columns. Columns ending in _ns are totals. Stage names without that suffix are ns per represented output. Timers run sequentially. The generation bucket includes setup and loop work. The first and rebuild buckets include outer anchor checks when needed. The head bucket covers the additional leading-letter test. navigate pops obsolete child groups. certify checks new children. head_ef and root_ef denote EF fallbacks. parent and leaf include local repair and count changes. plain covers both previous incremental methods. The timer calls, counters and residual incur overhead, particularly for very short updates.
- The separate checker compares all paired bitmaps with EF and three additional snapshots per long stream with full CR. It does not affect the timing measurements.
- probe_head checks 1,024 additional starts per long cell (seeds 517901 through 518924) without timing. It independently checks the eight timed starts too. conditional.csv retains the number of timed starts passing the head test and their output-weighted times. The full sample remains in summary.csv.
