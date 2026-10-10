# KKP3 stack versus reverse deletion

Release build, deterministic uniform random words, seven alternating-order repetitions; each point is the median.  Fits use word lengths 4096 through 65536.

For candidate construction and parser totals, `m = 2n + 1` is the parsed doubled-text length and the fitted form is `T = a m + b` ns per call.  For complete Master, the form is `T = a n + b` ns per input word.

| sigma | method | candidate `a, b, R2` | parser `a, b, R2` | Master `a, b, R2` |
|---:|:---|:---|:---|:---|
| 2 | reverse | 12.972, 26141, 0.985 | 46.226, 122149, 0.998 | 358.008, 518419, 0.998 |
| 2 | stack | 9.099, 24108, 0.995 | 41.253, 87342, 0.999 | 350.946, 368877, 0.999 |
| 3 | reverse | 13.681, -12348, 0.998 | 50.091, 91935, 0.999 | 352.878, 322678, 0.999 |
| 3 | stack | 9.179, 12516, 0.998 | 44.376, 45818, 1.000 | 345.100, 215203, 1.000 |
| 4 | reverse | 14.782, -11463, 0.996 | 52.292, 148083, 0.985 | 328.957, 417218, 0.998 |
| 4 | stack | 8.574, 35912, 0.991 | 45.832, 79694, 0.999 | 316.552, 251842, 0.999 |
| 26 | reverse | 13.043, 2197, 0.996 | 58.654, 60108, 0.999 | 252.255, 289433, 0.999 |
| 26 | stack | 8.539, 24881, 0.997 | 55.830, 33838, 1.000 | 243.181, 290217, 0.999 |

Memory for candidate construction (32-bit integer arrays): reverse deletion keeps SA + ISA + previous + next + PSV + NSV = `24n` bytes; KKP3 keeps SA + PSV + NSV and overwrites the scanned SA prefix as its stack = `12n` bytes.

Raw medians are in `raw.csv`; all fitted coefficients and intercepts are in `fits.csv`.
