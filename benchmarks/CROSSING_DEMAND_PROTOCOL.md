# Exact demand crossing + relevant-period scope: full 2×2 experiment

Branch `codex/crossing-algorithm-redesign`. No SIMD; no hashes for equality;
no global LCP/RMQ index. Parser, witness propagation, coverage and implicit
output are unchanged. `Auto` is unchanged. The streaming prototype is archived
separately and its partial timings must not be pooled with this experiment.

## One key invariant eliminates the LP-text state

Let left/right lengths be `a,b`, with local concatenation `T=left+right`.
The legacy LP-text implementation treats positions 0/1 specially, then clips
its working scan at `a`. **If `LP_text[1] <= a-1`, its active Z-box initially
ends at/before `a`.** Every later reuse/extension keeps that invariant, so
for all `i >= 2`:

`LP_text[i] = min(LCP(right, T[i:]), a-i)`.

The proof is the standard Z-box induction: reuse copies a pattern LP shorter
than the remaining box; extension starts at a previously established match
and stops at the working bound `a`. `LP[0]` is never read by this recurrence.
When `b<a`, `LP_text[1] <= b < a` guarantees the invariant without work.
Otherwise, one literal comparison capped at `a` either establishes it or
requests the original table implementation **before any output**. Lengths
`a<3` have no `i>=2` entries and need no probe.

This handles a subtle legacy edge case: blindly replacing every LP-text value
with a full LCE, or with a clipped LCE without the invariant, changes endpoints
and may break source-phrase containment during LZ propagation.

## Normal-path algorithm

- No LP/LS table, Z-box recurrence, inverse SA, LCP or RMQ is constructed.
- A left period `p=a-i` is possible only if `p <= floor((a+b)/2)`, because
  `LS <= i=a-p` and `LP <= b`. Start at the first feasible `i` rather than
  scan all earlier entries merely to maintain a Z box.
- Compute only the needed LP and LS values by literal comparison. Preserve
  the original full comparisons at positions 0/1 and the proven clipped LP
  at positions >=2. If `LP+i < p`, even the largest LS cannot report, so skip
  that suffix comparison.
- A right period also needs `2p <= a+b`; its two values are the exact LCS of
  left and `T[:a+p]`, and the LCP of right and `right[p:]`.
- With the independent cap factor enabled, additionally require `p<=n/2`.
  Larger periods cannot mark a bordered rotation now or after translation,
  since translation preserves period. **Keep all relevant witnesses**, even
  when they do not currently cover a new rotation; later source copying may
  make them relevant to a different position.

## Budget and exact fallback

All attempted literal comparisons, including the invariant probe and
mismatches, share a per-boundary budget `8(a+b)`. On exhaustion (or an
overflowing initial Z-box), use the old linear-time LP/LS tables. Resume at
the first **uncommitted** candidate; skip previously reported output. No
unfinished match is treated as a mismatch. There is at most one fallback per
boundary, and it includes all preprocessing needed for the remaining direction.

Thus each boundary takes `O(a+b)` in the worst case, including unary and
periodic inputs. Across LZ windows, `sum(a+b) <= 4*N`, where `N=2*n+1` is the
doubled-text length. Literal comparisons are therefore at most `32*N` for
budget factor 8. This is a conservative work bound, not a machine time model.
Normal crossing workspace is constant; fallback workspace remains linear.
The unchanged witness buckets/coverage are **not** constant-space.

Exactness contract: the same ordered `(start,end,period)` witnesses as old
shared crossing, after filtering only periods above the selected cap. This
preserves all subsequent containment tests, translations and final bits. It
is stronger than checking only the number of unbordered outputs.

## Complete treatment matrix

| label | D: demand matching | C: cap n/2 |
|---|---|---|
| 00 | off, full shared tables | off |
| 01 | off, full shared tables | on, candidate loops only |
| 10 | on | off |
| 11 | on | on |

`base` is an additional production AB-stack reference. All four matrix methods
use one common pipeline; compare 00 with base to expose pipeline/layout effects.
The feasibility bound and initial-box test are correctness/internal steps of
the demand algorithm, not separate independently estimated treatments.

Report four conditional differences, both average main effects, and the
interaction `T11-T10-T01+T00`. Always present actual before/after times alongside
percentages. Do not claim a total gain from a crossing-only denominator.

## Measurement and limitations

Use the same deterministic primitive Lyndon parents and record actual K,
input hashes and output checksums. Timing includes generation/canonicalization,
backend, full indicator scan/checksum and ordinary per-call cleanup, but not
printing/copying each length-n word. This remains implicit output.

Each cell is a fresh pinned process (core 2), one warmup, three uninstrumented
total passes (median), a separate coarse disjoint-stage pass, and an optional
predeclared-seed left/right/fallback diagnostic pass. Those diagnostics are
nested in crossing, and must not be added to the top-level phase sum. Stage
passes and direct totals are not the same run. Budget comparison counters
accumulate once per boundary, avoiding per-character instrumentation writes.
`character_comparisons` counts only speculative direct comparisons charged to
that budget, not comparisons inside fallback KMP tables, parsing or SA. A zero
in a table-only method therefore means "not counted here", not "no character
comparisons". `table_entries` counts logical LP/LS output entries, not hardware
cache writes or resize zero-filling. Use these counters for attribution only
within their stated scope.

For the uniform family, three seeds give three independent parents at
n>=2^18; n=2^14 uses sixteen parents per seed. Method order is randomized then rotated across seeds, but
five methods and three seeds are **not fully position-balanced**. Record
repeat spread and require more than a marginal timing difference to claim a
benefit. Structured stress inputs are measured separately, not pooled with
uniform random parents, and may favour the original algorithm.
Fibonacci, Thue-Morse and almost-unary generators produce a fixed deterministic
instance per length; changing their seed is not a new independent input.
Near-periodic inputs vary with seed and alphabet size.

This is a locally designed exact hybrid implementation. No claim of research
novelty or universal superiority is made without a literature/practical audit.
