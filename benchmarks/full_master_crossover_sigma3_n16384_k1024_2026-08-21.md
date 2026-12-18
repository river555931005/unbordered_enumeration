# Full Master / Nielsen crossover

sigma=3, n=16384, K=1024, seed=104729, prepared words=252. Duval preparation is excluded; each method builds complete rotation indicators for every consumed parent and materializes exactly K full output strings.

One unrecorded warm-up per method; 15 recorded fresh-process runs; method order shuffled independently per repeat.

| method | median (ms) | min (ms) | max (ms) | words |
|---|---:|---:|---:|---:|
| nielsen | 32.141 | 27.683 | 41.870 | 114 |
| master-shared-crossing | 1116.881 | 1032.117 | 1209.250 | 252 |
| master-sparse-transitions | 9.606 | 8.631 | 12.064 | 252 |

Sparse-transition full Master is 3.346x faster than Nielsen and 116.3x faster than the previous optimized full Master.
The two complete Master variants consumed the same parents and produced the same checksum.
