# Complete enumeration with uniform first-mismatch certificates

The experiment enumerates all unbordered words of **exactly** length n.
`UniformUnborderedEnumerator` in `src/uniform_enumeration.h` owns the complete
Duval traversal and all intermediate expanded states. Only length-n roots emit
records. It uses O(n²) certificate storage and no SA, LZ, runs, hashes, or
short/middle/long backend selection in the algorithm. Benchmark validation
hashes are consumers of output and are not algorithmic dependencies.

Each certificate stores cut, border length, circular start, first mismatch, and
the next bucket-list index. Counts per cut maintain the packed indicator in
both directions. Suffix changes detach affected buckets, reuse the unchanged
matched prefix, rescan, and reinsert. Doubled character storage removes modulo
from comparisons; precomputed certificate coordinates remove division from
updates. Both change only constants, and retain the proposed analysis.

## Build and correctness

```text
cmake -S . -B build-win -DCMAKE_BUILD_TYPE=Release
cmake --build build-win --target uniform_full_enumeration test_all -j 4
ctest --test-dir build-win --output-on-failure
```

The first build needs the existing pinned libsais and GoogleTest dependencies.
The new algorithm itself is header-only and has no third-party dependency.
libsais is linked here exclusively to compare the existing LZ backends.

Use the dependency-free enumerator directly as follows. The views and packed
indicator belong to the enumerator and must be consumed/copied before advancing.

```cpp
UniformUnborderedEnumerator<> state(n, sigma);
do {
    if (state.is_output_parent())
        consume(state.word(), state.indicator());
} while (state.advance());
```

`UniformEnumeration.*` checks 53 complete enumerations, every intermediate
state against KMP, every certificate/bucket/count invariant, full indicators
against both existing LZ backends, and full expanded output sets against Nielsen.
It also checks wrapping and multiple 64-bit indicator words.

## Methods and output model

- `uniform`: new persistent first-mismatch certificates.
- `lz-shared`: existing no-LCP + shared-boundary-crossing backend, the two
  earlier optimizations (`LzNoLcpSharedCrossing`).
- `lz-stack`: existing no-LCP KKP3 stack + shared crossing backend.
- `nielsen`: streamed Nielsen center insertion, with reusable complete buffers.
  It avoids retaining all levels and computes invariant interior equality once
  per parent. This is a stronger baseline than allocating a string per child.
- `uniform-counted`: separately instrumented new method; never used for speed.

With `--sink memory`, every implicit record copies all n characters and all
indicator words (including zero padding); Nielsen copies every explicit word.
An 8 MiB reusable RAM buffer bounds storage. Memory-observation barriers prevent
dead-store elimination. Timings include initialization, generation, intermediate
states, counts, and output copies. Final-buffer hash and correctness assertions
are outside timing; small completed-block sampling is inside. The output models
have different byte volumes and are stated explicitly. Disk I/O is not measured.

`--sink none` is a separately labelled compute-only control, not the primary
comparison. `--warmup 0 --repeats 1` performs exactly one timed complete run.

## Run and reproduce

```text
build-win/uniform_full_enumeration.exe --n 20 --sigma 2 --method uniform --sink memory --repeats 3 --warmup 1
python benchmarks/run_uniform_full_enumeration.py --phase all --budget 10
python benchmarks/analyze_uniform_full_enumeration.py benchmarks/results/uniform_full_2026-10-14
```

An additional output-adapter sensitivity control removes the `noinline`
attribute, retaining the full copies and memory-observation barrier:

```text
cmake --build build-win --target uniform_full_inline -j 4
python benchmarks/run_uniform_inline_control.py
```

It performs five complete timed repeats at each representative (n,sigma) for
both Nielsen and the new method, and checks counts/bytes/digests against the
primary run. The control results are kept separate in `inline_control.jsonl`.

The runner resumes existing JSONL rows without deleting or replacing them.
Use `--out benchmarks/results/uniform_full_local` to make fresh measurements
instead of resuming the archived directory. Timed-out cases may be retried with
`--retry-timeouts` when increasing the time budget.
Timing repeats are complete runs, not repetitions over pre-generated parents.
The capacity search tests increasing n under a stated 10-second budget and
records the first out-of-budget or timed-out case. This gives a measured capacity
for one machine/budget, not a mathematical maximum n. The exponential output set
limits practical full enumeration long before O(n²) workspace is substantial.

The O(1)-per-logical-output full-traversal proof remains a research draft.
Benchmark speed or operation counts alone cannot establish that theorem.
