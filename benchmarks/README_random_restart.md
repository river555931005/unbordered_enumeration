# Random-start / checkpoint benchmark

> **v1 record, superseded.** Kept unchanged for provenance. The `nielsen_cold`
> column here times native Nielsen enumeration against a random-access target it
> structurally cannot serve — it builds whole length levels by center insertion —
> which is why it reports 33 s at `n = 64000` against ~50 ms for everything else.
> `nielsen_amortized.cpp` measures the quantity that is actually comparable: cost
> per produced word, and the length at which its memory becomes infeasible. See
> `README_methodology.md`.

This benchmark compares output materialization under two timing boundaries.

- `warm`: valid random input state is prepared before timing. KMP, LZ, Main–Lorentz,
  Lyndon-tree, Auto, and Original receive the same randomly sampled Lyndon
  representatives. Nielsen receives a valid random unbordered frontier.
- `cold`: input/state construction is included in the timer. The non-Nielsen methods
  sample random primitive necklaces, canonicalize them to Lyndon representatives, and
  continue until they materialize exactly K outputs. Nielsen starts from length 2.
- `Nielsen d2/d16/d256`: warm checkpoint runs whose even checkpoint is at most 2, 16,
  or 256 characters before the target length. Checkpoint construction is excluded.

Common parameters for the recorded run:

- alphabet size: 3
- output limit: K = 100 exact-length strings
- lengths: 1,000; 4,000; 16,000; 64,000
- seeds: 104729; 155921; 206369
- statistic: median of three runs, with raw observations retained
- compiler: clang/LLVM 19.1.4 via llvm-mingw, `-O3 -std=c++17`
- optimized revision: `c17d625ef4ac5faf79b1038961da383993b8a8ba`

Every method materializes complete strings. Benchmark task order is shuffled per seed.
The validation mode checks random Nielsen checkpoint transitions with KMP on small
instances before measurements are accepted.

Build the optimized benchmark with the project sources and run:

```text
random_restart_benchmark.exe validate
random_restart_benchmark.exe <n> <K> <seed>
```

The source supports `-DORIGINAL_BACKEND` when compiled against the saved original
source snapshot. Raw data are in `random_restart_results_2026-08-08.csv`; medians are
in `random_restart_medians_2026-08-08.csv`. All times are microseconds.
