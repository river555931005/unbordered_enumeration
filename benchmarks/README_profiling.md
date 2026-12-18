# CPU profiling for the streaming benchmark

The project uses two complementary measurements:

1. The existing `std::chrono::steady_clock` phase counters explain time in
   algorithmic terms (`suffix array`, `LZ crossing`, `propagation`, output
   materialisation, and so on).
2. Windows Performance Recorder (WPR) samples the optimized native executable.
   `export_wpr_hotspots.ps1` converts the ETL samples into a function-level CSV
   without depending on WPA's symbol loader.

Sampling is diagnostic only. Never use the sampling build or an active WPR
session for the final Nielsen-versus-Master benchmark numbers.

## 1. Configure the sampling build

Use a separate build directory so the ordinary Release benchmark remains
untouched:

```powershell
cmake -S . -B build-profile -G "MinGW Makefiles" `
  -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++ `
  -DCMAKE_BUILD_TYPE=Release `
  -DUNBORDERED_SAMPLING_PROFILE=ON
cmake --build build-profile --target duval_k_output_stream_benchmark -j 1
```

`UNBORDERED_SAMPLING_PROFILE` generates a CodeView/PDB file,
preserves frame pointers and disables sibling-call elimination for the
streaming benchmark and `libsais`. It does not add `-pg` and does not alter a
build where the option is `OFF`.
The single compile job is intentional: optimized C++ plus full debug symbols
can make several concurrent Clang frontends exceed memory on this workstation.

## 2. Record one representative workload

Run an elevated PowerShell session from the repository root:

```powershell
powershell -ExecutionPolicy Bypass -File benchmarks/collect_wpr_cpu_profile.ps1 `
  -Executable build-profile/duval_k_output_stream_benchmark.exe `
  -Method master-shared-crossing `
  -Sigma 3 -N 16384 -K 1024 `
  -OpenInWpa
```

The script:

1. computes `prepared_words` before recording;
2. performs one unrecorded warm-up;
3. records only the selected benchmark invocation with the project's minimal
   `unbordered_cpu_sampling.wprp` profile;
4. saves the ETL trace, the benchmark CSV line and JSON metadata under
   `benchmarks/profiles/`;
5. exports an exclusive-CPU hotspot CSV using LLVM's PDB reader;
6. optionally opens the raw trace in WPA.

LLVM/MinGW PDB files can contain the correct signature and function records but
still be rejected by WPA's Windows symbol engine. In that case WPA displays
`<PDB not found>` even though the files match. This does not invalidate the ETL
trace: use the automatically generated `*.hotspots.csv` report. Do not re-record
solely because WPA shows that label.

The custom profile intentionally records sampled CPU stacks, process/thread
metadata and loaded images only. The built-in `CPU.Verbose` profile additionally
records context switches, ready-thread stacks and unrelated providers; it
dropped events on this workload. The custom profile reserves 128 one-MiB
buffers, and the script runs `xperf tracestats` after collection. A trace with
any lost events is rejected instead of silently being accepted.

Use `-PreparedWords N` to reuse a previously verified preparation bound,
`-SkipWarmup` for a deliberately cold profile, `-SkipHotspotExport` to keep only
the ETL, or `-DryRun` to validate all paths and arguments without starting WPR.

To export a previously recorded trace manually:

```powershell
powershell -ExecutionPolicy Bypass -File benchmarks/export_wpr_hotspots.ps1 `
  -Trace benchmarks/profiles/wpr-master-shared-crossing-....etl `
  -Executable build-profile/duval_k_output_stream_benchmark.exe
```

## 3. Read the hotspot report

The CSV reports exclusive sampled CPU time: the function in which the CPU was
executing when each sample was taken. `percent_of_module_samples` normalizes to
samples inside the benchmark executable; `percent_of_process_samples` also
includes time sampled in Windows DLLs and the kernel. Sort by `samples` to find
the first functions worth optimizing.

## 4. Optional raw-trace inspection in WPA

WPA remains useful for the process timeline even when it cannot display LLVM
symbols. Open **Computation > CPU Usage (Sampled)** and filter the `Process`
column to `duval_k_output_stream_benchmark.exe`.

- **Stack** for the complete hot call path;
- **Function** for function-level sample weight;
- **Module** to separate project code, `libsais`, the C++ runtime and Windows;
- inclusive weight for a phase plus its callees, and exclusive weight for work
  performed in the function itself.

Use a workload that runs for at least a few seconds. Sampling can miss very
short functions in a sub-millisecond run. Compare the dominant WPA stack with
the `master-*-profile` phase CSV rather than expecting their percentages to be
identical: WPR samples CPU execution, while the manual phases accumulate wall
clock duration over semantic regions.

## Reproducibility rule

Record Nielsen and Master separately with the same `sigma`, `n`, `K`, seed and
prepared input bound. ETL files are intentionally ignored by Git because they
are machine-specific and can be very large; keep the small metadata and any
exported summary needed in a report separately.
