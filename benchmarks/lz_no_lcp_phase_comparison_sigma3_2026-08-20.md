# No-LCP LZ Master: segmented benchmark

Run across 2026-08-20--21 on branch `codex/no-lcp-lz-profile`.

## Protocol

- Alphabet size: sigma = 3
- Seed/sequence identifier: 104729
- Fixed-output streamed benchmark: `K = n`
- Duval generation and prepared-parent counting excluded from method time
- Every accepted rotation is materialized as a complete string and consumed by
  the checksum, then released
- Methods consume the same Duval sequence from its beginning and stop after K
  outputs
- `master` uses SA + PLCP + LCP + the established LZ factor postprocessing
- `master-no-lcp` uses SA + PSV/NSV phrase candidates and performs direct LCEs
  only at actual LZ phrase boundaries

## Formal method time (profiling disabled)

| n = K | prepared words | established Master | no-LCP Master | reduction |
|---:|---:|---:|---:|---:|
| 4,096 | 866 | 1.374201 s | 1.079792 s | 21.424% |
| 16,384 | 3,051 | 23.334778 s | 19.445265 s | 16.668% |
| 65,536 | 10,846 | 304.807524 s | 251.501945 s | 17.488% |

Every established/no-LCP/profiled run at a given point produced the same
checksum and consumed the same number of Lyndon words.

## Segmented result at n = K = 65,536

| Phase | established Master | no-LCP Master | no-LCP share |
|---|---:|---:|---:|
| SA construction | 82.754685 s | 80.771658 s | 33.066% |
| PLCP construction | 31.814637 s | 0 s | 0% |
| LCP construction | 6.050330 s | 0 s | 0% |
| LZ factor postprocessing | 34.836744 s | 16.047258 s | 6.569% |
| LZ crossing repetitions | 123.899273 s | 124.346685 s | 50.905% |
| LZ propagation | 11.516990 s | 11.605673 s | 4.751% |
| Rotation scan | 1.167533 s | 1.137563 s | 0.466% |
| Output materialization | 0.752893 s | 0.707462 s | 0.290% |
| Unclassified/profile overhead | 5.554006 s | 7.464561 s | 3.056% |

The suffix/LZ parsing subtotal fell from 155.456397 s to 96.818916 s, a
37.720% reduction.  Crossing time stayed effectively unchanged (+0.36%), so
the next dominant target is the factor-boundary crossing search rather than
output generation.

## Correctness checks

- Exhaustive ternary strings through length 8: identical greedy LZ factor
  boundaries; each selected source independently verified as a valid previous
  occurrence.
- Exhaustive binary words through length 10: no-LCP rotation indicators match
  brute-force KMP.
- Random and periodic differential inputs: no-LCP indicators match brute force.
- Full test executable: 76/76 tests passed.

Raw nanosecond data for all twelve runs is in
`lz_no_lcp_phase_comparison_sigma3_2026-08-20.csv`.
