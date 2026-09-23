# PFP-LZ77 evaluation for the LZ Master workload

## Conclusion

PFP-LZ77 is not faster for the per-word `word + word + '$'` parsing workload.
Across text lengths 1,025 through 4,194,305, the complete official PFP pipeline
was 7.1x to 2,108.9x slower than the current in-memory no-LCP parser.  The gap
shrinks as the text grows, but no crossover was observed.

This does not contradict the ALENEX 2023 result. PFP-LZ77 is intended for very
large, highly repetitive text collections where the prefix-free parse is much
smaller than the text and memory scalability matters. LZ Master instead parses
many independent `ww$` strings. Reusing one global PFP across those strings is
not semantics-preserving because previous occurrences could cross word
boundaries.

## Implementations

- Native: current `SA_parsing_no_lcp`, in process.
- PFP: upstream `AaronHong1024/PFP_LZ77` commit
  `2ff78dce9abfc8e98d6220227c76c081c96a53f5`.
- PFP parameters: window `w=10`, modulus `p=100`.
- Inputs: a deterministic ternary word, doubled and terminated by `$`.
- Cases: pseudorandom ternary words and highly periodic ternary words.
- Five fresh-process repetitions through n=131,072; three at larger points.
- Tables report medians.

The upstream Windows build required local compatibility fixes in the ignored
external checkout: a no-op malloc counter, MinGW guards for Unix-only headers,
binary-mode reading of PFP files, and disabling gzip/FASTA support in the
Big-BWT parser. None of the algorithmic code was changed.

## Results

| case | word n | parsed length | native no-LCP | full PFP | PFP/native | factors |
|---|---:|---:|---:|---:|---:|---:|
| random | 512 | 1,025 | 0.042 ms | 69.814 ms | 1660.6x | 115 |
| random | 2,048 | 4,097 | 0.235 ms | 74.431 ms | 316.3x | 353 |
| random | 8,192 | 16,385 | 0.983 ms | 102.066 ms | 103.8x | 1,156 |
| random | 32,768 | 65,537 | 3.531 ms | 132.494 ms | 37.5x | 3,881 |
| random | 131,072 | 262,145 | 14.066 ms | 217.503 ms | 15.5x | 13,500 |
| random | 524,288 | 1,048,577 | 74.591 ms | 611.772 ms | 8.2x | 47,651 |
| random | 2,097,152 | 4,194,305 | 369.436 ms | 2,627.915 ms | 7.1x | 170,718 |
| periodic | 512 | 1,025 | 0.039 ms | 83.101 ms | 2108.9x | 9 |
| periodic | 2,048 | 4,097 | 0.240 ms | 93.147 ms | 387.7x | 9 |
| periodic | 8,192 | 16,385 | 0.790 ms | 105.495 ms | 133.6x | 9 |
| periodic | 32,768 | 65,537 | 2.364 ms | 135.257 ms | 57.2x | 9 |
| periodic | 131,072 | 262,145 | 10.524 ms | 187.362 ms | 17.8x | 9 |
| periodic | 524,288 | 1,048,577 | 39.296 ms | 426.239 ms | 10.8x | 9 |
| periodic | 2,097,152 | 4,194,305 | 163.746 ms | 1,355.986 ms | 8.3x | 9 |

For every row, native and PFP produced the same factor count. The output factor
count is only a differential check; correctness remains covered by the native
parser tests and by reconstruction/source validation.

## Interpretation

The full PFP cost is:

```text
Big-BWT prefix-free parsing + PFP support structures + LZ77 construction
```

At parsed length 4,194,305:

- Random: native 369.436 ms; PFP preprocessing 305.478 ms; PFP LZ stage
  2,328.954 ms; total 2,627.915 ms.
- Periodic: native 163.746 ms; PFP preprocessing 218.493 ms; PFP LZ stage
  1,133.129 ms; total 1,355.986 ms.

Thus removing process startup and even pretending PFP preprocessing were free
would not make the current PFP implementation faster at the largest measured
point. Its likely benefit here would be memory scalability for a single huge
text, not per-word latency.
