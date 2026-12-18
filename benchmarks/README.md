# Benchmark index

## Complete enumeration with full hierarchical CR

The [five-method ARM study](results/full_hierarchy_2026-12-18/report.md)
compares explicit Nielsen, optimized LZ, EF + CR, the original interval
hierarchy and full hierarchical CR. Each measurement covers a complete
enumeration, including generation. See the [experiment files](results/full_hierarchy_2026-12-18/README.md)
for verification, certificate counts and phase timings.

## LZ ablation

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

### LZ phase timing and optimization ratios

[Phase report](results/lz_phase_breakdown_2026-10-15/report.md) and
[stage-specific optimization plot](results/lz_phase_breakdown_2026-10-15/optimization_ratios.png)
analyze all 432 archived six-way LZ measurements, without Nielsen. They retain
11 disjoint phase categories, nested parser details, A/B conditional ablations,
and linked-to-stack candidate construction comparisons at every sigma and n.
The [per-point chart index](results/lz_phase_breakdown_2026-10-15/per_point/index.md)
provides a separate four-panel comparison for every measured (n, sigma) pair:
six lengths by four alphabet sizes, 24 figures in total.
For only the post-SA factorization panel (formerly upper right), use the
[factor-only index](results/lz_phase_breakdown_2026-10-15/factor_only/index.md).
Generate those 24 single-panel figures with:

```powershell
python benchmarks/analyze_lz_phase_breakdown.py --factor-only
```

For only the disjoint stage-time panel at each (n, sigma), including generation,
see the [disjoint-stage index](results/lz_phase_breakdown_2026-10-15/disjoint_stages/index.md).
The 24 figures show six variants and seven non-overlapping grouped stages;
bar labels are the sum of measured phase counters, not the separately timed total.
Exact grouped times are available in `disjoint_stages/stage_times.csv`.

```powershell
python benchmarks/analyze_lz_phase_breakdown.py --stages-only
```

```powershell
python benchmarks/analyze_lz_phase_breakdown.py
```

The phase report uses arithmetic means of per-seed microseconds per exact
implicit output, rather than the earlier median summary, so disjoint phase
times and their shares remain additive. Stage savings use that stage's before
time as denominator; budget contributions use the before sum of disjoint
profiled phases. The independently measured unprofiled total is reported
separately, not reconstructed from profile counters. Post-SA parsing excludes
SA; full parsing including SA is also reported. This is analysis of the
2026-10-07 measurements, not a new timing run.

The [large-n linked/stack evidence figure](results/lz_phase_breakdown_2026-10-15/stack_evidence/stack_large_n_times.png)
directly compares the two parsers with crossing held fixed at the four measured
large lengths, showing actual microseconds per implicit output, not ratio curves.
Post-SA and total timings are separate panels; whiskers show per-method seed ranges.
All 96 large-n paired observations
favor stack in both post-SA factorization and the independently timed total.
This is an observation for the tested workload/machine, not an all-input theorem.
Reproduce it with `python benchmarks/plot_lz_stack_large_n_evidence.py`.

### Nielsen overlay (2026-10-15)

The [seven-curve report](results/lz_generated_with_nielsen_2026-10-15/report.md)
adds measured Nielsen explicit output at the same sigma/length grid without
changing the archived LZ measurements or original plots. The comparison plot is
[all_sigmas_with_nielsen.png](results/lz_generated_with_nielsen_2026-10-15/all_sigmas_with_nielsen.png).

```powershell
cmake -S . -B build-win -DCMAKE_BUILD_TYPE=Release
cmake --build build-win --target nielsen_generated_explicit -j 4
build-win/nielsen_generated_explicit.exe --self-test
python benchmarks/run_lz_generated_with_nielsen.py --output benchmarks/results/lz_generated_with_nielsen_local
```

The Nielsen total includes rejection-sampled unbordered n-2 parent preparation,
native center insertion, full child-string construction, consumption and
destruction. Children are released individually (O(n) peak storage), not kept in
an entire level. This is explicit output, not an implicit Nielsen method or the
newer reusable-buffer streamed DFS implementation. The separately profiled
`expansion_us` excludes random parent preparation. Random KMP rejection sampling
is not Nielsen's native recursive parent-generation algorithm: this sampled,
generation-inclusive curve is not a full-enumeration complexity measurement.
The plot includes both Nielsen's generation-inclusive total (black solid) and
its separately profiled expansion phase without parent sampling (gray dashed).
The dashed curve contains measurements, not a theoretical prediction.
Nielsen and LZ have different native parent/output populations; the plot is a
cross-date overlay, not a paired same-input speedup experiment. All plotted
totals use microseconds per actually produced word; no long-n points are fitted
or extrapolated. See the report and raw denominator counts for details.

### Shared-crossing and author EF runs experiments (2026-10-15)

The opt-in [crossing/runs report](results/crossing_runs_idle_2026-10-15/report.md)
compares fresh measurements of `AB-linked`, `AB-stack`, a logical-length helper
control (`logical`), grow-only cross-input workspace reuse (`reuse`), fused
left text scan and candidate reporting (`fused`), both changes (`reuse-fused`),
and the unmodified Ellert–Fischer author implementation (`EF-author`).
The existing Auto selector and six old LZ enum choices are not changed.
EF replaces the whole LZ parsing/crossing/propagation pipeline, not only crossing.
All methods retain implicit rotation output, generation-inclusive direct timing,
the same coverage/finish stage, and fresh-process peak working-set/commit accounting.

```powershell
cmake -S . -B build-win -DCMAKE_BUILD_TYPE=Release
cmake --build build-win --target crossing_runs_experiment test_all test_all_hardened crossing_bounds_probe -j 4
python benchmarks/verify_crossing_runs_experiment.py
python benchmarks/run_crossing_runs_experiment.py
python benchmarks/summarize_crossing_runs_evidence.py
python benchmarks/audit_crossing_runs_phases.py
```

The seven-method grid uses sigma 2/3/4/26, lengths 2^10/14/18/20/22/24, and three
seeds. Each seed has one warm-up, three unprofiled repeats and one separate
profile pass; methods are shuffled within seed and run serially pinned to one
core. Total/phase values are arithmetic seed means of microseconds per exact
accepted rotation. Source and executable hashes, upstream commit, output counts,
checksums and OS peak memory are preserved. New measurements have their own
directory and do not replace the 2026-10-07 archive. A changed binary or protocol
cannot silently resume an existing run.

Correctness checks include exact crossing witness order and early-stop behavior,
binary words through length 10, ternary words through length 7 against KMP,
warm scratch with changing lengths, random inputs, and large periodic words.
The EF header retains its MIT license and version provenance under
`src/third_party/ellert_fischer/`. Its positive-byte alphabet adapter adds both
sentinels, then subtracts the leading sentinel from reported run coordinates.
No claim of a measured speedup is made merely from the paper's linear bound.
The first 504-row exploration in `crossing_runs_2026-10-15` is superseded:
libc++ hardened checks exposed inherited KMP bounds errors. Final evidence is
remeasured after common bounds fixes in both baseline and experimental paths;
never pool the two rounds. `crossing_bounds_probe` and `test_all_hardened`
are diagnostic builds, separate from the uninstrumented timing executable.
The intermediate bounds-fixed round stopped at 424 rows after the user
confirmed competing work. The final `crossing_runs_idle_2026-10-15` grid is
entirely remeasured after that work ended; no points are pooled or selectively
replaced from either earlier round.

## Crossing period/coverage factorial (no SIMD)

The [complete three-factor protocol](CROSSING_FACTORIAL_PROTOCOL.md) tests
left period clipping, right period clipping, and deferred int64 difference
coverage in all eight combinations, plus the original AB-stack control.
The [results](results/crossing_factorial_2026-10-15/report.md) use seven sigma
values and n=2^20,2^22,2^24. Total timing, coarse stage profiling and fine
per-callback diagnostics are separate passes; instrumented callback times
are not used as the uninstrumented speedup denominator.

```powershell
cmake --build build-win --target crossing_factorial test_all test_all_hardened -j4
python benchmarks/verify_crossing_runs_experiment.py --output benchmarks/results/crossing_factorial_2026-10-15
python benchmarks/run_crossing_factorial.py
```

## Complete fixed-length enumeration without SA or LZ

The uniform first-mismatch experiment processes a complete consecutive Duval
traversal, including intermediate shorter-root states, and emits only words of
exactly length n. It compares the new O(n²)-workspace method with streamed
Nielsen, no-LCP + shared crossing, and KKP3 stack + shared crossing. Full native
outputs are copied to a bounded RAM buffer inside timing; parents are not sampled.

See the [protocol and build instructions](README_uniform_full_enumeration.md)
and [recorded results](results/uniform_full_2026-10-14/report.md). The capacity
search reports a stated time budget rather than an absolute maximum n.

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

## Adaptive exact crossing redesign (2026-10-16)

The stronger, final treatment design is documented in
[CROSSING_DEMAND_PROTOCOL.md](CROSSING_DEMAND_PROTOCOL.md). Build `crossing_demand`
and run `run_crossing_demand.py --output <new-directory>` for all four `DC`
combinations (`00,01,10,11`) plus the original AB-stack. Its API is
`crossing_demand::find`; it preserves the ordered, period-filtered witnesses
and uses one common pipeline for all four masks. The streaming prototype below
is retained for traceability, not selected by `Auto`.

Opt-in branch: `codex/crossing-algorithm-redesign`. The ordinary production
dispatch and all pre-existing backends remain unchanged.

Completed evidence: [Chinese findings and exact times](results/crossing_demand_verified_2026-10-16/findings.md),
[all 35 uniform points and phases](results/crossing_demand_verified_2026-10-16/report.md),
[18 structured stress points](results/crossing_demand_stress_verified_2026-10-16/report.md),
and [validated delivery package](results/crossing_demand_verified_2026-10-16/delivery.zip).
The accepted matrices contain 525 uniform and 90 stress cells. Release and
libc++-hardened tests each passed 104 tests. Timing and provenance audits pass;
Fibonacci regressions are retained, and the new backend remains opt-in.

Timing-state reruns retain complete five-treatment input blocks, not selected
winning methods. `remeasure_crossing_demand_fluctuations.py` records a repeat
max/min threshold of 1.25 before a single rerun, and keeps that rerun even when
it is slower. `merge_crossing_demand_batches.py` assembles a new result folder
with every accepted row's source and all superseded original rows intact.
The finalized plots/report are generated by `summarize_crossing_demand.py`;
validation and packaging are separate post-measurement steps.

The structured stress grid uses Fibonacci factors, 1%-perturbed near-periodic
words (sigma 2/8/26/52), and almost-unary words. It deliberately excludes the
legacy `thue_morse` fixture: that existing generator appends the old prefix
twice per iteration, so its output is not the standard Thue-Morse word. The
fixture is not changed in the frozen benchmark source. Every denominator is
the measured K, including the two unbordered rotations of an almost-unary word.

- [Algorithm, exact-witness correctness argument, worst-case bound, protocol](CROSSING_ADAPTIVE_PROTOCOL.md)
- Build target: `crossing_adaptive`; API: `crossing_adaptive::find` in
  `src/run_structure/crossing_adaptive.h`.
- `base` = existing AB-stack; `control` = existing shared crossing in the new
  experiment pipeline; `adaptive` = on-demand literal comparisons with a
  linear work budget and exact table fallback. No SIMD or probabilistic hashes.
- `run_crossing_adaptive.py --output <new-directory>` runs the paired grid,
  checks actual output counts/checksums, preserves raw rows and source/binary
  hashes, measures disjoint phases, and generates absolute-time figures.
- Every time is **microseconds per actual implicit output word**, including
  input generation. Coarse/detailed profiles are separate from direct totals.
  Fallback comparison counts and witness counts explain where work changed.
- Do not resume an old result directory after changing sources or executable;
  the runner intentionally refuses changed-input resumes.
