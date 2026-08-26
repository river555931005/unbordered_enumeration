#!/usr/bin/env python3
"""Repeat the restored fixed-output benchmark around the full-Master crossover."""

from __future__ import annotations

import argparse
import csv
import random
import statistics
import subprocess
from pathlib import Path


METHODS = ("nielsen", "master-shared-crossing", "master-sparse-transitions")
FIELDS = (
    "sigma", "n", "target_k", "seed", "prepared_words", "repeat",
    "order", "method", "total_us", "words_consumed", "checksum",
)


def invoke(command: list[str], timeout: float) -> list[str]:
    result = subprocess.run(
        command, check=True, capture_output=True, text=True, timeout=timeout
    )
    return result.stdout.strip().splitlines()[-1].split(",")


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--exe", required=True)
    parser.add_argument("--output", required=True)
    parser.add_argument("--report", required=True)
    parser.add_argument("--n", type=int, default=16384)
    parser.add_argument("--k", type=int, default=1024)
    parser.add_argument("--sigma", type=int, default=3)
    parser.add_argument("--seed", type=int, default=104729)
    parser.add_argument("--repeats", type=int, default=15)
    parser.add_argument("--timeout", type=float, default=1800.0)
    args = parser.parse_args()

    exe = str(Path(args.exe).resolve())
    output = Path(args.output).resolve()
    report = Path(args.report).resolve()
    base = [exe, str(args.n), str(args.k), str(args.seed),
            "--sigma", str(args.sigma)]
    prepared = invoke(base + ["--method", "prepare"], args.timeout)[5]
    timed_base = base + ["--prepared-words", prepared]

    # One unrecorded process per method warms executable/file pages. Every
    # recorded sample still runs in a fresh process with a fresh allocator.
    for method in METHODS:
        invoke(timed_base + ["--method", method], args.timeout)

    rows: list[dict[str, object]] = []
    for repeat in range(args.repeats):
        order = list(METHODS)
        random.Random(args.seed ^ repeat).shuffle(order)
        for order_index, method in enumerate(order):
            fields = invoke(timed_base + ["--method", method], args.timeout)
            rows.append({
                "sigma": args.sigma, "n": args.n, "target_k": args.k,
                "seed": args.seed, "prepared_words": prepared,
                "repeat": repeat, "order": order_index, "method": method,
                "total_us": fields[5], "words_consumed": fields[6],
                "checksum": fields[7],
            })
            with output.open("w", newline="", encoding="utf-8") as handle:
                writer = csv.DictWriter(handle, fieldnames=FIELDS)
                writer.writeheader()
                writer.writerows(rows)
            print(f"r{repeat:02d} #{order_index} {method}: "
                  f"{int(fields[5]) / 1000:.3f} ms", flush=True)

    samples = {
        method: [int(row["total_us"]) for row in rows
                 if row["method"] == method]
        for method in METHODS
    }
    medians = {method: statistics.median(values)
               for method, values in samples.items()}
    master_checksums = {
        row["checksum"] for row in rows if row["method"].startswith("master-")
    }
    master_words = {
        row["words_consumed"] for row in rows
        if row["method"].startswith("master-")
    }
    if len(master_checksums) != 1 or len(master_words) != 1:
        raise RuntimeError("complete Master variants disagree")

    lines = [
        "# Full Master / Nielsen crossover",
        "",
        f"sigma={args.sigma}, n={args.n}, K={args.k}, seed={args.seed}, "
        f"prepared words={prepared}. Duval preparation is excluded; each method "
        "builds complete rotation indicators for every consumed parent and "
        "materializes exactly K full output strings.",
        "",
        f"One unrecorded warm-up per method; {args.repeats} recorded fresh-process "
        "runs; method order shuffled independently per repeat.",
        "",
        "| method | median (ms) | min (ms) | max (ms) | words |",
        "|---|---:|---:|---:|---:|",
    ]
    for method in METHODS:
        values = samples[method]
        words = next(row["words_consumed"] for row in rows
                     if row["method"] == method)
        lines.append(
            f"| {method} | {medians[method] / 1000:.3f} | "
            f"{min(values) / 1000:.3f} | {max(values) / 1000:.3f} | {words} |"
        )
    speedup = medians["nielsen"] / medians["master-sparse-transitions"]
    old_speedup = (medians["master-shared-crossing"] /
                   medians["master-sparse-transitions"])
    lines += [
        "",
        f"Sparse-transition full Master is {speedup:.3f}x faster than Nielsen "
        f"and {old_speedup:.1f}x faster than the previous optimized full Master.",
        "The two complete Master variants consumed the same parents and produced "
        "the same checksum.",
    ]
    report.write_text("\n".join(lines) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
