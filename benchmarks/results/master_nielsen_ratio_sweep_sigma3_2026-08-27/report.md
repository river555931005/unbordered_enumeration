# Optimized Master versus Nielsen fixed-output sweep

Configuration: sigma=3, seed=104729, n in {16384, 32768, 65536}, and
K/n in {0.25, 0.5, 1, 1.5, 2, 4}. The optimized Master method is
`master-sparse-transitions`.

Each `(n,K)` point was prepared independently. Duval generation and the
calculation of `prepared_words` were outside every method timer. Each method
received one unrecorded fresh-process warm-up followed by five recorded
fresh-process runs; method order was shuffled independently in every repeat.
The table reports the median of those five runs. Plot error bars span the
observed minimum and maximum.

| n | K/n | K | Optimized Master (ms) | Nielsen (ms) | Nielsen / Master |
|---:|---:|---:|---:|---:|---:|
| 16,384 | 0.25 | 4,096 | 4.424 | 40.589 | 9.175x |
| 16,384 | 0.5 | 8,192 | 8.721 | 44.671 | 5.122x |
| 16,384 | 1 | 16,384 | 18.319 | 60.055 | 3.278x |
| 16,384 | 1.5 | 24,576 | 27.239 | 72.687 | 2.668x |
| 16,384 | 2 | 32,768 | 37.412 | 91.941 | 2.458x |
| 16,384 | 4 | 65,536 | 72.808 | 146.021 | 2.006x |
| 32,768 | 0.25 | 8,192 | 16.502 | 145.611 | 8.824x |
| 32,768 | 0.5 | 16,384 | 36.875 | 178.091 | 4.830x |
| 32,768 | 1 | 32,768 | 67.700 | 238.264 | 3.519x |
| 32,768 | 1.5 | 49,152 | 104.039 | 282.409 | 2.714x |
| 32,768 | 2 | 65,536 | 136.791 | 368.786 | 2.696x |
| 32,768 | 4 | 131,072 | 266.518 | 585.990 | 2.199x |
| 65,536 | 0.25 | 16,384 | 67.526 | 380.817 | 5.640x |
| 65,536 | 0.5 | 32,768 | 127.363 | 479.153 | 3.762x |
| 65,536 | 1 | 65,536 | 270.596 | 761.158 | 2.813x |
| 65,536 | 1.5 | 98,304 | 371.102 | 946.737 | 2.551x |
| 65,536 | 2 | 131,072 | 488.562 | 1,190.996 | 2.438x |
| 65,536 | 4 | 262,144 | 975.355 | 2,085.271 | 2.138x |

Optimized Master won all 18 points. Its advantage ranged from 2.006x to
9.175x. No crossover with Nielsen occurred in this grid; the gap narrowed as
K/n increased, but remained 2.006x at the closest measured point.

## Integrity checks

- Release target rebuilt before the run.
- All 78 unit/differential tests passed, including exhaustive binary and
  ternary checks of the sparse-transition backend.
- 180 raw rows and 36 summary rows are present: 18 points x 2 methods x 5
  recorded repeats.
- The executable rejected any run that did not produce exactly K outputs.
- For every point and method, all five repeats had identical
  `words_consumed` and checksum.
- All measured times were non-negative, all word counts were positive and no
  process exceeded the prepared input bound.
- There were no timeouts or failed processes.

Checksums are compared across repeats of the same method, not between methods:
Nielsen generates center-insertion children while Master materializes
unbordered rotations, so the output sets intentionally differ. Both methods
start from the same deterministic Duval parent sequence and stop at exactly K
outputs.

Files: `raw.csv` contains every recorded process, `summary.csv` contains the
five-run statistics, `metadata.json` records the protocol, and `plots/`
contains one chart per fixed n, one chart per fixed K/n ratio, and a combined
overview.

