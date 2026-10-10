#!/usr/bin/env python3
"""Run the reverse-deletion versus KKP3-stack constant-factor experiment."""

from __future__ import annotations

import argparse
import csv
import subprocess
from collections import defaultdict
from pathlib import Path


HEADER = [
    "word_length",
    "sigma",
    "samples",
    "repeats",
    "method",
    "parser_chars",
    "parser_ns",
    "sa_ns",
    "candidate_ns",
    "phrase_ns",
    "master_chars",
    "master_ns",
    "checksum",
]


def fit_line(xs: list[float], ys: list[float]) -> tuple[float, float, float]:
    x_mean = sum(xs) / len(xs)
    y_mean = sum(ys) / len(ys)
    denominator = sum((x - x_mean) ** 2 for x in xs)
    slope = sum((x - x_mean) * (y - y_mean) for x, y in zip(xs, ys)) / denominator
    intercept = y_mean - slope * x_mean
    residual = sum((y - (slope * x + intercept)) ** 2 for x, y in zip(xs, ys))
    total = sum((y - y_mean) ** 2 for y in ys)
    r_squared = 1.0 - residual / total if total else 1.0
    return slope, intercept, r_squared


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--binary", type=Path, default=Path("build-win/lz_stack_constants.exe"))
    parser.add_argument(
        "--output", type=Path, default=Path("benchmarks/results/lz_stack_constants_2026-09-30")
    )
    parser.add_argument("--repeats", type=int, default=7)
    args = parser.parse_args()

    lengths = [64, 128, 256, 512, 1024, 2048, 4096, 8192, 16384, 32768, 65536]
    sigmas = [2, 3, 4, 26]
    args.output.mkdir(parents=True, exist_ok=True)
    rows: list[dict[str, str]] = []

    for sigma in sigmas:
        for length in lengths:
            samples = max(2, min(2048, 131072 // length))
            seed = 20260930 + sigma * 10000 + length
            command = [
                str(args.binary),
                str(length),
                str(sigma),
                str(samples),
                str(args.repeats),
                str(seed),
            ]
            output = subprocess.check_output(command, text=True)
            for line in output.splitlines():
                values = next(csv.reader([line]))
                rows.append(dict(zip(HEADER, values)))
            print(f"completed sigma={sigma}, n={length}", flush=True)

    raw_path = args.output / "raw.csv"
    with raw_path.open("w", newline="", encoding="utf-8") as output:
        writer = csv.DictWriter(output, fieldnames=HEADER)
        writer.writeheader()
        writer.writerows(rows)

    grouped: dict[tuple[int, str], list[dict[str, str]]] = defaultdict(list)
    for row in rows:
        grouped[(int(row["sigma"]), row["method"])].append(row)

    fit_rows: list[dict[str, object]] = []
    metric_specs = [
        ("candidate", "candidate_ns", "parser_chars", "doubled-text char"),
        ("parser", "parser_ns", "parser_chars", "doubled-text char"),
        ("master", "master_ns", "master_chars", "original-word char"),
    ]
    for (sigma, method), method_rows in sorted(grouped.items()):
        asymptotic = [row for row in method_rows if int(row["word_length"]) >= 4096]
        for metric, time_column, char_column, x_unit in metric_specs:
            xs: list[float] = []
            ys: list[float] = []
            for row in asymptotic:
                samples = int(row["samples"])
                if metric in {"candidate", "parser"}:
                    x = 2 * int(row["word_length"]) + 1
                else:
                    x = int(row["word_length"])
                xs.append(float(x))
                ys.append(float(row[time_column]) / samples)
            slope, intercept, r_squared = fit_line(xs, ys)
            fit_rows.append(
                {
                    "sigma": sigma,
                    "method": method,
                    "metric": metric,
                    "x_unit": x_unit,
                    "slope_ns_per_char": f"{slope:.9f}",
                    "intercept_ns_per_call": f"{intercept:.3f}",
                    "r_squared": f"{r_squared:.6f}",
                    "min_word_length": 4096,
                    "max_word_length": 65536,
                }
            )

    fits_path = args.output / "fits.csv"
    with fits_path.open("w", newline="", encoding="utf-8") as output:
        writer = csv.DictWriter(output, fieldnames=list(fit_rows[0]))
        writer.writeheader()
        writer.writerows(fit_rows)

    fit_lookup = {
        (int(row["sigma"]), str(row["method"]), str(row["metric"])): row for row in fit_rows
    }
    report = [
        "# KKP3 stack versus reverse deletion",
        "",
        "Release build, deterministic uniform random words, seven alternating-order repetitions; "
        "each point is the median.  Fits use word lengths 4096 through 65536.",
        "",
        "For candidate construction and parser totals, `m = 2n + 1` is the parsed doubled-text "
        "length and the fitted form is `T = a m + b` ns per call.  For complete Master, the form "
        "is `T = a n + b` ns per input word.",
        "",
        "| sigma | method | candidate `a, b, R2` | parser `a, b, R2` | Master `a, b, R2` |",
        "|---:|:---|:---|:---|:---|",
    ]
    for sigma in sigmas:
        for method in ["reverse", "stack"]:
            cells = []
            for metric in ["candidate", "parser", "master"]:
                row = fit_lookup[(sigma, method, metric)]
                cells.append(
                    f"{float(row['slope_ns_per_char']):.3f}, "
                    f"{float(row['intercept_ns_per_call']):.0f}, "
                    f"{float(row['r_squared']):.3f}"
                )
            report.append(f"| {sigma} | {method} | " + " | ".join(cells) + " |")

    report.extend(
        [
            "",
            "Memory for candidate construction (32-bit integer arrays): reverse deletion keeps "
            "SA + ISA + previous + next + PSV + NSV = `24n` bytes; KKP3 keeps SA + PSV + NSV "
            "and overwrites the scanned SA prefix as its stack = `12n` bytes.",
            "",
            "Raw medians are in `raw.csv`; all fitted coefficients and intercepts are in "
            "`fits.csv`.",
        ]
    )
    (args.output / "report.md").write_text("\n".join(report) + "\n", encoding="utf-8")

    import matplotlib.pyplot as plt

    sigma = 3
    figure, axes = plt.subplots(1, 3, figsize=(13.5, 4.2))
    panels = [
        ("candidate_ns", "parser_chars", "PSV/NSV construction", "ns / parsed char"),
        ("parser_ns", "parser_chars", "Complete LZ parsing", "ns / parsed char"),
        ("master_ns", "master_chars", "Complete Master + shared crossing", "ns / word char"),
    ]
    for axis, (time_column, char_column, title, ylabel) in zip(axes, panels):
        for method, marker in [("reverse", "o"), ("stack", "s")]:
            selected = sorted(
                (
                    row
                    for row in rows
                    if int(row["sigma"]) == sigma and row["method"] == method
                ),
                key=lambda row: int(row["word_length"]),
            )
            xs = [int(row["word_length"]) for row in selected]
            ys = [float(row[time_column]) / float(row[char_column]) for row in selected]
            axis.plot(xs, ys, marker=marker, linewidth=1.8, markersize=4, label=method)
        axis.set_xscale("log", base=2)
        axis.set_title(title)
        axis.set_xlabel("word length n")
        axis.set_ylabel(ylabel)
        axis.grid(True, alpha=0.25)
    axes[0].legend()
    figure.suptitle("KKP3 stack vs reverse deletion (sigma = 3)")
    figure.tight_layout()
    figure.savefig(args.output / "sigma3_constants.png", dpi=180)


if __name__ == "__main__":
    main()
