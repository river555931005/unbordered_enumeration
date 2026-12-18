# CR local with logarithmic patch windows

This research target compares the original CR local with two variants that keep the unbordered rotation bitmap and count in place between successive Lyndon words. It uses the existing Duval traversal and the unsorted Ellert–Fischer run emitter. The ordinary enumeration entry points are unchanged.

## Build and verify

Use GCC or Clang with C++17, the unsigned 128-bit integer extension and GNU-style inline assembly. From the repository root:

~~~sh
g++ -O3 -DNDEBUG -std=c++17 -Isrc benchmarks/cr_delta/benchmark.cpp -o cr_delta
./cr_delta --test
./cr_delta 7 16384 3 291031 256 0
~~~

The example runs policy 7 at n=16,384 with alphabet size 3, seed 291031, 256 consecutive representatives and profiling disabled. To sample stage times, set the last argument to 1. The output fields are named in run.py. No external libraries or cloud account are required for the C++ benchmark.

The self-test checks the whole bitmap and popcount of all eight policies, including every Lyndon word up to length 16, 10, 8 for alphabets of size 2, 3, 4 respectively. It also exhausts short strings with reduced window parameters to exercise the branch where small windows actually fit. It uses a direct all-borders oracle on short inputs, full CR on longer streams through 262,144, and deliberately includes nonunique anchors. check_previous.py optionally compares policy 0 with the legacy seed-v2 implicit executable. Its arguments are the two executables in old/new order and an output CSV.

## Reproduce

Use a quiet Linux host with Python 3.10+ and a new output directory. The runner uses one logical CPU and no external services. It builds the benchmark and requires a passing self-test before the first timed case.

~~~sh
python3 -B benchmarks/cr_delta/run.py /tmp/cr-delta-results
python3 -B benchmarks/cr_delta/analyze.py /tmp/cr-delta-results
python3 -B benchmarks/cr_delta/plot.py /tmp/cr-delta-results
~~~

The last two commands can instead read the archived results directory directly. Analysis uses NumPy and pandas. Charts require Matplotlib and a Traditional Chinese font, for example Noto Sans CJK TC. For a short executable check, pass --smoke to run.py. The full analysis intentionally requires the formal experiment settings.

## Implementation and output contract

Use one cr_delta::Engine per stream and keep its plan, algorithm, alphabet and output policy constant. The word must be the current Lyndon word with positive-byte symbols. The unchanged argument must not exceed the length of the common prefix with the previous word. The first update always performs a full computation. The returned count and engine.scratch.indicator represent the current word and all its unbordered rotations. Read the borrowed word and bitmap before advancing to the next update. A copy of the entire state per callback would add linear work. No serialized delta stream is required or written.

Policies are a full factorial design. Bit 4 selects the logarithmic parameters with two Z scans in place of the old fixed-size certification. Bit 2 selects EF instead of brute comparisons. Bit 1 selects incremental counting instead of the original full popcount and byte-wise FNV checksum. Thus changing bit 4 also changes certification, and changing bit 1 also removes the full benchmark checksum. These switches do not isolate only a single machine instruction.

| ID | Parameters | Patch | Consumer |
|---:|---|---|---|
| 0 | fixed | brute | scan |
| 1 | fixed | brute | incremental |
| 2 | fixed | EF | scan |
| 3 | fixed | EF | incremental |
| 4 | logarithmic | brute | scan |
| 5 | logarithmic | brute | incremental |
| 6 | logarithmic | EF | scan |
| 7 | logarithmic | EF | incremental |

For full updates, both modes compute all bits and count them. For incremental patches, each touched bit changes the count by new minus old. Publishing the in-place view uses a compiler barrier, plus a constant-time update to a running digest of counts. The four scan controls also compare full bitmap checksums. Every paired timed case checks the start hash, generator changes, number of outputs, and sequence-of-counts checksum. This last check does not assert bitwise equality. That stronger comparison is made separately by the self-test.

The default fixed plan is t=8, k=32. The new plan computes the smallest k with sigma^k >= n^3 and the smallest t with sigma^t >= n^2 using integer arithmetic. For h=t+2k, the engine reuses cuts h through n-t-h inclusive. The window contains 2h prefix-end characters on each side of the t-character tail. In the EF implementation the sentinel-adjusted run [a,b) with period p<h marks the inclusive centers [a+p,b-p]. Only centers h+1 through 3h+t-1 in the window are published. A failed uniqueness certificate, a prefix change or an insufficiently long prefix triggers full CR. See [the amortization argument](algorithm.md).

## Experiment design

- Every stream starts at the canonical Lyndon rotation of a sampled primitive word. Both generator initialization and the first full update are timed. Random start selection, process creation and cleanup after the traversal are outside the interval. The timer includes subsequent word generation, updates, counting and any scan required by the selected consumer.
- The stream study uses B = max(128, ceil(n / (8 log2 n))) consecutive words for powers of two n from 256 to 262144. This schedule gives the leading full computation a cost of order log(n)/n per represented word under positive output density. It does not remove this cost. The short control holds B at 6 for 1024, 16384 and 262144.
- Each measured length and alphabet uses eight seeds, five independent launches per policy and seed. The eight execution positions are balanced across seeds. Use one median elapsed time per seed, then divide the sum by the sum of one corresponding output count per seed. No outlier filtering, restart-time subtraction or deduplication of repeated sampled starts is performed.
- Profiling is a separate pass over the same stream cases, one per seed and method. Phase timers include the selected consumer. The generation bucket includes setup and loop overhead. It does not overlap the first, subsequent full or patch buckets. Profiling has its own costs. Do not add its values to uninstrumented results.
- slopes.csv fits the slope of log2(ns per represented output) on log2(n) over the five largest measured n. The 95% percentile intervals resample seed indices 10,000 times, paired across methods and lengths. These are within-machine descriptive intervals, not simultaneous intervals or proofs of a limit.
- summary.csv contains the per-output times, counts, patch sizes, full updates and output density. comparisons.csv reports differences in ns and speedups. phases.csv gives the separate time breakdown. The reported time refers to maintaining an implicit representation, not expanding or notifying each rotation separately.

A decreasing curve alone cannot establish little-o. The full-enumeration proof assumes continuous lexicographic traversal and in-place output. Short samples can over-represent the cost of initial construction and may miss infrequent prefix changes or certificate failures.
