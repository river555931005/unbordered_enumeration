# Large-n implicit-output benchmark

Uniform random Lyndon representatives, sigma = 3.  Each process is pinned to one core. Every cell is the median of three independent seeds; inside each seed the three methods run in rotating order and the reported duration is the median of three or five repeats.

An implicit output is one accepted rotation represented by the parent word plus its indicator bit.  Rotation strings are not materialized.  Time includes generation of the complete indicator and scanning it, and is divided by the exact number of accepted rotations.

| n | original LZ (us/output) | no-LCP reverse (us/output) | no-LCP stack (us/output) | stack vs reverse | stack vs original |
|---:|---:|---:|---:|---:|---:|
| 65,536 | 0.917 | 0.653 | 0.645 | 1.1% | 29.6% |
| 131,072 | 0.855 | 0.642 | 0.598 | 6.8% | 30.1% |
| 262,144 | 0.824 | 0.618 | 0.593 | 4.2% | 28.1% |
| 524,288 | 0.889 | 0.703 | 0.634 | 9.8% | 28.7% |
| 1,048,576 | 1.102 | 0.763 | 0.785 | -2.8% | 28.8% |
| 2,097,152 | 1.216 | 0.959 | 0.856 | 10.8% | 29.7% |
| 4,194,304 | 1.195 | 0.963 | 0.857 | 11.0% | 28.3% |

All three implementations produced identical output counts and checksums in every run.  `raw.csv` contains each seed and `summary.csv` contains the cross-seed medians.
