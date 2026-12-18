# Crossing certificate sieve: fixed protocol

Primary method: sieve4, frozen before the formal sweep. The 8-byte variant is
an exploratory option, covered by correctness tests but excluded from the main
timing claims. Pilot inputs use seeds 171024/171025 and are not formal data.

Controls: 00 = old shared tables in the common pipeline; 11 = existing demand
crossing with period cap. sieve4 changes only the boundary crossing function.
Parser, suffix array, coverage, bucket insertion, propagation, output scan,
input generation, budget factor (8) and period cap are shared.

Uniform sweep: sigma = 2,3,4,8,16,26,52; n = 2^10,2^14,2^18,2^21,2^24;
seeds = 171100,171101,171102. All are primitive Lyndon parents produced by the
existing bench_common fixture. This is sampled implicit enumeration over all
rotations of each parent, not exhaustive enumeration of sigma^n strings.
Samples per invocation: 64 at 2^10, 8 at 2^14, otherwise 1.

One warmup, 3 uninstrumented total runs (median reported), 3 independent coarse
profile runs (arithmetic mean reported; all rounds saved). A separate detailed
profile is taken only on the first seed. Coarse and detailed times are never
added together. All processes are sequential, pinned to logical CPU 2.
Method order rotates by input group. No compilation/testing runs concurrently
with formal timing. Source and binary hashes are frozen in each manifest.

Stress sweep: almost_unary, Fibonacci and 1% perturbed near_periodic (sigma 2,8,52),
n = 2^18,2^21, seed 171200, one parent each. Fixed deterministic families are
single instances, not claimed as independent seed averages.

Preserve every raw record, every repeat and every profile round. Flag total or
crossing max/min > 1.25. No automatic exclusions, retries for speed, or selection
of faster batches. Record system-wide CPU activity over each invocation.
No guarantee is claimed that every input will be faster.

Every paired input must have identical input hash, actual output K, output
checksum, factors, boundary/window counts, stored crossing witnesses and
propagated witnesses. At n=2^24 a separate seed 171300 also compares complete
indicator bitvectors for all seven sigmas, using 00,11,sieve4.

The mutually exclusive backend phases are reset, doubled text, coverage init,
SA, post-SA parsing, bucket init, crossing (including reporter), propagation,
finish and release. Residual = backend wrapper minus those phases, and is not
attributed to crossing. Detailed left/right/fallback are nested in crossing.

Work counters distinguish bounded scalar character comparisons from exact
packed certificate loads. Certificate loads count candidate queries, not fixed
anchor preparation. They are not a count of byte comparisons or physical memory
transactions. Rejected candidates + exact candidates = visited sieve candidates.
Fallback bypasses the remaining sieve; therefore candidates exclude fallback
table candidates. Logical table-entry counters may be upper bounds on early stop.

Units in analysis: milliseconds per parent (samples divided out). Per-output
microseconds are additionally provided using the actual K, not n.

## Proof obligations

For each valid candidate let x,y be its exact LP and LS. Since x+y>=p and
p>=2q-1 imply x>=q or y>=q, failure of both q-byte block tests safely rejects
the candidate. Choose q=2 for 3<=p<7, q=4 for p>=7, and no sieve for p<3.
Keep the legacy LP_text initial-Z-box overflow guard; on overflow use the exact
old table path before emitting any left witness. Keep budget exhaustion and
fallback restart position unchanged, preserving witness order and early stop.

There are O(a+b) candidates, at most two constant-sized loads per candidate,
at most 8(a+b) bounded direct character comparisons and at most one linear
fallback per boundary. Scratch is O(a+b), unchanged. For the LZ windows,
a_i<=2*previous_phrase+current_phrase and b_i=current_phrase, hence the sum of
window lengths is <=4N for N=2n+1. The crossing matching/enumeration core stays
O(N). Reporter/coverage and propagation retain their original complexity and
exact ordered witness stream; they are not asserted to be O(1) per witness.

Historical basis for the unchanged LP/LS crossing formulation:
[Main and Lorentz (1984)](https://doi.org/10.1016/0196-6774(84)90021-X).
The short-block sieve is a local design; no literature novelty is claimed.
