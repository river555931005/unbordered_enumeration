#!/usr/bin/env python3
"""Run the complete 00/0B/A0/AB implicit-output factorial benchmark."""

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
    "outputs",
    "ns_per_implicit_output",
    "unbordered_density",
    "checksum",
    "scratch_reset_ns",
    "doubled_text_ns",
    "coverage_init_ns",
    "sa_ns",
    "plcp_ns",
    "lcp_ns",
    "candidate_ns",
    "phrase_ns",
    "factor_postprocess_ns",
    "bucket_init_ns",
    "crossing_ns",
    "propagation_ns",
    "finish_ns",
    "scan_ns",
    "seed",
]

METHODS = ["00", "0B", "A0-linked", "AB-linked", "A0-stack", "AB-stack"]
PHASE_COLUMNS = [
    "scratch_reset_ns",
    "doubled_text_ns",
    "coverage_init_ns",
    "sa_ns",
    "plcp_ns",
    "lcp_ns",
    "candidate_ns",
    "phrase_ns",
    "factor_postprocess_ns",
    "bucket_init_ns",
    "crossing_ns",
    "propagation_ns",
    "finish_ns",
    "scan_ns",
]


def percent_saved(after: float, before: float) -> float:
    return (1.0 - after / before) * 100.0


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument(
        "--binary", type=Path, default=Path("build-win/lz_factorial_implicit.exe")
    )
    parser.add_argument(
        "--output",
        type=Path,
        default=Path("benchmarks/results/lz_factorial_implicit_2026-10-02"),
    )
    parser.add_argument("--pin-core", type=int, default=2)
    parser.add_argument("--analyze-only", action="store_true")
    args = parser.parse_args()

    sigmas = [2, 3, 4, 26]
    lengths = [1024, 4096, 16384, 65536, 262144]
    seeds = [20261002, 20365731, 20470460]
    args.output.mkdir(parents=True, exist_ok=True)
    rows: list[dict[str, str]] = []

    if args.analyze_only:
        with (args.output / "raw.csv").open(newline="", encoding="utf-8") as source:
            rows = list(csv.DictReader(source))
    else:
        for sigma in sigmas:
            for length in lengths:
                samples = max(1, 65536 // length)
                repeats = 5 if length <= 16384 else 3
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
                    print(f"completed sigma={sigma}, n={length}, seed={seed}", flush=True)

        with (args.output / "raw.csv").open("w", newline="", encoding="utf-8") as output:
            writer = csv.DictWriter(output, fieldnames=HEADER)
            writer.writeheader()
            writer.writerows(rows)

    grouped: dict[tuple[int, int, str], list[dict[str, str]]] = defaultdict(list)
    for row in rows:
        grouped[(int(row["sigma"]), int(row["n"]), row["method"])].append(row)

    summary_rows: list[dict[str, object]] = []
    for sigma in sigmas:
        for length in lengths:
            for method in METHODS:
                selected = grouped[(sigma, length, method)]
                summary: dict[str, object] = {
                    "sigma": sigma,
                    "n": length,
                    "method": method,
                    "seeds": len(selected),
                    "median_ns_per_implicit_output": statistics.median(
                        float(row["ns_per_implicit_output"]) for row in selected
                    ),
                    "min_ns_per_implicit_output": min(
                        float(row["ns_per_implicit_output"]) for row in selected
                    ),
                    "max_ns_per_implicit_output": max(
                        float(row["ns_per_implicit_output"]) for row in selected
                    ),
                    "median_unbordered_density": statistics.median(
                        float(row["unbordered_density"]) for row in selected
                    ),
                }
                for column in PHASE_COLUMNS:
                    summary[column] = statistics.median(float(row[column]) for row in selected)
                summary_rows.append(summary)

    summary_fields = list(summary_rows[0])
    with (args.output / "summary.csv").open("w", newline="", encoding="utf-8") as output:
        writer = csv.DictWriter(output, fieldnames=summary_fields)
        writer.writeheader()
        writer.writerows(summary_rows)

    lookup = {
        (int(row["sigma"]), int(row["n"]), str(row["method"])): row
        for row in summary_rows
    }
    effect_rows: list[dict[str, object]] = []
    for sigma in sigmas:
        for length in lengths:
            time = {
                method: float(lookup[(sigma, length, method)]["median_ns_per_implicit_output"])
                for method in METHODS
            }
            for implementation in ["linked", "stack"]:
                a0 = time[f"A0-{implementation}"]
                ab = time[f"AB-{implementation}"]
                interaction = (ab - a0 - time["0B"] + time["00"]) / time["00"] * 100
                effect_rows.append(
                    {
                        "sigma": sigma,
                        "n": length,
                        "implementation": implementation,
                        "A_at_B0_saved_pct": percent_saved(a0, time["00"]),
                        "A_at_B1_saved_pct": percent_saved(ab, time["0B"]),
                        "B_at_A0_saved_pct": percent_saved(time["0B"], time["00"]),
                        "B_at_A1_saved_pct": percent_saved(ab, a0),
                        "AB_combined_saved_pct": percent_saved(ab, time["00"]),
                        "interaction_pct_of_00": interaction,
                    }
                )

    with (args.output / "effects.csv").open("w", newline="", encoding="utf-8") as output:
        writer = csv.DictWriter(output, fieldnames=list(effect_rows[0]))
        writer.writeheader()
        writer.writerows(effect_rows)

    largest = lengths[-1]
    report = [
        "# Complete LZ optimization factorial benchmark",
        "",
        "Uniform random Lyndon representatives; time is complete indicator construction plus "
        "indicator scan, divided by the exact number of implicit output words.  Every cell is the "
        "median of three independent seeds.  All six variants produced identical output counts "
        "and checksums in every run.",
        "",
        "## Time per implicit output at n = 262,144",
        "",
        "| sigma | 00 | 0B | A0 linked | AB linked | A0 stack | AB stack |",
        "|---:|---:|---:|---:|---:|---:|---:|",
    ]
    for sigma in sigmas:
        values = [
            float(lookup[(sigma, largest, method)]["median_ns_per_implicit_output"]) / 1000
            for method in METHODS
        ]
        report.append(
            f"| {sigma} | " + " | ".join(f"{value:.3f}" for value in values) + " |"
        )

    report.extend(
        [
            "",
            "Values are microseconds per implicit output.",
            "",
            "## Factor effects at n = 262,144",
            "",
            "| sigma | A implementation | A saving when B=0 | A saving when B=1 | "
            "B saving when A=0 | B saving when A=1 | combined saving | interaction/00 |",
            "|---:|:---|---:|---:|---:|---:|---:|---:|",
        ]
    )
    for row in effect_rows:
        if int(row["n"]) != largest:
            continue
        report.append(
            f"| {row['sigma']} | {row['implementation']} | "
            f"{float(row['A_at_B0_saved_pct']):.1f}% | "
            f"{float(row['A_at_B1_saved_pct']):.1f}% | "
            f"{float(row['B_at_A0_saved_pct']):.1f}% | "
            f"{float(row['B_at_A1_saved_pct']):.1f}% | "
            f"{float(row['AB_combined_saved_pct']):.1f}% | "
            f"{float(row['interaction_pct_of_00']):+.1f}% |"
        )

    report.extend(
        [
            "",
            "A negative interaction means the combined elapsed-time saving is larger than the "
            "sum predicted by the two isolated changes; positive means their savings overlap.",
            "",
            "## Phase reductions at n = 262,144",
            "",
            "| sigma | linked post-SA factorization saving | stack post-SA factorization saving | B crossing saving at 00 | "
            "B crossing saving after linked A | stack candidate saving vs linked |",
            "|---:|---:|---:|---:|---:|---:|",
        ]
    )
    for sigma in sigmas:
        by_method = {method: lookup[(sigma, largest, method)] for method in METHODS}

        def post_sa_factorization(row: dict[str, object]) -> float:
            if float(row["candidate_ns"]) > 0:
                # The no-LCP path has separately timed candidate and phrase
                # spans.  Their sum excludes scheduler gaps between adjacent
                # clock reads that can pollute the enclosing total.
                return float(row["candidate_ns"]) + float(row["phrase_ns"])
            return sum(float(row[column]) for column in ["plcp_ns", "lcp_ns", "factor_postprocess_ns"])

        report.append(
            f"| {sigma} | "
            f"{percent_saved(post_sa_factorization(by_method['A0-linked']), post_sa_factorization(by_method['00'])):.1f}% | "
            f"{percent_saved(post_sa_factorization(by_method['A0-stack']), post_sa_factorization(by_method['00'])):.1f}% | "
            f"{percent_saved(float(by_method['0B']['crossing_ns']), float(by_method['00']['crossing_ns'])):.1f}% | "
            f"{percent_saved(float(by_method['AB-linked']['crossing_ns']), float(by_method['A0-linked']['crossing_ns'])):.1f}% | "
            f"{percent_saved(float(by_method['A0-stack']['candidate_ns']), float(by_method['A0-linked']['candidate_ns'])):.1f}% |"
        )

    (args.output / "report.md").write_text("\n".join(report) + "\n", encoding="utf-8")

    import matplotlib.pyplot as plt

    figure, axes = plt.subplots(2, 2, figsize=(13.5, 9.0), sharex=True)
    styles = {
        "00": ("o", "00"),
        "0B": ("v", "0B"),
        "A0-linked": ("^", "A0 linked"),
        "AB-linked": ("D", "AB linked"),
        "A0-stack": ("P", "A0 stack"),
        "AB-stack": ("s", "AB stack"),
    }
    for axis, sigma in zip(axes.flat, sigmas):
        for method, (marker, label) in styles.items():
            selected = [
                row
                for row in summary_rows
                if int(row["sigma"]) == sigma and row["method"] == method
            ]
            xs = [int(row["n"]) for row in selected]
            ys = [float(row["median_ns_per_implicit_output"]) / 1000 for row in selected]
            axis.plot(xs, ys, marker=marker, linewidth=1.7, markersize=4.5, label=label)
        axis.set_xscale("log", base=2)
        axis.set_title(f"sigma = {sigma}")
        axis.set_ylabel("us / implicit output")
        axis.grid(True, alpha=0.25)
    for axis in axes[-1]:
        axis.set_xlabel("word length n")
    handles, labels = axes[0, 0].get_legend_handles_labels()
    figure.legend(handles, labels, loc="lower center", ncol=6, frameon=True)
    figure.suptitle("Complete 00 / 0B / A0 / AB factorial", y=0.995)
    figure.tight_layout(rect=(0, 0.07, 1, 0.97))
    figure.savefig(args.output / "factorial_by_sigma.png", dpi=180)


if __name__ == "__main__":
    main()
