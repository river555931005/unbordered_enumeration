# Crossing optimization: complete 2^3 factorial, no SIMD

Branch: `codex/crossing-period-coverage-factorial`. Pre-existing dirty files and
all historical result archives are preserved. Auto selection is unchanged.

## Factors and controls

Three *optimization* factors, not three measurement modes:

- A: cap left-crossing candidate periods at floor(word_length/2).
- B: independently cap right-crossing candidate periods at the same limit.
- C: replace immediate successor-skipping coverage with signed int64 difference
  endpoints and a prefix scan in finish. Keep all repetition witnesses.

Methods are the literal ABC strings 000,001,010,011,100,101,110,111 plus `base`,
the existing AB-stack backend in the same executable. 000 is the refactored
experimental pipeline with all factors off. Its difference from base measures
refactoring/template/instruction-layout effects, not an optimization factor.
The old backend is not rebuilt into its historical executable, and old measured
binaries/results are not overwritten. New code is opt-in only.

All eight combinations use the same KKP3 stack parser and full shared LP/LS
preprocessing. No workspace-reuse/fusion factor is silently enabled. No new
SIMD intrinsics, ISA flags or hand-vectorized code are introduced; ordinary
compiler optimization uses the existing Release flags.

## Correctness

For left length a, period is a-i (special i=0 included); A begins candidate
enumeration at max(0,a-P), P=floor(n/2). For right length b, period is i+1,
with a separate period-b candidate; B examines only min(b,P) periods.
The existing store already discards larger periods before bucket insertion.
Translation preserves period, so discarded candidates cannot become relevant
through propagation. LP/LS tables remain full-sized: their recurrences are not
truncated. Relevant witness order remains unchanged.

C uses exactly the same clipped interval [start+p,end-p+1] and representative
centers as immediate coverage. A difference increment at L and decrement at
R+1 yields the same interval union after prefix summation. Index and overlap
arithmetic use int64 endpoints/counts where needed; the admitted doubled-text
and bucket lengths stay inside int32 limits. Full witness buckets are retained
for propagation, regardless of whether an interval was already covered.

C deliberately does not stop when all rotations become covered. Primitive
parents have at least one unbordered conjugate, so the old stop condition is
never reached on this timed workload. Correctness tests also include nonprimitive
periodic words where immediate and deferred work counts can legitimately differ.
No performance guarantee for such words is inferred from random parents.

## Measurements

Formal grid: sigma 2,3,4,8,16,26,52; n=2^20,2^22,2^24; seeds
20261015,20365744,20470473; nine methods. Total 567 method/seed cells.
Method order is deterministically shuffled for every point and seed. Every
method is a fresh process pinned to core 2, with one warm-up and three
uninstrumented timed passes (median). Every pass generates the same primitive
parent, canonicalizes it to a Lyndon word, computes the full indicator, and
scans/hashes every accepted rotation. Generation and input destruction are timed.

Budget is 262144 symbols with at least one parent; all formal n exceed the
budget, so each seed is one independent parent repeatedly timed. Three seeds
are three different inputs, not millions of independent samples. Accepted
rotations are actual implicit outputs, never copied length-n strings.

Two separate kinds of profiling pass run:

1. Coarse: whole backend; setup, SA, post-SA, bucket initialization, crossing,
   propagation, finish and release. Crossing further encloses the four KMP/Z
   scans and the two candidate/report loops, using coarse function/loop timers.
   No per-witness clock reads, but integer operation counters are enabled.
2. Detailed diagnostic: only the predeclared first seed (20261015), for every
   method at every (n,sigma). The smoke run showed 2-3x callback-clock overhead;
   the other two seeds therefore retain coarse profiling but do not repeat this
   expensive diagnostic. No seed is selected based on observed winners.
   Same output, with nested clocks for report callbacks,
   bucket insertion and coverage updates. Subtract nested intervals only from
   their own enclosing interval in this SAME pass. Candidate self/report-other
   residuals include clock/bookkeeping overhead and are not a direct measurement
   of uninstrumented machine instructions. Detailed clock perturbation can be
   large; never use this pass as the final speedup denominator.

Counters record candidates examined/skipped, stored crossing/translated witnesses,
valid intervals, successor-find calls/hops, and difference endpoint updates.
This distinguishes eliminated work from changed clock/cache behavior.

Every coarse/detailed/uninstrumented pass must agree on input hash, accepted
output count and checksum. All methods at one point/seed must agree as well.
For these primitive inputs, all eight methods must also agree on stored witnesses,
valid intervals, boundaries and factors. Candidate count plus skipped count must
be invariant across treatments. Same-pass nested timing differences must be
nonnegative; profiling sums are not forced to match a separate direct timer.

## Analysis and delivery

All times use microseconds per actual implicit output word. First normalize
each seed by its own output count, then take arithmetic seed means. Report all
eight combinations and base; no selective replacement of winners. For each
factor, show all four conditional on/off comparisons at fixed other factors.
Report actual before/after/saved time; percentages use that pair's baseline.
Main effects average the four conditional differences. Two-factor interactions
are explicitly T11-T10-T01+T00 at each level of the third factor. The three-way
contrast is T111-T110-T101-T011+T100+T010+T001-T000. No arbitrary percentage is
assigned to an interaction contrast.

Per (n,sigma): total/coarse-phase chart plus a coarse-versus-diagnostic crossing
chart. Save raw CSV, seed ranges, operation counts, conditional effects,
interaction contrasts, timing noise, OS peak working set/commit, compiler flags,
source/binary hashes and frozen source snapshot. OS peak memory includes warm-up
and profiling. Frequency/OS background activity are not locked; small effects
must not be declared robust simply because their average is positive.
