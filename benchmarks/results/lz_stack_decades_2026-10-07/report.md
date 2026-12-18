# LZ stack decade sweep

Release build, uniform random words, sigma = 3, process pinned to one core. Each cell is the median of three seeds. All six factorial variants produced identical output counts and checksums. Times are microseconds per exact implicit output word.

Compiler target: sizeof(int) = 4 bytes. KKP3 stores SA + PSV + NSV as 32-bit int arrays and reuses the scanned SA prefix as the monotone stack, for approximately 12n bytes of candidate-construction storage.

## Complete implicit-output time

| n | original | linked | stack | linked saving | additional stack saving | total stack saving | winner |
|---:|---:|---:|---:|---:|---:|---:|:---|
| 100 | 1.253310 | 0.945042 | 0.921382 | +0.308268 | +0.023660 | +0.331928 | stack |
| 1,000 | 0.842251 | 0.631834 | 0.630785 | +0.210417 | +0.001049 | +0.211466 | stack |
| 10,000 | 0.826547 | 0.593988 | 0.586070 | +0.232559 | +0.007918 | +0.240477 | stack |
| 100,000 | 0.888414 | 0.675052 | 0.649502 | +0.213362 | +0.025550 | +0.238912 | stack |
| 1,000,000 | 1.344090 | 0.967864 | 0.906805 | +0.376226 | +0.061059 | +0.437285 | stack |

## Post-SA LZ factorization phases

| n | original PLCP/LCP/LPF | linked candidate | linked phrase | linked total | stack candidate | stack phrase | stack total | stack factor saving |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 100 | 0.193409 | 0.031024 | 0.055662 | 0.086686 | 0.035909 | 0.053094 | 0.089002 | +0.104407 |
| 1,000 | 0.111639 | 0.017169 | 0.017569 | 0.034739 | 0.027432 | 0.018975 | 0.046407 | +0.065231 |
| 10,000 | 0.113099 | 0.023197 | 0.011503 | 0.034700 | 0.026217 | 0.011452 | 0.037669 | +0.075430 |
| 100,000 | 0.154683 | 0.067760 | 0.012462 | 0.080223 | 0.042280 | 0.011771 | 0.054051 | +0.100632 |
| 1,000,000 | 0.215401 | 0.139868 | 0.013490 | 0.153358 | 0.055340 | 0.011924 | 0.067264 | +0.148138 |
