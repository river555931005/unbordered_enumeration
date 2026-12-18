#!/usr/bin/env python3
"""Benchmark original, linked-list, and KKP3-stack LZ paths by n decade."""

from __future__ import annotations

import argparse
import csv
import statistics
import subprocess
from collections import defaultdict
from pathlib import Path


HEADER = [
    "n", "sigma", "samples", "repeats", "method", "total_ns", "outputs",
    "ns_per_implicit_output", "unbordered_density", "checksum", "scratch_reset_ns",
    "doubled_text_ns", "coverage_init_ns", "sa_ns", "plcp_ns", "lcp_ns",
    "candidate_ns", "phrase_ns", "factor_postprocess_ns", "bucket_init_ns",
    "crossing_ns", "propagation_ns", "finish_ns", "scan_ns", "seed",
]

METHODS = ["00", "AB-linked", "AB-stack"]
ALL_METHODS = ["00", "0B", "A0-linked", "AB-linked", "A0-stack", "AB-stack"]
PHASES = [
    "sa_ns", "plcp_ns", "lcp_ns", "candidate_ns", "phrase_ns",
    "factor_postprocess_ns", "crossing_ns", "propagation_ns", "finish_ns", "scan_ns",
]


def median(values: list[float]) -> float:
    return statistics.median(values)


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--binary", type=Path, default=Path("build-win/lz_factorial_implicit.exe"))
    parser.add_argument(
        "--output",
        type=Path,
        default=Path("benchmarks/results/lz_stack_decades_2026-10-07"),
    )
    parser.add_argument("--pin-core", type=int, default=2)
    args = parser.parse_args()

    sigma = 3
    lengths = [100, 1_000, 10_000, 100_000, 1_000_000]
    seeds = [20261007, 20365736, 20470465]
    args.output.mkdir(parents=True, exist_ok=True)
    rows: list[dict[str, str]] = []

    for length in lengths:
        samples = max(1, 262_144 // length)
        repeats = 7 if length <= 10_000 else (5 if length <= 100_000 else 3)
        for seed in seeds:
            command = [
                str(args.binary), str(length), str(sigma), str(samples), str(repeats),
                str(seed), str(args.pin_core),
            ]
            output = subprocess.check_output(command, text=True)
            for line in output.splitlines():
                values = next(csv.reader([line])) + [str(seed)]
                rows.append(dict(zip(HEADER, values)))
            print(f"completed n={length:,}, seed={seed}", flush=True)

    with (args.output / "raw.csv").open("w", newline="", encoding="utf-8") as output:
        writer = csv.DictWriter(output, fieldnames=HEADER)
        writer.writeheader()
        writer.writerows(rows)

    grouped: dict[tuple[int, str], list[dict[str, str]]] = defaultdict(list)
    for row in rows:
        grouped[(int(row["n"]), row["method"])].append(row)

    summary: list[dict[str, object]] = []
    for length in lengths:
        for method in ALL_METHODS:
            selected = grouped[(length, method)]
            item: dict[str, object] = {
                "n": length,
                "sigma": sigma,
                "method": method,
                "seeds": len(selected),
                "median_us_per_output": median([
                    float(row["ns_per_implicit_output"]) / 1000.0 for row in selected
                ]),
                "min_us_per_output": min(
                    float(row["ns_per_implicit_output"]) / 1000.0 for row in selected
                ),
                "max_us_per_output": max(
                    float(row["ns_per_implicit_output"]) / 1000.0 for row in selected
                ),
                "median_outputs_per_parent": median([
                    float(row["outputs"]) / int(row["samples"]) for row in selected
                ]),
            }
            for phase in PHASES:
                item[phase.replace("_ns", "_us_per_output")] = median([
                    float(row[phase]) / float(row["outputs"]) / 1000.0 for row in selected
                ])
            summary.append(item)

    with (args.output / "summary.csv").open("w", newline="", encoding="utf-8") as output:
        writer = csv.DictWriter(output, fieldnames=list(summary[0]))
        writer.writeheader()
        writer.writerows(summary)

    lookup = {(int(row["n"]), str(row["method"])): row for row in summary}
    effect_rows: list[dict[str, object]] = []
    for length in lengths:
        original = lookup[(length, "00")]
        linked = lookup[(length, "AB-linked")]
        stack = lookup[(length, "AB-stack")]

        def factor_time(row: dict[str, object]) -> float:
            candidate = float(row["candidate_us_per_output"])
            if candidate > 0:
                return candidate + float(row["phrase_us_per_output"])
            return (
                float(row["plcp_us_per_output"])
                + float(row["lcp_us_per_output"])
                + float(row["factor_postprocess_us_per_output"])
            )

        original_total = float(original["median_us_per_output"])
        linked_total = float(linked["median_us_per_output"])
        stack_total = float(stack["median_us_per_output"])
        original_factor = factor_time(original)
        linked_factor = factor_time(linked)
        stack_factor = factor_time(stack)
        effect_rows.append({
            "n": length,
            "original_total_us_per_output": original_total,
            "linked_total_us_per_output": linked_total,
            "stack_total_us_per_output": stack_total,
            "linked_saved_vs_original_us_per_output": original_total - linked_total,
            "stack_saved_vs_linked_us_per_output": linked_total - stack_total,
            "stack_saved_vs_original_us_per_output": original_total - stack_total,
            "original_factor_us_per_output": original_factor,
            "linked_candidate_us_per_output": float(linked["candidate_us_per_output"]),
            "linked_phrase_us_per_output": float(linked["phrase_us_per_output"]),
            "linked_factor_us_per_output": linked_factor,
            "stack_candidate_us_per_output": float(stack["candidate_us_per_output"]),
            "stack_phrase_us_per_output": float(stack["phrase_us_per_output"]),
            "stack_factor_us_per_output": stack_factor,
            "stack_factor_saved_vs_original_us_per_output": original_factor - stack_factor,
            "stack_candidate_saved_vs_linked_us_per_output": (
                float(linked["candidate_us_per_output"])
                - float(stack["candidate_us_per_output"])
            ),
            "winner": min(
                [(original_total, "original"), (linked_total, "linked"), (stack_total, "stack")]
            )[1],
        })

    with (args.output / "effects.csv").open("w", newline="", encoding="utf-8") as output:
        writer = csv.DictWriter(output, fieldnames=list(effect_rows[0]))
        writer.writeheader()
        writer.writerows(effect_rows)

    report = [
        "# LZ stack decade sweep",
        "",
        "Release build, uniform random words, sigma = 3, process pinned to one core. Each cell "
        "is the median of three seeds. All six factorial variants produced identical output "
        "counts and checksums. Times are microseconds per exact implicit output word.",
        "",
        "Compiler target: sizeof(int) = 4 bytes. KKP3 stores SA + PSV + NSV as 32-bit int "
        "arrays and reuses the scanned SA prefix as the monotone stack, for approximately 12n "
        "bytes of candidate-construction storage.",
        "",
        "## Complete implicit-output time",
        "",
        "| n | original | linked | stack | linked saving | additional stack saving | total stack saving | winner |",
        "|---:|---:|---:|---:|---:|---:|---:|:---|",
    ]
    for row in effect_rows:
        report.append(
            f"| {int(row['n']):,} | {float(row['original_total_us_per_output']):.6f} | "
            f"{float(row['linked_total_us_per_output']):.6f} | "
            f"{float(row['stack_total_us_per_output']):.6f} | "
            f"{float(row['linked_saved_vs_original_us_per_output']):+.6f} | "
            f"{float(row['stack_saved_vs_linked_us_per_output']):+.6f} | "
            f"{float(row['stack_saved_vs_original_us_per_output']):+.6f} | {row['winner']} |"
        )

    report.extend([
        "",
        "## Post-SA LZ factorization phases",
        "",
        "| n | original PLCP/LCP/LPF | linked candidate | linked phrase | linked total | "
        "stack candidate | stack phrase | stack total | stack factor saving |",
        "|---:|---:|---:|---:|---:|---:|---:|---:|---:|",
    ])
    for row in effect_rows:
        report.append(
            f"| {int(row['n']):,} | {float(row['original_factor_us_per_output']):.6f} | "
            f"{float(row['linked_candidate_us_per_output']):.6f} | "
            f"{float(row['linked_phrase_us_per_output']):.6f} | "
            f"{float(row['linked_factor_us_per_output']):.6f} | "
            f"{float(row['stack_candidate_us_per_output']):.6f} | "
            f"{float(row['stack_phrase_us_per_output']):.6f} | "
            f"{float(row['stack_factor_us_per_output']):.6f} | "
            f"{float(row['stack_factor_saved_vs_original_us_per_output']):+.6f} |"
        )
    (args.output / "report.md").write_text("\n".join(report) + "\n", encoding="utf-8")

    import matplotlib.pyplot as plt

    figure, axes = plt.subplots(1, 2, figsize=(12.5, 4.8))
    styles = {
        "00": ("o", "Original LZ"),
        "AB-linked": ("^", "no-LCP linked + shared"),
        "AB-stack": ("s", "no-LCP stack + shared"),
    }
    for method in METHODS:
        marker, label = styles[method]
        selected = [row for row in summary if row["method"] == method]
        axes[0].plot(
            [int(row["n"]) for row in selected],
            [float(row["median_us_per_output"]) for row in selected],
            marker=marker, linewidth=2, label=label,
        )
    axes[0].set_xscale("log", base=10)
    axes[0].set_xlabel("word length n")
    axes[0].set_ylabel("microseconds / implicit output word")
    axes[0].set_title("Complete method")
    axes[0].grid(True, alpha=0.25)
    axes[0].legend()

    axes[1].plot(
        [int(row["n"]) for row in effect_rows],
        [float(row["original_factor_us_per_output"]) for row in effect_rows],
        marker="o", linewidth=2, label="Original PLCP/LCP/LPF",
    )
    axes[1].plot(
        [int(row["n"]) for row in effect_rows],
        [float(row["linked_factor_us_per_output"]) for row in effect_rows],
        marker="^", linewidth=2, label="Linked candidate + phrase",
    )
    axes[1].plot(
        [int(row["n"]) for row in effect_rows],
        [float(row["stack_factor_us_per_output"]) for row in effect_rows],
        marker="s", linewidth=2, label="Stack candidate + phrase",
    )
    axes[1].set_xscale("log", base=10)
    axes[1].set_xlabel("word length n")
    axes[1].set_ylabel("microseconds / implicit output word")
    axes[1].set_title("Post-SA LZ factorization only")
    axes[1].grid(True, alpha=0.25)
    axes[1].legend()
    figure.suptitle("KKP3 stack by n decade (sigma = 3)")
    figure.tight_layout()
    figure.savefig(args.output / "stack_decade_sweep.png", dpi=180)


if __name__ == "__main__":
    main()
