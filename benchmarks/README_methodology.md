# Benchmark methodology (v2)

This supersedes the measurement protocol used by
`common_target_random_window.cpp` and `random_restart_benchmark.cpp`.  Those
files and their CSVs are kept unchanged as the v1 record; the section
"What changed from v1 and why" lists the specific defects this protocol fixes.

## Recorded run, 2026-08-08/09

| | |
|---|---|
| main sweep | 4,160 tasks, 137,280 rows, 4,864 configurations, 163 min |
| deep n=10^6 sweep | 80 tasks, 800 rows (closes the crossover at the largest length) |
| verification | 0 output mismatches, 0 failures, 0 truncations |
| toolchain | clang/LLVM 19.1.4 via llvm-mingw, `-O3 -std=c++17`; cross-checked with g++ on WSL2 |
| Original | rebuilt from `6195eca`, same toolchain, same shuffled task list |

Raw measurement output is not tracked — it runs to tens of megabytes and is
machine-specific. `.gitignore` lists the patterns the harness emits; regenerate
with the commands under "Reproducing". The rendered reports (`report.html`,
`nielsen_report.html`) are self-contained and carry their own numbers, and
`nielsen_comparison_2026-08-10.json` is the small summary
`make_nielsen_report.py` reads.

### Headline results

**The crossover is flat in n.** `S*` is 128–256 for uniform ternary words at every
length from 1,000 to 1,024,000, exactly as `S* = c/a` predicts. Across all the
families where the backends win at all, `S*` lies in 64–1024.

**Backend advantage is governed by unbordered density**, not by "random versus
structured". Measured at n=16,000, at the largest scan swept:

| family | unbordered density | S* | backend advantage |
|---|---|---|---|
| uniform σ=26 | 0.960 | 64–128 | 74.9× |
| uniform σ=4 | 0.687 | 128–256 | 50.3× |
| near_periodic σ=3 | 0.569 | 256 | 42.2× |
| uniform σ=3 | 0.549 | 128–256 | 42.4× |
| uniform σ=2 | 0.271 | 256–512 | 21.2× |
| thue_morse σ=2 | 0.085 | 256–1024 | 13.6× |
| fibonacci σ=2 | 0.003 | never | 0.8× |
| almost_unary σ=2 | 0.000 | never | 0.1× |

A bordered rotation is rejected by an early-exit predicate after one or two
character comparisons; only an *unbordered* one forces it to examine every border
length. The backend pays the same O(n) either way. So on Sturmian and near-unary
input the naive predicate wins outright at every length and every scan — a result
the v1 design (σ=3 uniform random, one operating point) could not have found.

**Operation counts confirm the structure.** At n=16,000, uniform σ=3, character
comparisons grow linearly with S for the predicates (kmp: 21.2k at S=1 to 26.4M at
S=1250) and are exactly constant for the backends (lz: 32,431 at every S; one
suffix-array construction, 2,064 LZ factors).

**Toolchain robustness.** g++ on Linux reproduces `S*` identically on every row
where the backend wins (128/128, 256/256, 512/512); advantages agree within
10–20%.

**No bandwidth artefacts.** No length step shows a time slope more than 0.25 above
its operation-count slope, unlike the v1 data where all six methods grew 4.9–5.4×
for a 4× increase in n.

**Native Nielsen** costs ~0.08–0.13 µs per produced word, which is fast; the
binding constraint is memory, not time. At σ=3, target length 15 it already holds
12.0M words / 174M characters, and the run stops there. It is not slow — it is
structurally unable to reach the lengths this benchmark measures, which is a very
different claim from v1's "33 s at n=64000".

**Original vs optimized**: at n=16,000, uniform σ=3, `original` is 16,565 µs
against `auto` at 10,371 µs — a 1.6× improvement, now measured inside the same
shuffled protocol with cross-binary output hashes verified.

## What is being measured

Given a primitive word `w` of length `n` canonicalized to its Lyndon rotation,
a starting rotation `r0`, and a scan length `S`, every method must decide which
of the rotations

```
r0, r0+1, ..., r0+S-1   (mod n)
```

are unbordered, in that order.

## Why S is the independent variable

A whole-word backend (LZ, Main-Lorentz, Lyndon-tree) computes the indicator for
*all* `n` rotations in one pass, so it costs about `c*n` no matter how many
rotations are actually inspected.  A per-rotation predicate (KMP, Nielsen,
naive) costs about `a*n` *per candidate*, so it costs `a*n*S`.

The two meet at

```
S* = c / a
```

which is an **absolute number of rotations, essentially independent of n**.

This is the quantity the benchmark exists to measure.  Holding the output count
`K` fixed while `n` grows — the v1 design — slides the operating point along
this axis by three orders of magnitude, makes both sides look linear in `n`,
and reports a ratio that is constant for reasons that have nothing to do with
either algorithm.

## Two modes, because full coverage cannot be materialized

* `decide` — the accepted rotation indices are folded into an FNV checksum.
  Memory is `O(n)`, so the `S = n` operating point is reachable.
* `materialize` — the accepted rotations are built as strings.  Memory is
  `Theta(S*n)`; at `n = 65536` a full listing is about 2.4 GB.

Listing every unbordered conjugate of a length-`n` word inherently needs
`Theta(n^2)` output space.  That is the reason the implicit representation
exists, so a protocol that forces materialization cannot measure the operating
point the representation was designed for.  Separating the two also splits the
shared per-output copying cost — identical for every method, and large enough
at `n = 10^6` to compress the differences between them — out of the decision
cost.

## Methods

| name | kind | note |
|---|---|---|
| `kmp` | predicate | textbook prefix function, no early exit |
| `kmp_fast` | predicate | same, after the free first/last character test |
| `naive` | predicate | shortest border first, early exit, `memcmp` |
| `nielsen` | predicate | Nielsen's center-insertion characterization, reversed |
| `lz` | backend | LZ-factorization repetition search |
| `main_lorentz` | backend | Main-Lorentz repetition search |
| `lyndon_tree` | backend | Lyndon-tree repetition search |
| `auto` | backend | `prefer_main_lorentz` heuristic picks between LZ and ML |
| `original` | backend | commit `6195eca`, pre-optimization sources |

Fairness rules applied uniformly:

* Every predicate reads the same doubled buffer `ww`, so no method pays a
  wrap-around branch that another avoids.
* Every method builds its own `O(n)` setup **inside** the timed region,
  including the backends' `w w $` concatenation.
* Scratch arrays are reused across candidates.  v1 allocated a fresh
  `vector<int>` per candidate inside the KMP baseline, which is a cost no real
  implementation pays.
* `kmp_fast` exists because `nielsen` begins with `data[0] == data[n-1]`, which
  rejects about `1 - 1/sigma` of rotations in `O(1)`.  Comparing against a KMP
  baseline lacking that one line measures a missing line, not an algorithm.

`naive` is included because on unstructured input its early exit fires after
one or two comparisons and it beats everything sophisticated.  A table that
omits it overstates what the other methods buy.

### The Nielsen entry is a recognizer, not native Nielsen

Native Nielsen enumeration produces a whole length level at a time by
center insertion.  It cannot be handed a target rotation and asked to decide
it, so it cannot consume this workload at all.  The `nielsen` method here is a
random-access recognizer obtained by reversing the characterization: strip the
optional odd center, view the word as nested paired center insertions, require
Nielsen's even-length condition at every level, and answer all interior
equality tests from one Z-array.  `O(n)` time and space per tested rotation.

**This is our construction, not the published algorithm**, and results must say
so.  Timing native Nielsen against a random-access workload produces a number
that means nothing: the v1 `nielsen_cold` column reported 33 s at `n = 64000`
against roughly 50 ms for every other method.  The honest comparison is cost
per produced word plus the length at which its `Theta(total output)` memory
becomes infeasible, which `nielsen_amortized.cpp` measures directly.

### KMP is the oracle for validation, not a privileged method at measurement time

`validate` compares every predicate and backend against an independent
brute-force border test.  During the sweep no method is privileged: the runner
requires all methods and both binaries to agree pairwise.  v1 generated its
expected output with the same cyclic KMP it then listed as one of the seven
"verified" methods, which made that particular check vacuous.

## Input families

Random words are the *easy* case for this problem — expected border length is
`O(1)` — so a benchmark restricted to them cannot reach the worst case of any
runs- or LZ-based method.

| family | sigma | character |
|---|---|---|
| `uniform` | 2, 3, 4, 26 | uniform random, rejection-sampled to primitive |
| `near_periodic` | 3 | `u^k` truncated to `n`, then 1% of positions flipped |
| `fibonacci` | 2 | factor of the infinite Fibonacci word (Sturmian) |
| `thue_morse` | 2 | factor of the Thue-Morse word (overlap-free) |
| `almost_unary` | 2 | `a^(n-1) b`; exactly one unbordered conjugate |

Fibonacci, Thue-Morse and `almost_unary` are binary by construction, so the
sigma axis only varies the two random families; the CSV records the effective
sigma rather than the requested one.

A length-`n` factor of a Sturmian or Thue-Morse word can be a proper power —
`abaaba` is a Fibonacci prefix — so the generator slides the window until the
factor is primitive instead of perturbing it.  Every sampled word stays a
genuine factor of the target word.

`sigma = 2` matters: it has the lowest unbordered density and the longest
borders, and it changes the LZ factorization's behaviour.

## Measurement protocol

* **One process per (method, family, sigma, n, seed, mode).**  v1 ran all
  methods in one process, where each allocated and freed roughly 100 MB of
  output at `n = 10^6`; the first method to run absorbed the page faults and
  arena growth and the rest ran on a warm heap.  Shuffling six elements across
  three seeds samples 3 of 720 orders and cannot average that out.
* **Process-level shuffling** of the entire task list.
* **CPU pinning.**  The measured process pins itself to one core
  (`SetProcessAffinityMask` / `sched_setaffinity`), so a mid-run migration does
  not read as run-to-run spread.
* **Discarded warm-up** at every scan point, then `R` timed repeats, reported
  as **min**.  Timing noise on a CPU is one-sided, so the minimum is the robust
  statistic; the median across *seeds* then carries the workload variation.
* **Adaptive inner repetition.**  A scan point is repeated until the sample
  spans at least 5 ms, and `ns_per_op` is the quotient.  `inner_iters` is
  recorded so amplified points are identifiable.  Points that already exceed
  the span run exactly once.
* **12 seeds** (6 tuning, 6 evaluation) below `n = 128000`, 6 above.
  v1 used three seeds with one workload each and no repeats, then described
  the median across those three *different workloads* as a "median of three
  runs" — a statistic with no measurement-noise content at all.
* **Cross-binary hash verification, actually executed.**  Every process emits
  `word_hash` and `accept_hash`; the runner requires all methods and both
  binaries to agree for every configuration and fails the run otherwise.  The
  `kmp` method is built into the Original binary too, bridging the two.
* **Two timeouts.**  An in-process deadline stops the sweep between scan
  points; a hard wall-clock kill in the runner handles a single scan point that
  outruns it (`naive` is quadratic per candidate on some structured input).
  Scan points that completed are kept and the truncation is reported.

### Budgets

```
scan_cap(n) = n                       if n^2 <= 5e8      (full coverage)
              min(n, 2e8 / n)         otherwise
```

Full coverage `S = n` is affordable through `n = 16000`.  Above that the window
is capped at equal `S*n`, so every length does the same amount of per-rotation
work.  The crossover `S*` is around a hundred, so a few hundred to a few
thousand rotations bracket it with margin; pushing `S = n` at `n = 10^6` would
cost about `10^12` character operations for a single measurement.

`materialize` is additionally capped at `S*n <= 256 MB`.

### Tuning and evaluation seeds are disjoint

`prefer_main_lorentz` in `src/run_structure/repetition.cpp` switches on
`word_length <= 16384`, a threshold that sits inside the length grid it was
reported on, and it reads up to `32*n` characters per call inside the timed
region.  Seeds 104729-373587 are the tuning pool and 401017-694847 the
evaluation pool; only evaluation seeds may be quoted for `auto`.  The
heuristic's own scanning cost is counted separately as `heuristic_chars`.

## Operation counters

`scan_sweep_bench_counted` is a separate binary built with `-DBENCH_COUNTERS`.
It is never timed; the timing binary compiles every counter to nothing, so
measured code is identical to shipping code.

Counted: `char_cmp`, `cells` (prefix/Z entries written), `coverage_marks`,
`coverage_probes`, `repetitions`, `lz_factors`, `ml_calls`, `sa_calls`,
`heuristic_chars`.

These are machine-independent and they settle a question wall-clock cannot.  In
the v1 data every method grew 4.9-5.4x when `n` grew 4x from 256000 to
1024000 — uniformly, across six methods with different asymptotics.  That is
memory bandwidth, not algorithmics.  `aggregate.py` flags any step whose time
slope exceeds its operation slope.

## Reproducing

```bash
# optimized + counted binaries
cmake --build build-win --target scan_sweep_bench scan_sweep_bench_counted nielsen_amortized

# correctness gate
build-win/scan_sweep_bench.exe validate

# Original binary, rebuilt from the pre-optimization sources under the same
# toolchain as the optimized one
git worktree add .worktrees/original 6195eca
clang++ -O3 -std=c++17 -DORIGINAL_BACKEND \
  -I.worktrees/original/src -Isrc -Ibenchmarks -Ibenchmarks/compat \
  -I<libsais include> \
  benchmarks/scan_sweep_bench.cpp \
  .worktrees/original/src/enumeration.cc \
  .worktrees/original/src/run_structure/repetition.cpp \
  .worktrees/original/src/string_utils/*.cpp \
  <libsais.a> -o build-win/scan_sweep_bench_original.exe

# sweep and aggregation
python benchmarks/run_sweep.py --with-original --pin-core 2 \
    --platform win-clang19 --out benchmarks/scan_sweep_results_2026-08-08.csv
python benchmarks/aggregate.py benchmarks/scan_sweep_results_2026-08-08.csv
```

`benchmarks/compat/` holds two shims (`bits/stdc++.h`, `divsufsort.h`) that the
pre-optimization sources need under libc++.  `divsufsort.h` is empty: the old
sources include it but call nothing from it, verified by grepping for
`divsufsort` and `saidx` across `.worktrees/original/src`.  Suffix arrays went
through libsais on both sides.

`validate` covers all binary words through length 12 and all ternary words
through length 9 for the predicates, primitive words through lengths 12 and 8
for the backends, and every family at `n` in {31, 64, 127, 256}.

## What changed from v1 and why

| v1 defect | fix |
|---|---|
| `K = 100` fixed while `n` grew 1000x, so scan coverage slid from 0.186 to 0.00017 and the crossover was invisible | sweep `S` directly |
| one trace entry per data point; "median of three runs" was a median across three different workloads | 12 seeds, min over 3 repeats per seed, median plus IQR across seeds |
| only sigma = 3 uniform random words | five families, sigma in {2, 3, 4, 26} |
| KMP baseline lacked the first/last early exit that the Nielsen recognizer has, and allocated per candidate | `kmp_fast` added; scratch reused |
| Original measured in a separate binary and process, outside the shuffle | Original rebuilt from `6195eca` under the same toolchain, in the same shuffled task list, with a `kmp` bridge method |
| README claimed cross-binary hash verification; no script performed it | `run_sweep.py` enforces it and fails the run on mismatch |
| six-way in-process shuffle could not remove allocator and page-fault order effects | one process per measurement, process-level shuffle, CPU pinning, per-point warm-up |
| `prefer_main_lorentz` threshold fitted on the reported length grid | disjoint tuning and evaluation seed pools; heuristic cost counted separately |
| KMP was both the oracle and a listed "verified" method | independent brute-force oracle in `validate`; no privileged method during the sweep |
| wall-clock only, so a bandwidth effect was indistinguishable from an asymptotic one | operation counters in a separate untimed binary; automatic superlinearity flagging |
| materialization mixed into every measurement, and `S = n` therefore unreachable | `decide` and `materialize` split into separate modes |
