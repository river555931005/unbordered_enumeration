# Benchmark index

Run commands from the repository root. The main LZ ablation compares two
independent changes: **A** replaces full PLCP/LCP/LPF construction with PSV/NSV
candidates and direct comparisons at phrase starts; **B** shares LP/LS
preprocessing between the two boundary-crossing directions.

| Label | LZ parsing | Boundary crossing |
|---|---|---|
| `00` | Original SA / PLCP / LCP / LPF | Separate |
| `0B` | Original SA / PLCP / LCP / LPF | Shared |
| `A0-linked` | No-LCP, reverse deletion with a doubly linked list | Separate |
| `AB-linked` | No-LCP, reverse deletion with a doubly linked list | Shared |
| `A0-stack` | No-LCP, KKP3 in-place monotone stack | Separate |
| `AB-stack` | No-LCP, KKP3 in-place monotone stack | Shared |

These are explicit experimental backends; the default automatic hybrid backend
is unchanged. Both no-LCP parsers still build SA and compute two match lengths
at each phrase start. They avoid constructing the full LCP/PLCP/LPF arrays;
"no-LCP" does not mean that no character comparisons occur. Index arrays use
32-bit `int`; the generated benchmark checks this assumption at compile time.

## Latest experiment: generation included

[`run_lz_factorial_generated.py`](run_lz_factorial_generated.py) runs each method
in a separate CPU-pinned process, rotates method order deterministically, and
checkpoints measurements so an interrupted sweep can resume. The measurement
runner's free-memory check uses the Windows API. Its Python analysis requires
Matplotlib; the C++ benchmark uses the project's regular CMake dependencies.

Build and perform a small check on Windows:

```powershell
cmake -S . -B build-win -DCMAKE_BUILD_TYPE=Release
cmake --build build-win --target test_all lz_factorial_generated -j 6
ctest --test-dir build-win --output-on-failure
python benchmarks/run_lz_factorial_generated.py --powers 10 --sigmas 2 3 --seeds 20261007 --output benchmarks/results/lz_factorial_generated_smoke_local
```

Choose an available logical CPU with `--core` (default: 2). To reproduce the
formal grid without overwriting the archived measurements:

```powershell
python benchmarks/run_lz_factorial_generated.py --powers 10 14 18 20 22 24 --sigmas 2 3 4 26 --seeds 20261007 20365736 20470465 --output benchmarks/results/lz_factorial_generated_local
```

Large sweeps can take hours and require substantial free memory. Only the
recorded experiment, not a smoke run, covers all 432 method/length/sigma/seed
points. The archived run reaches **2^24**, not 2^25.

### What is timed and counted

- Total time directly includes random Lyndon generation, indicator construction,
  and a full indicator scan with output count/checksum. Each accepted rotation
  represents one implicit unbordered output; no output strings are materialized.
- Generation uses uniform primitive-word rejection and minimum-rotation
  canonicalization. This samples Lyndon representatives; it is not consecutive
  Duval enumeration of all Lyndon words.
- One untimed warm-up precedes three timed repeats for each seed. Separate
  profiled passes measure phases; their sum need not equal the unprofiled total.
- `raw.csv` stores batch nanoseconds and the exact `outputs` denominator.
  `summary.csv`, `effects.csv`, plots and the report use **microseconds per
  implicit output word**. Output density varies with sigma and input.
- Post-SA factorization excludes SA construction. For no-LCP variants,
  `factor_postprocess_ns` encloses candidate construction and phrase comparison;
  do not add it to those two counters again.
- Savings pair the same seed before/after, then take the median. Percentage
  savings use the before-method time as denominator, not a different backend.
- Input hashes, accepted counts, and output checksums must agree across all six
  methods. This agreement complements the independent KMP differential tests;
  checksum agreement alone is not a correctness proof.

Archived [report](results/lz_factorial_generated_2026-10-07/report.md),
[completion record](results/lz_factorial_generated_2026-10-07/completion.json),
and [overview plot](results/lz_factorial_generated_2026-10-07/all_sigmas_total.png).
Two initially contaminated cells were rerun; the superseded raw CSV and
`rerun_log.json` are retained for provenance. Only `raw.csv` contains the current
measurements. Reanalyze an archive only if intentionally regenerating its
reports; use a separate output directory for new measurements.

## Earlier experiments

| Runner | Scope | Recorded results |
|---|---|---|
| `run_lz_factorial_implicit.py` | Six variants; generation excluded; multiple sigma values | [2026-10-02](results/lz_factorial_implicit_2026-10-02/) |
| `run_lz_stack_decades.py` | Six variants over decimal length scales; generation excluded | [2026-10-07](results/lz_stack_decades_2026-10-07/) |
| `run_lz_stack_constants.py` | Linked/stack parser constants and post-SA phases; not normalized by accepted outputs | [2026-09-30](results/lz_stack_constants_2026-09-30/) |
| `run_lz_stack_implicit_large.py` | Original and combined linked/stack variants; generation excluded | [2026-09-30](results/lz_stack_implicit_large_2026-09-30/) |
| `run_lz_two_optimizations.py` | Historical three-stage comparison; not a full factorial ablation | [2026-09-22](results/lz_two_optimizations_2026-09-22/) |
| `run_sigma_implicit_validation.py` | Native Nielsen explicit versus LZ implicit output, across sigma | [2026-09-20](results/sigma_implicit_validation_2026-09-20/) |

The dated [factorial analysis](LZ_FACTORIAL_ANALYSIS_2026-10-02.md) covers theory,
correctness and the earlier generation-excluded measurements. Its times must
not be mixed with the generation-inclusive total without identifying the scope.
See each runner's `--help` for output/binary options and its source for the
historical fixed grids. Other benchmark protocols are documented in
[README_methodology.md](README_methodology.md) and
[README_profiling.md](README_profiling.md).

Formal small datasets, plots, reports and run metadata are versioned. Build
binaries, chart/presentation scratch directories, smoke output, large profiling
traces and Python bytecode remain local and ignored.
