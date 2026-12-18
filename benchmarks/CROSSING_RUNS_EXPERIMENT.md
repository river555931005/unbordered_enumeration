# Crossing and direct runs: implementation and correctness

## Scope

Branch: `codex/crossing-runs-experiments`. These are opt-in experimental
backends. Auto and every pre-existing LZ enum value still select their old path.
The 2026-10-07 archive is read-only; all results are fresh paired measurements.

## Shared-crossing ablations

The final round uses `crossing_runs_idle_2026-10-15`, a complete fresh grid
started after the user reported that competing work had ended. The previous
bounds-fixed round was interrupted at 424 rows and preserved, not pooled
with this round. No selective point replacement is used in the final grid.
CPU affinity is pinned but CPU frequency and OS background work are not locked.
The initial
504-row exploration is retained but superseded: libc++ hardening found a
negative LS table index. Review also found unchecked pattern-view extension.
Common fixes bound LP text extension by pattern length, LS pattern extension
by its current left index, and LS text table lookup on both sides. These fixes
apply to both original baselines and helpers; they are not a novel optimization.
Full release and hardened tests precede the fresh complete seven-method sweep.

All four helper-based paths keep the original KMP recurrences, special first
two cells, LP text clipping and increasing candidate-report order. They retain
the same `(start,end,period)` witnesses for propagation, including witnesses
that do not mark a currently uncovered rotation. The original right-crossing
reverse text scan and subsequent increasing report order are not fused.

- `logical`: explicit scan length and inline helper only. Local workspace,
  exact vector sizes, separate candidate loop. This controls for refactoring.
- `reuse`: same helper, workspace owned by `RotationScratch` and reused across
  inputs; vector sizes are high-water marks, never logical scan lengths.
  Growth may initialize new capacity once; already available entries are not
  cleared before an algorithm that overwrites them.
- `fused`: local exact-size workspace. Compute LS(left) before LP text so that
  candidate i can consume its freshly computed LP[i]. Since LP computations
  are independent of LS and reporting does not change either, the same reports
  occur in the same order. The stop predicate terminates at the same witness.
- `reuse-fused`: both changes.

Early stop is sound only when all required rotations are covered, as before.
No new coverage-based witness pruning or period pruning is introduced.
Every timed parent has a nonzero accepted-rotation count. Since coverage only
adds marks, coverage.complete() cannot become true on any of these passes.
Thus this grid does not exercise a fusion speedup from stopping the text scan
early; it measures reduced traversal/initialization costs and their overhead.

Moving the scan helper into a header can change inlining and instruction layout.
Thus compare reuse/fused not only against AB-stack but also against `logical`.
The total allocator effect cannot be inferred from AB-stack vs reuse alone.

## Ellert–Fischer adapter

The vendored MIT header is the complete author implementation at
`065dfae01cccc8fa7fa8b116cfa91f272c0b22ba`; it is not our earlier naive NSS
stack. It uses the author's LCE reuse logic, collects runs and retains all
grouping/deduplication, merge and shrink-to-fit overhead. No callback-based or
buffer-reuse rewrite of the author algorithm is included in this experiment.

For a supported length-n positive-byte word S, pass `[0] + S + S + [0]` to
the author API. Run start q and length L map to zero-based doubled-text interval
`[q-1, q+L-2]`; period is unchanged. The sentinel is smaller than all symbols,
and cannot belong to an exponent-at-least-two run spanning the text ends.
The adapter rejects embedded zero bytes explicitly rather than relying on an
out-of-bounds sentinel scan. Both 32-bit indices and doubled-text size fit at
the tested n <= 2^24.

Each reported run (s,t,p) with p <= floor(n/2) marks square centers in
`[s+p,t-p+1]`. The existing RotationCoverage clips these centers to a complete
set of n representative rotations and maps them modulo n in finish(). Any
border can be represented by a square with border length <= n/2; extend that
square to a run with its least period. The center remains inside its valid
center interval. Consequently all runs suffice without LZ propagation.

EF builds runs in O(N) time/space for N=2n+2. The unchanged common coverage
uses its existing successor-skipping structure; do not automatically attribute
the runs paper's strict linear bound to every part of the integrated pipeline.
The adapter's symbol copy, run-list lifetime and coverage are timed. OS peak
memory includes input generation, warm-up, timed passes and profiling.

## Verification

`tests/test_crossing_experiments.cpp` checks all binary splits with both side
lengths 1..5, all four helper combinations and early stop after the first report.
The expected witness sequence comes from the independent existing left/right
entry points. Indicator checks compare every rotation, not merely counts:
all 2,046 binary words of lengths 1..10 and all 3,279 ternary words of lengths
1..7 are compared with KMP. Every new backend is also checked with warm
oversized scratch, the profiled API and vector<bool> API. Random alphabets
2/3/4/26 and unary, almost-unary, periodic strings up to 262,144 are included.
At large n, these differential checks compare against original AB-stack;
independent KMP is limited to manageable lengths.

## Timing interpretation

One method per pinned fresh process, one warm-up, three timed passes (median),
one separate profile pass, three shuffled seeds per point. All passes generate
the same deterministic sampled Lyndon parents inside timing and scan all n
indicator positions. No output strings are materialized. Per-seed values divide
by actual output count, then arithmetic seed means are plotted.
Profile subphases are additive only when disjoint; backend_ns encloses them
and must not be added. Separately timed total need not equal profile sum.
The original LZ phase counters do not include every gap (for example final
bucket destruction). EF run-list destruction is explicitly included in its
coverage phase. Therefore profile sums alone are not a fair end-to-end speedup
metric; use the directly measured total, or the enclosing profiled backend.
EF crossing_ns=0 is not a 100% crossing speedup: it uses a different pipeline.
Fresh-process peak working set and peak process commit are OS high-water marks,
not an exact sum of algorithm arrays. The standard workload samples parents,
and is not a measurement of complete fixed-length native enumeration.
The sample budget is 262,144 symbols per seed, with at least one parent: at
n >= 2^18 each seed therefore times one parent repeatedly, for three distinct
parents per (sigma,n), not millions of independently sampled words. Millions
of accepted rotations are outputs of those parents, not independent samples.
