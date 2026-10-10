# Two main LZ Master optimizations

sigma=3, K=n, seed=104729, 5 fresh-process repeats; entries are medians.
Formal totals are unprofiled. Phase measurements come from separate profiled processes.

| n | A original (ms) | B no-LCP (ms) | C shared (ms) | A-B | % of A | B-C | % of B | A-C | % of A |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 2048 | 316.558 | 285.060 | 234.337 | 31.498 | 9.95% | 50.723 | 17.79% | 82.221 | 25.97% |
| 4096 | 955.585 | 827.022 | 701.794 | 128.563 | 13.45% | 125.228 | 15.14% | 253.791 | 26.56% |
| 8192 | 3242.481 | 2893.713 | 2281.553 | 348.768 | 10.76% | 612.160 | 21.15% | 960.928 | 29.64% |

| n | original parse (ms) | no-LCP parse (ms) | saved | parse reduction | separate crossing (ms) | shared crossing (ms) | saved | crossing reduction |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 2048 | 90.269 | 61.596 | 28.673 | 31.76% | 155.126 | 122.369 | 32.757 | 21.12% |
| 4096 | 292.280 | 185.309 | 106.970 | 36.60% | 528.893 | 387.278 | 141.614 | 26.78% |
| 8192 | 1066.128 | 616.207 | 449.921 | 42.20% | 1881.245 | 1407.857 | 473.388 | 25.16% |

A-B isolates the no-LCP parser. B-C isolates shared crossing. A-C is the combined reduction.
