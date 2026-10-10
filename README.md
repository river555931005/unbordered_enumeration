# Unbordered Words Enumeration

This project provides an implementation for **enumerating unbordered words** of length up to \( n \),
where each character is drawn from an alphabet of size \( \sigma \).

Each unbordered word is represented in an **implicit form**, storing its **Lyndon conjugate** and the corresponding **border correlation function**.  
The implementation supports multiple algorithms and evaluation modes for analyzing efficiency and compression ratio.

## Dependencies

The build downloads pinned versions of the following libraries through CPM.cmake:

- **[libsais](https://github.com/IlyaGrebnov/libsais)**
  Used for **suffix array** and **LCP construction** in border correlation computations.

- **[GoogleTest](https://github.com/google/googletest)**
  Used for **unit testing** under the `tests/` directory.

The first CMake configuration therefore requires network access. No system
installation of libsais or GoogleTest is required.

## Code layout

- `src/enumeration.*`: public enumeration entry points.
- `src/run_structure/repetition.*`: rotation classification and the LZ Master,
  Main-Lorentz, Lyndon-tree, NSS, and sparse-transition backends.
- `src/string_utils/`: KMP, Nielsen recognition, suffix-array, and LZ parsing helpers.
- `tests/`: correctness checks, including exhaustive and randomized cross-checks.
- `benchmarks/`: fixed-input benchmark executables, runners, profiling helpers, and reports.

## Compilation

Configure an optimized build and run the test suite:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

Enable stricter compiler diagnostics during cleanup work with
`-DUNBORDERED_ENABLE_WARNINGS=ON`. If `clang-format` is installed, CMake also
provides `format` and `format-check` targets.

## Run

Follow the steps below to perform different evaluations and experiments related to
unbordered word enumeration and border correlation function construction.

1. Enumeration evaluation between the implicit method and Nielsen's algorithm:

```bash
./exp 0 [alphabet_size, max_length]
```

2. Border-correlation construction evaluation. The program generates `repeat`
strings and compares KMP, LZ Master, Main-Lorentz, Lyndon-tree, and NSS. Every
backend must agree on the indicator:

```bash
./exp 1 [alphabet_size, length, repeat]
```

3. Compute the border-correlation function of one string:

```bash
./exp 2 [string]
```

4. Sampled comparison between implicit enumeration and Nielsen:

```bash
./exp 3 [alphabet_size, len, sample_number]
```

5. Compare repetition backends on one word without printing its conjugates:

```bash
./exp 4 [word, repeat]
```

The reproducible fixed-output benchmark and profiling procedures are documented
in `benchmarks/README_methodology.md` and `benchmarks/README_profiling.md`.

The LZ optimization experiments, six-way parsing/crossing comparison, and
generation-inclusive measurements through n = 2^24 are indexed in
[benchmarks/README.md](benchmarks/README.md). These experiments expose the
original, no-LCP linked-list, and no-LCP KKP3 stack parsers, each with separate
or shared boundary crossing. They do not change the default automatic backend.
