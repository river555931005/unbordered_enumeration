# PFP-LZ77 evaluation for the Master workload

Official PFP-LZ77 pipeline, w=10, p=100, 3 fresh-process repetitions; medians reported.
Inputs are `word + word + '$'`. Native time is the in-process no-LCP parser kernel. PFP total includes required Big-BWT parsing and the PFP-LZ77 process.

| case | n | text length | native no-LCP (ms) | PFP prepare (ms) | PFP LZ wall (ms) | PFP total (ms) | PFP/native | factors native/PFP |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| random | 524288 | 1048577 | 74.5912 | 122.675 | 489.097 | 611.772 | 8.2x | 47651/47651 |
| random | 2097152 | 4194305 | 369.4360 | 305.478 | 2328.954 | 2627.915 | 7.1x | 170718/170718 |
| periodic | 524288 | 1048577 | 39.2960 | 108.317 | 317.579 | 426.239 | 10.8x | 9/9 |
| periodic | 2097152 | 4194305 | 163.7460 | 218.493 | 1133.129 | 1355.986 | 8.3x | 9/9 |

The PFP internal LZ timer excludes prefix-free parsing and process/file overhead; it is retained in summary.csv but is not the replacement cost.
