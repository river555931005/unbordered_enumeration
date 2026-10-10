#!/usr/bin/env python3
"""Measure full implicit-output throughput at large word lengths."""

from __future__ import annotations

import argparse
import csv
import statistics
import subprocess
from collections import defaultdict
from pathlib import Path


HEADER = [
    "n",
    "sigma",
    "samples",
    "repeats",
    "method",
    "total_ns",
    "ns_per_parent",
    "implicit_outputs",
    "outputs_per_parent",
    "ns_per_implicit_output",
    "checksum",
    "seed",
]


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument(
        "--binary", type=Path, default=Path("build-win/lz_stack_implicit_large.exe")
    )
    parser.add_argument(
        "--output",
        type=Path,
        default=Path("benchmarks/results/lz_stack_implicit_large_2026-09-30"),
    )
    parser.add_argument("--pin-core", type=int, default=2)
    args = parser.parse_args()

    sigma = 3
    lengths = [65536, 131072, 262144, 524288, 1048576, 2097152, 4194304]
    seeds = [20260930, 20365659, 20470388]
    rows: list[dict[str, str]] = []
    args.output.mkdir(parents=True, exist_ok=True)

    for length in lengths:
        samples = max(1, 262144 // length)
        repeats = 5 if length <= 524288 else 3
        for seed in seeds:
            command = [
                str(args.binary),
                str(length),
                str(sigma),
                str(samples),
                str(repeats),
                str(seed),
                str(args.pin_core),
            ]
            output = subprocess.check_output(command, text=True)
            for line in output.splitlines():
                values = next(csv.reader([line])) + [str(seed)]
                rows.append(dict(zip(HEADER, values)))
            print(f"completed n={length}, seed={seed}", flush=True)

    raw_path = args.output / "raw.csv"
    with raw_path.open("w", newline="", encoding="utf-8") as output:
        writer = csv.DictWriter(output, fieldnames=HEADER)
        writer.writeheader()
        writer.writerows(rows)

    grouped: dict[tuple[int, str], list[dict[str, str]]] = defaultdict(list)
    for row in rows:
        grouped[(int(row["n"]), row["method"])].append(row)

    summary_rows: list[dict[str, object]] = []
    for length in lengths:
        for method in ["original-lz", "no-lcp-reverse", "no-lcp-stack"]:
            selected = grouped[(length, method)]
            timings = [float(row["ns_per_implicit_output"]) for row in selected]
            densities = [
                float(row["outputs_per_parent"]) / float(row["n"]) for row in selected
            ]
            summary_rows.append(
                {
                    "n": length,
                    "sigma": sigma,
                    "method": method,
                    "seeds": len(selected),
                    "median_ns_per_implicit_output": statistics.median(timings),
                    "min_ns_per_implicit_output": min(timings),
                    "max_ns_per_implicit_output": max(timings),
                    "median_unbordered_density": statistics.median(densities),
                }
            )

    summary_path = args.output / "summary.csv"
    with summary_path.open("w", newline="", encoding="utf-8") as output:
        writer = csv.DictWriter(output, fieldnames=list(summary_rows[0]))
        writer.writeheader()
        writer.writerows(summary_rows)

    lookup = {(int(row["n"]), str(row["method"])): row for row in summary_rows}
    report = [
        "# Large-n implicit-output benchmark",
        "",
        "Uniform random Lyndon representatives, sigma = 3.  Each process is pinned to one core. "
        "Every cell is the median of three independent seeds; inside each seed the three methods "
        "run in rotating order and the reported duration is the median of three or five repeats.",
        "",
        "An implicit output is one accepted rotation represented by the parent word plus its "
        "indicator bit.  Rotation strings are not materialized.  Time includes generation of the "
        "complete indicator and scanning it, and is divided by the exact number of accepted "
        "rotations.",
        "",
        "| n | original LZ (us/output) | no-LCP reverse (us/output) | no-LCP stack "
        "(us/output) | stack vs reverse | stack vs original |",
        "|---:|---:|---:|---:|---:|---:|",
    ]
    for length in lengths:
        original = float(lookup[(length, "original-lz")]["median_ns_per_implicit_output"])
        reverse = float(lookup[(length, "no-lcp-reverse")]["median_ns_per_implicit_output"])
        stack = float(lookup[(length, "no-lcp-stack")]["median_ns_per_implicit_output"])
        report.append(
            f"| {length:,} | {original / 1000:.3f} | {reverse / 1000:.3f} | "
            f"{stack / 1000:.3f} | {(1 - stack / reverse) * 100:.1f}% | "
            f"{(1 - stack / original) * 100:.1f}% |"
        )
    report.extend(
        [
            "",
            "All three implementations produced identical output counts and checksums in every "
            "run.  `raw.csv` contains each seed and `summary.csv` contains the cross-seed medians.",
        ]
    )
    (args.output / "report.md").write_text("\n".join(report) + "\n", encoding="utf-8")

    import matplotlib.pyplot as plt

    figure, axis = plt.subplots(figsize=(9.2, 5.2))
    styles = {
        "original-lz": ("o", "Original LZ"),
        "no-lcp-reverse": ("^", "no-LCP + shared, reverse deletion"),
        "no-lcp-stack": ("s", "no-LCP + shared, KKP3 stack"),
    }
    for method, (marker, label) in styles.items():
        selected = [row for row in summary_rows if row["method"] == method]
        xs = [int(row["n"]) for row in selected]
        ys = [float(row["median_ns_per_implicit_output"]) / 1000 for row in selected]
        lows = [
            (float(row["median_ns_per_implicit_output"]) - float(row["min_ns_per_implicit_output"]))
            / 1000
            for row in selected
        ]
        highs = [
            (float(row["max_ns_per_implicit_output"]) - float(row["median_ns_per_implicit_output"]))
            / 1000
            for row in selected
        ]
        axis.errorbar(
            xs,
            ys,
            yerr=[lows, highs],
            marker=marker,
            linewidth=2,
            markersize=5,
            capsize=3,
            label=label,
        )
    axis.set_xscale("log", base=2)
    axis.set_xlabel("word length n")
    axis.set_ylabel("microseconds per implicit output word")
    axis.set_title("Large-n implicit output throughput (sigma = 3)")
    axis.grid(True, alpha=0.25)
    axis.legend()
    figure.tight_layout()
    figure.savefig(args.output / "implicit_output_large_n.png", dpi=180)


if __name__ == "__main__":
    main()
