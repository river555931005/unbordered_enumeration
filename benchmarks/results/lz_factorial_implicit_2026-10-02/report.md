# Complete LZ optimization factorial benchmark

Uniform random Lyndon representatives; time is complete indicator construction plus indicator scan, divided by the exact number of implicit output words.  Every cell is the median of three independent seeds.  All six variants produced identical output counts and checksums in every run.

## Time per implicit output at n = 262,144

| sigma | 00 | 0B | A0 linked | AB linked | A0 stack | AB stack |
|---:|---:|---:|---:|---:|---:|---:|
| 2 | 1.882 | 1.471 | 1.808 | 1.435 | 1.618 | 1.329 |
| 3 | 0.878 | 0.692 | 0.802 | 0.650 | 0.813 | 0.640 |
| 4 | 0.702 | 0.547 | 0.604 | 0.465 | 0.587 | 0.460 |
| 26 | 0.367 | 0.314 | 0.341 | 0.293 | 0.311 | 0.279 |

Values are microseconds per implicit output.

## Factor effects at n = 262,144

| sigma | A implementation | A saving when B=0 | A saving when B=1 | B saving when A=0 | B saving when A=1 | combined saving | interaction/00 |
|---:|:---|---:|---:|---:|---:|---:|---:|
| 2 | linked | 3.9% | 2.5% | 21.8% | 20.7% | 23.8% | +2.0% |
| 2 | stack | 14.0% | 9.7% | 21.8% | 17.8% | 29.4% | +6.5% |
| 3 | linked | 8.7% | 6.0% | 21.2% | 18.9% | 25.9% | +3.9% |
| 3 | stack | 7.4% | 7.4% | 21.2% | 21.2% | 27.0% | +1.6% |
| 4 | linked | 13.8% | 15.0% | 22.0% | 23.1% | 33.7% | +2.1% |
| 4 | stack | 16.3% | 15.9% | 22.0% | 21.6% | 34.4% | +3.9% |
| 26 | linked | 7.0% | 6.9% | 14.3% | 14.2% | 20.2% | +1.1% |
| 26 | stack | 15.3% | 11.1% | 14.3% | 10.1% | 23.8% | +5.8% |

A negative interaction means the combined elapsed-time saving is larger than the sum predicted by the two isolated changes; positive means their savings overlap.

## Phase reductions at n = 262,144

| sigma | linked post-SA factorization saving | stack post-SA factorization saving | B crossing saving at 00 | B crossing saving after linked A | stack candidate saving vs linked |
|---:|---:|---:|---:|---:|---:|
| 2 | 50.2% | 68.5% | 34.4% | 32.7% | 41.8% |
| 3 | 52.2% | 65.1% | 37.2% | 31.3% | 33.5% |
| 4 | 42.8% | 65.7% | 24.6% | 34.9% | 45.1% |
| 26 | 37.9% | 57.3% | 36.8% | 39.1% | 39.0% |
