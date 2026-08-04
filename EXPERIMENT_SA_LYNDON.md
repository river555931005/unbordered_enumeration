# Suffix-array and Lyndon-tree backend experiment

## Scope

This branch keeps the original `libsais -> s-factorization -> Main/Lorentz`
path as the default and adds three explicitly selectable experimental paths:

- `libsais` with a reusable context;
- `libdivsufsort` followed by Kasai LCP construction;
- an implicit Lyndon-tree runs finder with direct LCE scans.

The Lyndon implementation follows the construction in Bannai et al.:
right-to-left stack merging implicitly constructs the Lyndon forest and records
the longest Lyndon word at every position under each of the two inverse alphabet
orders. Each candidate period is extended left and right, and a maximal run is
reported when its total length is at least twice the period and the candidate is
the leftmost L-root. This bypasses both suffix-array parsing and copying runs from
earlier s-factors.

The paper obtains linear time by using ISA comparisons and constant-time LCE.
This branch instead compares the short factors and performs LCE directly. That
choice is intentional for the target `n <= 18`: it avoids building several global
indexes, but its worst-case bound is quadratic and it must not replace the long
input path without a linear-time LCE structure.

References:

- H. Bannai et al., [The Runs Theorem](https://arxiv.org/abs/1406.0263),
  Sections 4.1 and 4.2.
- [libsais official repository](https://github.com/IlyaGrebnov/libsais).
- [libdivsufsort official repository](https://github.com/y-256/libdivsufsort).

## Correctness checks

- All binary strings through length 10: 2,046 words.
- All ternary strings through length 7: 3,279 words.
- For every word, both SA backends produced identical SA/LCP arrays and all runs
  backends produced exactly the same bordered/unbordered indicator as checking
  every rotation with KMP.
- Full `sigma=2, n<=18` enumeration: all backends produced 140,986 unbordered
  words.

## Measurements

Windows, Clang 19.1.4, existing project `-O3` configuration. Times are medians;
all compared outputs had matching counts and checksums.

### Short SA construction, 10,000 inputs of length 37 (`word + word + '$'`)

| alphabet | libsais | reusable context | libdivsufsort + Kasai |
|---:|---:|---:|---:|
| 2 | 103.814 ms | 109.267 ms | 5,683.451 ms |

The reusable context did not reduce this workload, and libdivsufsort was 54.7x
slower than libsais. On longer random inputs the gap narrowed but did not reverse:
libdivsufsort was 3.14x slower at word length 1,000 and 1.25x slower at word
length 100,000.

### Complete runs-to-indicator path, 10,000 sampled primitive words of length 18

| alphabet | original libsais | libdivsufsort | Lyndon tree | Lyndon speedup |
|---:|---:|---:|---:|---:|
| 2 | 307.112 ms | 5,739.370 ms | 63.582 ms | 4.83x |
| 4 | 311.216 ms | 5,780.129 ms | 55.476 ms | 5.61x |
| 16 | 270.715 ms | 6,005.412 ms | 43.033 ms | 6.29x |

### Full binary enumeration

| maximum length | original libsais | Lyndon tree | Nielsen | Lyndon vs original | Lyndon vs Nielsen |
|---:|---:|---:|---:|---:|---:|
| 16 | 218.398 ms | 46.457 ms | 3.930 ms | 4.70x faster | 11.82x slower |
| 18 | 856.974 ms | 197.732 ms | 17.294 ms | 4.33x faster | 11.43x slower |

The exact n=18 figures varied with system load (an earlier run measured 158.001
ms for Lyndon and 936.682 ms for original), but the conclusion remained the same:
the Lyndon path is substantially faster than the original SA/LZ path, yet does
not meet the separate goal of beating Nielsen for `sigma=2, n<=18`.

## Conclusion

- Keep libsais as the suffix-array library. Neither libdivsufsort nor reusable
  libsais context improves the short-input constant.
- The Lyndon path is the successful algorithmic experiment: it removes SA and
  s-factorization overhead and gains roughly 4.3x to 6.3x at length 18.
- Do not make the direct-LCE implementation the unconditional long-input default.
  A practical hybrid can select it only for short strings, while the existing
  linear-time-oriented path handles longer strings.
- This experiment alone is not enough to beat Nielsen. Reaching that target still
  requires a more specialized short-word representation, such as the separate
  bit-parallel border-correlation path.
