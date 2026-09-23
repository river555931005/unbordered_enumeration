# PFP-LZ77 evaluation for the Master workload

Official PFP-LZ77 pipeline, w=10, p=100, 5 fresh-process repetitions; medians reported.
Inputs are `word + word + '$'`. Native time is the in-process no-LCP parser kernel. PFP total includes required Big-BWT parsing and the PFP-LZ77 process.

| case | n | text length | native no-LCP (ms) | PFP prepare (ms) | PFP LZ wall (ms) | PFP total (ms) | PFP/native | factors native/PFP |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| random | 512 | 1025 | 0.0420 | 36.182 | 33.633 | 69.814 | 1660.6x | 115/115 |
| random | 2048 | 4097 | 0.2353 | 36.821 | 36.005 | 74.431 | 316.3x | 353/353 |
| random | 8192 | 16385 | 0.9831 | 60.270 | 43.105 | 102.066 | 103.8x | 1156/1156 |
| random | 32768 | 65537 | 3.5309 | 66.515 | 64.830 | 132.494 | 37.5x | 3881/3881 |
| random | 131072 | 262145 | 14.0663 | 77.226 | 139.833 | 217.503 | 15.5x | 13500/13500 |
| periodic | 512 | 1025 | 0.0394 | 42.358 | 40.743 | 83.101 | 2108.9x | 9/9 |
| periodic | 2048 | 4097 | 0.2403 | 46.768 | 43.796 | 93.147 | 387.7x | 9/9 |
| periodic | 8192 | 16385 | 0.7898 | 58.775 | 44.282 | 105.495 | 133.6x | 9/9 |
| periodic | 32768 | 65537 | 2.3638 | 77.339 | 57.474 | 135.257 | 57.2x | 9/9 |
| periodic | 131072 | 262145 | 10.5238 | 79.282 | 107.301 | 187.362 | 17.8x | 9/9 |

The PFP internal LZ timer excludes prefix-free parsing and process/file overhead; it is retained in summary.csv but is not the replacement cost.
