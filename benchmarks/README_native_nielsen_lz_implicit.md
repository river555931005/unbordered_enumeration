# Native Nielsen explicit / implicit LZ benchmark

This benchmark answers a specific output-model question:

* `nielsen` uses native Nielsen center insertion and materializes every child
  as a complete string.
* `master_shared` computes the complete no-LCP + shared-boundary-crossing
  indicator and records accepted rotations only by index/checksum.
* `master_original` uses the LZ Master implementation from commit `6195eca`
  and also records accepted rotations without materializing them.

The reported denominator is the number of length-`n` words produced by that
method.  Preparation and random-parent sampling are outside the timer.  The
Nielsen and LZ tasks use their native input shape: an unbordered length
`n-2` parent for the even Nielsen expansion, and a primitive length-`n`
Lyndon parent for the LZ rotation enumeration.

## Coefficient prediction before measurement

For ternary words, the earlier machine fits were

```text
Nielsen native explicit:       t_N(n) = 0.903351 n + 280.3 ns/output
shared LZ, reusable scratch:   t_S(n) = 593.5 ns/output
Original LZ Master:             t_O(n) = 1803.2358 ns/output
```

Therefore the predicted intersections are

```text
n_S = (593.5 - 280.3) / 0.903351       = 346.7
n_O = (1803.2358 - 280.3) / 0.903351  = 1685.9
```

These are interpolation predictions.  The runner fits fresh coefficients
from the measured rows and reports the measured discrete points as well.

## Build and run

Build the working-tree executable:

```text
cmake --build build-win --target nielsen_native_lz_implicit
```

Build the Original executable from `6195eca`:

```text
powershell -ExecutionPolicy Bypass -File benchmarks/build_native_nielsen_lz_implicit_original.ps1
```

Run the crossover sweep:

```text
python benchmarks/run_native_nielsen_lz_implicit.py
```

The default lengths are dense around both predicted intersections:

```text
256 320 384 448 512 768 1024 1280 1536 1664 1792 2048 2560 3072 4096
```

Raw rows are written to `benchmarks/native_nielsen_lz_implicit_raw.csv`; the
fitted report is written to `benchmarks/native_nielsen_lz_implicit_report.md`.
Use more seeds or `--samples` when the fitted crossing moves materially between
runs.  The benchmark intentionally does not materialize LZ outputs; enabling
that would answer the separate all-explicit-output question.
