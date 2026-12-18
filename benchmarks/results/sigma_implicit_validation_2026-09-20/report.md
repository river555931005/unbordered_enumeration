# Independent sigma validation: explicit Nielsen vs implicit LZ

The theory coefficients were frozen from the 2026-09-13 run. This run uses new seeds, staggered batch sizes, and does not refit the curves.

sigmas=[2, 3, 4, 5, 6, 8, 10, 12, 16, 20, 36, 52]; lengths=[32, 48, 64, 96, 128, 160, 192, 256, 384, 512, 768, 1024, 1536, 2048, 3072, 4096]; seeds=[92821, 193939, 389171].
Nielsen materializes and retains complete child strings. Both LZ methods checksum accepted rotation indices without materializing strings.
All 1,728 process-level measurements completed. For every `(sigma,n,seed)`, Original and shared LZ had identical parent counts, output counts, and checksums.
The frozen equations are asymptotic machine models; the all-n error intentionally includes the short-input setup/allocation region, while the `n>=512` column measures their intended range.

Frozen predictions (ns/output):

- Nielsen: `(1.08449468112 + 0.661431422051/sigma^2)*n + 29.6231460876`
- no-LCP + shared: `426.044843281/p_sigma -133.143518586`
- Original LZ: `924.351151425/p_sigma -224.867131908`

| sigma | p_sigma | method | MAPE all n | MAPE n>=512 | RMSE ns | measured/theory median | theory crossing n | measured crossing n |
|---:|---:|---|---:|---:|---:|---:|---:|---:|
| 2 | 0.26778684 | Nielsen explicit | 34.54% | 10.41% | 248.78 | 1.535 | - | - |
| 2 | 0.26778684 | no-LCP + shared implicit | 8.06% | 5.25% | 185.50 | 0.980 | 1142.7 | 1213.4 |
| 2 | 0.26778684 | Original LZ implicit | 6.24% | 3.33% | 304.07 | 1.004 | 2558.2 | 2640.1 |
| 3 | 0.55697984 | Nielsen explicit | 34.77% | 10.11% | 227.66 | 1.434 | - | - |
| 3 | 0.55697984 | no-LCP + shared implicit | 10.80% | 7.40% | 120.26 | 1.081 | 520.0 | 395.0 |
| 3 | 0.55697984 | Original LZ implicit | 9.34% | 4.92% | 222.84 | 1.070 | 1213.4 | 1439.6 |
| 4 | 0.68774801 | Nielsen explicit | 34.88% | 10.25% | 240.19 | 1.439 | - | - |
| 4 | 0.68774801 | no-LCP + shared implicit | 11.43% | 7.90% | 96.03 | 1.125 | 405.7 | 152.2 |
| 4 | 0.68774801 | Original LZ implicit | 6.74% | 2.98% | 142.14 | 1.007 | 967.8 | 896.9 |
| 5 | 0.76006452 | Nielsen explicit | 33.91% | 7.90% | 221.16 | 1.459 | - | - |
| 5 | 0.76006452 | no-LCP + shared implicit | 9.74% | 6.65% | 73.18 | 1.083 | 358.0 | 94.6 |
| 5 | 0.76006452 | Original LZ implicit | 7.72% | 4.66% | 134.40 | 0.985 | 865.6 | 827.0 |
| 6 | 0.80557709 | Nielsen explicit | 33.72% | 9.24% | 200.54 | 1.399 | - | - |
| 6 | 0.80557709 | no-LCP + shared implicit | 10.30% | 6.70% | 69.36 | 1.040 | 332.0 | 118.4 |
| 6 | 0.80557709 | Original LZ implicit | 9.92% | 7.60% | 148.68 | 0.994 | 809.7 | 750.5 |
| 8 | 0.85937882 | Nielsen explicit | 34.44% | 10.27% | 216.60 | 1.424 | - | - |
| 8 | 0.85937882 | no-LCP + shared implicit | 9.41% | 6.60% | 60.19 | 0.994 | 304.1 | 99.0 |
| 8 | 0.85937882 | Original LZ implicit | 9.84% | 8.86% | 129.54 | 1.000 | 750.0 | 615.4 |
| 10 | 0.89000100 | Nielsen explicit | 33.39% | 8.23% | 195.17 | 1.399 | - | - |
| 10 | 0.89000100 | no-LCP + shared implicit | 9.14% | 5.30% | 54.62 | 1.007 | 289.6 | 84.6 |
| 10 | 0.89000100 | Original LZ implicit | 12.34% | 11.52% | 117.61 | 0.925 | 718.6 | 568.2 |
| 12 | 0.90972256 | Nielsen explicit | 33.89% | 8.37% | 216.91 | 1.506 | - | - |
| 12 | 0.90972256 | no-LCP + shared implicit | 9.21% | 6.07% | 46.83 | 0.997 | 280.6 | 66.2 |
| 12 | 0.90972256 | Original LZ implicit | 12.83% | 13.50% | 133.82 | 0.922 | 699.3 | 548.3 |
| 16 | 0.93359381 | Nielsen explicit | 33.66% | 8.94% | 208.29 | 1.491 | - | - |
| 16 | 0.93359381 | no-LCP + shared implicit | 9.78% | 6.89% | 43.59 | 0.988 | 270.1 | 63.6 |
| 16 | 0.93359381 | Original LZ implicit | 10.68% | 11.43% | 110.38 | 0.972 | 676.7 | 488.0 |
| 20 | 0.94750002 | Nielsen explicit | 33.51% | 8.53% | 203.49 | 1.411 | - | - |
| 20 | 0.94750002 | no-LCP + shared implicit | 9.79% | 8.26% | 42.61 | 0.968 | 264.1 | 62.0 |
| 20 | 0.94750002 | Original LZ implicit | 10.88% | 9.88% | 113.65 | 0.982 | 663.9 | 607.0 |
| 36 | 0.97145062 | Nielsen explicit | 34.09% | 9.82% | 208.81 | 1.451 | - | - |
| 36 | 0.97145062 | no-LCP + shared implicit | 10.64% | 7.89% | 39.11 | 0.924 | 254.2 | 59.5 |
| 36 | 0.97145062 | Original LZ implicit | 9.55% | 5.26% | 108.09 | 1.073 | 642.4 | 613.5 |
| 52 | 0.98039941 | Nielsen explicit | 34.19% | 10.13% | 207.15 | 1.443 | - | - |
| 52 | 0.98039941 | no-LCP + shared implicit | 11.99% | 10.43% | 40.16 | 0.936 | 250.6 | 62.4 |
| 52 | 0.98039941 | Original LZ implicit | 8.48% | 3.21% | 96.99 | 1.065 | 634.6 | 638.0 |
