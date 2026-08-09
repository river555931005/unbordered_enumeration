# Common-target random-window benchmark

> **v1 record, superseded.** Kept unchanged for provenance. This protocol holds
> `K = 100` fixed while `n` grows 1000x, so the number of scanned rotations stays
> near 180 at every length and the scan coverage slides from 0.186 to 0.00017.
> That is the axis which decides whether a whole-word backend or a per-rotation
> predicate wins, so the resulting ~2.7x ratio is measured at one arbitrary
> operating point that happens to sit almost exactly on the crossover. The
> cross-binary hash check described below was never executed by any script in
> this repository. See `README_methodology.md` for the v2 protocol and the full
> list of defects.

This benchmark compares every method against the same input workload and exact
output sequence at large n.

## Workload contract

For each `(n, sigma=3, K, seed)`:

1. Sample a primitive random word and canonicalize it to its Lyndon rotation.
2. Use the seed to choose one rotation at which the scan begins.
3. Visit all rotations in the same cyclic order.
4. Define the target as the first K unbordered rotations in that order.
5. Require every method to materialize exactly those K strings in exactly the
   same order. The run fails on any mismatch.

The trace builder records both a hash of the representative/start pair and a
hash of the complete output sequence. The optimized and Original executables
must report matching hashes for every row.

Trace construction is a shared fixture and is excluded from method timings.
Its time is reported separately as `trace_setup_us`. Method execution order is
shuffled per seed. Full output materialization is included in every method.

## Nielsen adapter

Native Nielsen enumeration and the rotation backends have different input
states, so they cannot consume one common trace directly. The benchmark uses a
random-access recognizer obtained by reversing Nielsen's center-insertion
characterization:

- remove the optional odd center;
- view the word as a sequence of paired center insertions into its outer pair;
- require Nielsen's even-length condition at every insertion level;
- answer all interior-equality tests with one Z-array.

`nielsen_is_unbordered_rotation` operates directly on a cyclic rotation without
materializing rejected candidates. Its complexity is O(n) time and O(n) space
per tested rotation.

This measures a Nielsen-characterization implementation under the same target
workload. It is intentionally not labeled as native Nielsen enumeration.

## Validation

- Exhaustive equality with KMP for every ternary word through length 11.
- 2,000 random words at each of several lengths through 255.
- Direct cyclic-view comparison against materialized rotations.
- Exact output-vector equality for KMP, Nielsen characterization, LZ,
  Main–Lorentz, Lyndon-tree, Auto, and Original.

## Recorded run

- K = 100
- n = 1,000; 4,000; 16,000; 64,000; 256,000; 1,024,000
- seeds = 104729; 155921; 206369
- statistic = median of three observations
- compiler = clang/LLVM 19.1.4 via llvm-mingw, `-O3 -std=c++17`

Raw observations are in `common_target_results_2026-08-08.csv`; medians are in
`common_target_medians_2026-08-08.csv`. All times are microseconds.
