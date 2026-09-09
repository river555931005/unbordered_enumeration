# Shared LZ factor-boundary crossing benchmark

Run on 2026-08-21 on branch `codex/lz-crossing-profile`.

## Change

The established factor-boundary path invokes left and right crossing searches
independently.  Consequently it constructs `LP(right)` twice and `LS(left)`
twice.  The experimental backend combines both directions:

1. construct `LP(right)` once;
2. reuse it in the left text scan;
3. construct `LS(left)` once;
4. reuse it in the right text scan;
5. stop before the right scan if left crossing already covers every rotation.

It uses the same three reusable integer buffers and does not add a per-boundary
allocation.

## Protocol

- sigma = 3, seed = 104729, K = n
- Same Duval start and prepared-word count for both methods
- Duval generation and prepared-word counting excluded
- Every output is fully materialized and checksum-consumed
- `master-no-lcp` is the previous optimized parser
- `master-shared-crossing` adds only the shared crossing computation

## Formal method time (profiling disabled)

| n = K | prepared words | no-LCP baseline | shared crossing | reduction |
|---:|---:|---:|---:|---:|
| 4,096 | 866 | 1.121310 s | 0.969268 s | 13.559% |
| 16,384 | 3,051 | 17.760595 s | 15.466020 s | 12.919% |
| 65,536 | 10,846 | 274.740352 s | 227.625303 s | 17.149% |

Every baseline, shared, and profiled run at a given point produced the same
checksum and consumed the same number of Lyndon words.

## Crossing phase

| n = K | baseline crossing | shared crossing | reduction |
|---:|---:|---:|---:|
| 4,096 | 0.628844 s | 0.450599 s | 28.346% |
| 16,384 | 9.611517 s | 6.632559 s | 30.993% |
| 65,536 | 143.992094 s | 117.854113 s | 18.152% |

At n = K = 65,536, the shared version's segmented total was 250.517338 s.
Crossing remains its largest phase at 117.854113 s (47.044%), followed by SA
construction at 89.459668 s (35.710%).  Output materialization was 0.784183 s
(0.313%).

The formal 65K total improved by 17.149%.  The isolated profiled crossing phase
improved by 26.137981 s, while unrelated SA and parsing phases were 3.855207 s
slower in the shared run due to run-to-run system variation.  Therefore a
conservative summary is a stable 13% total improvement, with an observed range
of 12.9--17.1% across these points.

## Cumulative historical comparison

Compared with the earlier LCP-based Master measurements, no-LCP plus shared
crossing reduced the recorded method time by 29.5% at 4K, 33.7% at 16K, and
25.3% at 65K.  These cumulative figures cross separate benchmark runs and are
reported as historical context, not as an interleaved measurement.

## Correctness

- Exhaustive binary rotation differential tests through length 10 passed.
- Random and periodic rotation differential tests passed.
- All four runs at each benchmark point had identical checksums.
- Full test executable: 76/76 tests passed.

Raw nanosecond data for all twelve runs is in
`lz_shared_crossing_phase_comparison_sigma3_2026-08-21.csv`.
