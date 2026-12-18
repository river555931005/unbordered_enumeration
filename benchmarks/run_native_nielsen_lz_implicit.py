#!/usr/bin/env python3
"""Sweep native-Nielsen explicit output against implicit LZ output.

The optimized executable measures Nielsen and no-LCP + shared crossing.  The
Original executable measures the same native Nielsen kernel and the LZ Master
implementation from commit 6195eca.  Each row is normalized by the number of
words actually produced by that method, so the two output representations are
visible rather than hidden by a fixed K target.
"""

from __future__ import annotations

import argparse
import csv
import itertools
import os
import random
import statistics
import subprocess
from pathlib import Path


LENGTHS = [256, 320, 384, 448, 512, 768, 1024, 1280, 1536, 1664,
           1792, 2048, 2560, 3072, 4096]
SEEDS = [104729, 155921, 206369]
METHODS = ("nielsen", "master_shared", "master_original")
RAW_FIELDS = ("n", "sigma", "method", "seed", "parents", "outputs",
              "total_ns", "ns_per_parent", "ns_per_output", "checksum")


def invoke(executable: Path, method: str, n: int, sigma: int, samples: int,
           repeats: int, seed: int, pin_core: int, timeout: float) -> dict[str, str]:
    command = [
        str(executable), "--method", method, "--n", str(n), "--sigma", str(sigma),
        "--samples", str(samples), "--repeats", str(repeats), "--seed", str(seed),
        "--pin-core", str(pin_core),
    ]
    result = subprocess.run(command, capture_output=True, text=True, timeout=timeout)
    if result.returncode != 0:
        raise RuntimeError(result.stderr.strip() or result.stdout.strip())
    fields = result.stdout.strip().split(",")
    if len(fields) != 11:
        raise RuntimeError(f"unexpected output: {result.stdout!r}")
    return dict(zip(("build", "n", "sigma", "method", "seed", "parents",
                     "outputs", "total_ns", "ns_per_parent", "ns_per_output",
                     "checksum"), fields))


def linear_fit(points: list[tuple[float, float]]) -> tuple[float, float, float]:
    if len(points) < 2:
        raise RuntimeError("at least two points are required for a fit")
    mean_x = statistics.fmean(x for x, _ in points)
    mean_y = statistics.fmean(y for _, y in points)
    numerator = sum((x - mean_x) * (y - mean_y) for x, y in points)
    denominator = sum((x - mean_x) ** 2 for x, _ in points)
    slope = numerator / denominator
    intercept = mean_y - slope * mean_x
    total = sum((y - mean_y) ** 2 for _, y in points)
    residual = sum((y - (slope * x + intercept)) ** 2 for x, y in points)
    r2 = 1.0 if total == 0 else 1.0 - residual / total
    return slope, intercept, r2


def crossover(nielsen: tuple[float, float, float], opponent: tuple[float, float, float]) -> float:
    n_slope, n_intercept, _ = nielsen
    o_slope, o_intercept, _ = opponent
    denominator = n_slope - o_slope
    if denominator == 0:
        return float("nan")
    return (o_intercept - n_intercept) / denominator


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--optimized", type=Path,
                        default=Path("build-win/nielsen_native_lz_implicit.exe"))
    parser.add_argument("--original", type=Path,
                        default=Path("build-win/nielsen_native_lz_implicit_original.exe"))
    parser.add_argument("--raw", type=Path,
                        default=Path("benchmarks/native_nielsen_lz_implicit_raw.csv"))
    parser.add_argument("--report", type=Path,
                        default=Path("benchmarks/native_nielsen_lz_implicit_report.md"))
    parser.add_argument("--lengths", nargs="*", type=int, default=LENGTHS)
    parser.add_argument("--seeds", nargs="*", type=int, default=SEEDS)
    parser.add_argument("--sigma", type=int, default=3)
    parser.add_argument("--samples", type=int, default=500)
    parser.add_argument("--repeats", type=int, default=5)
    parser.add_argument("--fit-min", type=int, default=512)
    parser.add_argument("--pin-core", type=int, default=2)
    parser.add_argument("--timeout", type=float, default=600.0)
    parser.add_argument("--shuffle-seed", type=int, default=20260911)
    args = parser.parse_args()

    optimized = args.optimized.resolve()
    original = args.original.resolve()
    if not optimized.exists():
        raise SystemExit(f"optimized executable not found: {optimized}")
    if not original.exists():
        raise SystemExit(f"Original executable not found: {original}")

    tasks = list(itertools.product(args.lengths, args.seeds, METHODS))
    random.Random(args.shuffle_seed).shuffle(tasks)
    args.raw.parent.mkdir(parents=True, exist_ok=True)
    rows: list[dict[str, str]] = []
    with args.raw.open("w", newline="", encoding="utf-8") as handle:
        writer = csv.DictWriter(handle, fieldnames=RAW_FIELDS)
        writer.writeheader()
        for index, (n, seed, method) in enumerate(tasks, start=1):
            executable = optimized if method != "master_original" else original
            fields = invoke(executable, method, n, args.sigma, args.samples,
                            args.repeats, seed, args.pin_core, args.timeout)
            row = {field: fields[field] for field in RAW_FIELDS}
            rows.append(row)
            writer.writerow(row)
            handle.flush()
            print(f"[{index}/{len(tasks)}] n={n} seed={seed} {method}: "
                  f"{float(row['ns_per_output']):.2f} ns/output", flush=True)

    medians: dict[tuple[int, str], float] = {}
    for n, seed in itertools.product(args.lengths, args.seeds):
        shared = next(row for row in rows
                      if int(row["n"]) == n and int(row["seed"]) == seed
                      and row["method"] == "master_shared")
        original = next(row for row in rows
                        if int(row["n"]) == n and int(row["seed"]) == seed
                        and row["method"] == "master_original")
        if (shared["parents"], shared["outputs"], shared["checksum"]) != (
                original["parents"], original["outputs"], original["checksum"]):
            raise RuntimeError(f"LZ output mismatch at n={n}, seed={seed}")

    for n in args.lengths:
        for method in METHODS:
            values = [float(row["ns_per_output"]) for row in rows
                      if int(row["n"]) == n and row["method"] == method]
            if not values:
                raise RuntimeError(f"missing {method} at n={n}")
            medians[(n, method)] = statistics.median(values)

    fit_points = {
        method: [(float(n), medians[(n, method)]) for n in args.lengths
                 if n >= args.fit_min]
        for method in METHODS
    }
    fits = {method: linear_fit(points) for method, points in fit_points.items()}
    shared_cross = crossover(fits["nielsen"], fits["master_shared"])
    original_cross = crossover(fits["nielsen"], fits["master_original"])

    lines = [
        "# Native Nielsen explicit vs implicit LZ crossover",
        "",
        f"sigma={args.sigma}, samples={args.samples}, repeats={args.repeats}, "
        f"fit uses n >= {args.fit_min}. Nielsen materializes every child; "
        "both LZ methods checksum accepted rotation indices without materializing strings.",
        "",
        "| method | slope (ns/n/output) | intercept (ns/output) | R² | fitted crossover vs Nielsen |",
        "|---|---:|---:|---:|---:|",
    ]
    for method in ("nielsen", "master_shared", "master_original"):
        slope, intercept, r2 = fits[method]
        cross = "—" if method == "nielsen" else (
            f"{shared_cross:.1f}" if method == "master_shared" else f"{original_cross:.1f}")
        lines.append(f"| {method} | {slope:.6f} | {intercept:.3f} | {r2:.6f} | {cross} |")
    lines += [
        "",
        f"Predicted shared/Nielsen crossing: n ≈ {shared_cross:.1f}.",
        f"Predicted Original/Nielsen crossing: n ≈ {original_cross:.1f}.",
        "The discrete measurements around each crossing are the evidence; the fitted "
        "values are only interpolation between measured lengths.",
        "",
        "| n | Nielsen | master_shared | master_original |",
        "|---:|---:|---:|---:|",
    ]
    for n in args.lengths:
        lines.append(f"| {n} | {medians[(n, 'nielsen')]:.3f} | "
                     f"{medians[(n, 'master_shared')]:.3f} | "
                     f"{medians[(n, 'master_original')]:.3f} |")
    args.report.parent.mkdir(parents=True, exist_ok=True)
    args.report.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"shared/Nielsen fitted crossing: n={shared_cross:.1f}")
    print(f"Original/Nielsen fitted crossing: n={original_cross:.1f}")
    print(f"wrote {args.raw} and {args.report}")


if __name__ == "__main__":
    main()
