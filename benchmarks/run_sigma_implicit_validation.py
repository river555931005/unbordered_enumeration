#!/usr/bin/env python3
"""Independent sigma validation for explicit Nielsen versus implicit LZ.

The prediction formulas in this file were frozen from the 2026-09-13 run.
This runner deliberately uses new seeds, several previously unseen alphabet
sizes, and staggered batch sizes.  It does not refit the curves to the new
measurements: the purpose is out-of-sample validation rather than producing a
good-looking training fit.
"""

from __future__ import annotations

import argparse
import csv
import math
import random
import statistics
import subprocess
from collections import defaultdict
from pathlib import Path

import matplotlib.pyplot as plt
from matplotlib.ticker import ScalarFormatter
import numpy as np


SIGMAS = [2, 3, 4, 5, 6, 8, 10, 12, 16, 20, 36, 52]
LENGTHS = [32, 48, 64, 96, 128, 160, 192, 256, 384, 512, 768, 1024, 1536, 2048, 3072, 4096]
SEEDS = [92821, 193939, 389171]
NIELSEN_TARGETS = [24_000, 30_000, 36_000]
LZ_TARGETS = [40_000, 50_000, 60_000]
METHODS = ["nielsen", "master_shared", "master_original"]
RAW_FIELDS = [
    "build", "n", "sigma", "method", "seed", "target_outputs", "samples",
    "parents", "outputs", "total_ns", "ns_per_parent", "ns_per_output", "checksum",
]

# Frozen before this validation run.  Units are ns per output word.
NIELSEN_A = 1.08449468112
NIELSEN_SIGMA2 = 0.661431422051
NIELSEN_B = 29.6231460876
SHARED_DENSITY = 426.044843281
SHARED_B = -133.143518586
ORIGINAL_DENSITY = 924.351151425
ORIGINAL_B = -224.867131908

COLORS = {
    "nielsen": "#d97706",
    "master_original": "#c2413b",
    "master_shared": "#16866f",
}
LABELS = {
    "nielsen": "Nielsen explicit",
    "master_original": "Original LZ implicit",
    "master_shared": "no-LCP + shared implicit",
}


def unbordered_density(sigma: float, limit: int = 600) -> float:
    p = [0.0, 1.0]
    for n in range(2, limit + 1):
        if n % 2:
            p.append(p[n - 1])
        else:
            p.append(p[n - 1] - p[n // 2] * sigma ** (-(n // 2)))
    return p[-1]


def theory(method: str, n: float, sigma: float) -> float:
    if method == "nielsen":
        return (NIELSEN_A + NIELSEN_SIGMA2 / (sigma * sigma)) * n + NIELSEN_B
    inv_density = 1.0 / unbordered_density(sigma)
    if method == "master_shared":
        return SHARED_DENSITY * inv_density + SHARED_B
    if method == "master_original":
        return ORIGINAL_DENSITY * inv_density + ORIGINAL_B
    raise KeyError(method)


def samples_for(method: str, n: int, sigma: int, seed_index: int) -> tuple[int, int]:
    if method == "nielsen":
        target = NIELSEN_TARGETS[seed_index]
        return max(8, math.ceil(target / (sigma * sigma))), target
    target = LZ_TARGETS[seed_index]
    return max(8, math.ceil(target / (unbordered_density(sigma) * n))), target


def invoke(executable: Path, method: str, n: int, sigma: int, seed: int,
           seed_index: int, repeats: int, pin_core: int) -> dict[str, str]:
    samples, target = samples_for(method, n, sigma, seed_index)
    command = [
        str(executable), "--method", method, "--n", str(n), "--sigma", str(sigma),
        "--samples", str(samples), "--repeats", str(repeats), "--seed", str(seed),
        "--pin-core", str(pin_core),
    ]
    result = subprocess.run(command, capture_output=True, text=True, check=True, timeout=600)
    values = result.stdout.strip().split(",")
    base_fields = [
        "build", "n", "sigma", "method", "seed", "parents", "outputs",
        "total_ns", "ns_per_parent", "ns_per_output", "checksum",
    ]
    if len(values) != len(base_fields):
        raise RuntimeError(f"unexpected output: {result.stdout!r}")
    parsed = dict(zip(base_fields, values))
    parsed["target_outputs"] = str(target)
    parsed["samples"] = str(samples)
    return {field: parsed[field] for field in RAW_FIELDS}


def read_existing(path: Path) -> list[dict[str, str]]:
    if not path.exists():
        return []
    with path.open(newline="", encoding="utf-8") as handle:
        return list(csv.DictReader(handle))


def task_key(row: dict[str, str]) -> tuple[int, int, int, str]:
    return int(row["sigma"]), int(row["n"]), int(row["seed"]), row["method"]


def aggregate(rows: list[dict[str, str]]) -> list[dict[str, float | int | str]]:
    grouped: dict[tuple[int, int, str], list[float]] = defaultdict(list)
    for row in rows:
        grouped[(int(row["sigma"]), int(row["n"]), row["method"])].append(
            float(row["ns_per_output"])
        )
    result = []
    for sigma in SIGMAS:
        for n in LENGTHS:
            for method in METHODS:
                values = sorted(grouped[(sigma, n, method)])
                if len(values) != len(SEEDS):
                    raise RuntimeError(f"expected {len(SEEDS)} rows for {(sigma, n, method)}")
                result.append({
                    "sigma": sigma,
                    "p_sigma": unbordered_density(sigma),
                    "n": n,
                    "method": method,
                    "median_ns_per_output": statistics.median(values),
                    "q1_ns_per_output": float(np.percentile(values, 25)),
                    "q3_ns_per_output": float(np.percentile(values, 75)),
                    "min_ns_per_output": min(values),
                    "max_ns_per_output": max(values),
                    "theory_ns_per_output": theory(method, n, sigma),
                })
    return result


def measured_crossing(summary: list[dict[str, float | int | str]], sigma: int,
                      opponent: str) -> float | None:
    by_method = {
        method: {
            int(row["n"]): float(row["median_ns_per_output"])
            for row in summary
            if int(row["sigma"]) == sigma and row["method"] == method
        }
        for method in ["nielsen", opponent]
    }
    previous = None
    for n in LENGTHS:
        difference = by_method["nielsen"][n] - by_method[opponent][n]
        if previous is not None:
            old_n, old_difference = previous
            if old_difference == 0:
                return float(old_n)
            if old_difference * difference < 0:
                return old_n + (n - old_n) * (-old_difference) / (difference - old_difference)
        previous = (n, difference)
    return None


def theory_crossing(sigma: int, opponent: str) -> float:
    slope = NIELSEN_A + NIELSEN_SIGMA2 / (sigma * sigma)
    return (theory(opponent, 0, sigma) - NIELSEN_B) / slope


def plot_sigma(summary: list[dict[str, float | int | str]], sigma: int, path: Path,
               compact: bool = False, axis=None) -> None:
    own_figure = axis is None
    if own_figure:
        _, axis = plt.subplots(figsize=(8.4, 5.2), dpi=180)
    dense_n = np.linspace(min(LENGTHS), max(LENGTHS), 500)
    for method in ["nielsen", "master_original", "master_shared"]:
        selected = [
            row for row in summary
            if int(row["sigma"]) == sigma and row["method"] == method
        ]
        selected.sort(key=lambda row: int(row["n"]))
        x = np.array([int(row["n"]) for row in selected])
        y = np.array([float(row["median_ns_per_output"]) for row in selected])
        low = y - np.array([float(row["q1_ns_per_output"]) for row in selected])
        high = np.array([float(row["q3_ns_per_output"]) for row in selected]) - y
        predicted = np.array([theory(method, value, sigma) for value in dense_n])
        axis.plot(dense_n, predicted, "--", color=COLORS[method], lw=1.8,
                  label=f"{LABELS[method]} theory")
        axis.errorbar(x, y, yerr=np.vstack([low, high]), fmt="o", ms=4.2,
                      capsize=2.5, color=COLORS[method],
                      label=f"{LABELS[method]} measured")
    axis.set_title(f"sigma={sigma},  p_sigma={unbordered_density(sigma):.6f}")
    axis.set_xlabel("word length n")
    axis.set_ylabel("ns per output word")
    axis.grid(alpha=0.25)
    if not compact:
        axis.set_xscale("log", base=2)
        axis.set_xticks([32, 64, 128, 256, 512, 1024, 2048, 4096])
        axis.xaxis.set_major_formatter(ScalarFormatter())
        axis.legend(fontsize=8, ncol=2)
    if own_figure:
        axis.figure.tight_layout()
        axis.figure.savefig(path, bbox_inches="tight")
        plt.close(axis.figure)


def write_report(summary: list[dict[str, float | int | str]], path: Path) -> None:
    lines = [
        "# Independent sigma validation: explicit Nielsen vs implicit LZ",
        "",
        "The theory coefficients were frozen from the 2026-09-13 run. This run uses new seeds, staggered batch sizes, and does not refit the curves.",
        "",
        f"sigmas={SIGMAS}; lengths={LENGTHS}; seeds={SEEDS}.",
        "Nielsen materializes and retains complete child strings. Both LZ methods checksum accepted rotation indices without materializing strings.",
        "All 1,728 process-level measurements completed. For every `(sigma,n,seed)`, Original and shared LZ had identical parent counts, output counts, and checksums.",
        "The frozen equations are asymptotic machine models; the all-n error intentionally includes the short-input setup/allocation region, while the `n>=512` column measures their intended range.",
        "",
        "Frozen predictions (ns/output):",
        "",
        f"- Nielsen: `({NIELSEN_A:.12g} + {NIELSEN_SIGMA2:.12g}/sigma^2)*n + {NIELSEN_B:.12g}`",
        f"- no-LCP + shared: `{SHARED_DENSITY:.12g}/p_sigma {SHARED_B:+.12g}`",
        f"- Original LZ: `{ORIGINAL_DENSITY:.12g}/p_sigma {ORIGINAL_B:+.12g}`",
        "",
        "| sigma | p_sigma | method | MAPE all n | MAPE n>=512 | RMSE ns | measured/theory median | theory crossing n | measured crossing n |",
        "|---:|---:|---|---:|---:|---:|---:|---:|---:|",
    ]
    for sigma in SIGMAS:
        for method in METHODS:
            selected = [
                row for row in summary
                if int(row["sigma"]) == sigma and row["method"] == method
            ]
            measured = np.array([float(row["median_ns_per_output"]) for row in selected])
            predicted = np.array([float(row["theory_ns_per_output"]) for row in selected])
            mape = float(np.mean(np.abs((measured - predicted) / measured)) * 100.0)
            rmse = float(np.sqrt(np.mean((measured - predicted) ** 2)))
            ratio = float(np.median(measured / predicted))
            large = [row for row in selected if int(row["n"]) >= 512]
            large_measured = np.array([float(row["median_ns_per_output"]) for row in large])
            large_predicted = np.array([float(row["theory_ns_per_output"]) for row in large])
            large_mape = float(
                np.mean(np.abs((large_measured - large_predicted) / large_measured)) * 100.0
            )
            if method == "nielsen":
                theory_cross = measured_cross = "-"
            else:
                theory_cross = f"{theory_crossing(sigma, method):.1f}"
                observed = measured_crossing(summary, sigma, method)
                measured_cross = "outside grid" if observed is None else f"{observed:.1f}"
            lines.append(
                f"| {sigma} | {unbordered_density(sigma):.8f} | {LABELS[method]} | "
                f"{mape:.2f}% | {large_mape:.2f}% | {rmse:.2f} | {ratio:.3f} | "
                f"{theory_cross} | {measured_cross} |"
            )
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--optimized", type=Path,
                        default=Path("build-win/nielsen_native_lz_implicit.exe"))
    parser.add_argument("--original", type=Path,
                        default=Path("build-win/nielsen_native_lz_implicit_original.exe"))
    parser.add_argument("--output", type=Path,
                        default=Path("benchmarks/results/sigma_implicit_validation_2026-09-20"))
    parser.add_argument("--repeats", type=int, default=5)
    parser.add_argument("--pin-core", type=int, default=2)
    parser.add_argument("--plot-only", action="store_true")
    args = parser.parse_args()

    output = args.output.resolve()
    plots = output / "plots"
    plots.mkdir(parents=True, exist_ok=True)
    raw_path = output / "raw.csv"
    summary_path = output / "summary.csv"
    report_path = output / "report.md"

    rows = read_existing(raw_path)
    completed = {task_key(row) for row in rows}
    tasks = [
        (sigma, n, seed, seed_index, method)
        for sigma in SIGMAS
        for n in LENGTHS
        for seed_index, seed in enumerate(SEEDS)
        for method in METHODS
        if (sigma, n, seed, method) not in completed
    ]
    random.Random(20260920).shuffle(tasks)

    if args.plot_only and tasks:
        raise SystemExit(f"raw data is incomplete: {len(tasks)} tasks missing")

    mode = "a" if raw_path.exists() else "w"
    with raw_path.open(mode, newline="", encoding="utf-8") as handle:
        writer = csv.DictWriter(handle, fieldnames=RAW_FIELDS)
        if mode == "w":
            writer.writeheader()
        for index, (sigma, n, seed, seed_index, method) in enumerate(tasks, 1):
            executable = args.original if method == "master_original" else args.optimized
            row = invoke(executable.resolve(), method, n, sigma, seed, seed_index,
                         args.repeats, args.pin_core)
            rows.append(row)
            writer.writerow(row)
            handle.flush()
            if index == 1 or index % 20 == 0 or index == len(tasks):
                print(
                    f"[{index}/{len(tasks)}] sigma={sigma} n={n} {method}: "
                    f"{float(row['ns_per_output']):.3f} ns/output",
                    flush=True,
                )

    by_lz: dict[tuple[int, int, int, str], dict[str, str]] = {
        task_key(row): row for row in rows if row["method"].startswith("master_")
    }
    for sigma in SIGMAS:
        for n in LENGTHS:
            for seed in SEEDS:
                shared = by_lz[(sigma, n, seed, "master_shared")]
                original = by_lz[(sigma, n, seed, "master_original")]
                if (shared["parents"], shared["outputs"], shared["checksum"]) != (
                    original["parents"], original["outputs"], original["checksum"]
                ):
                    raise RuntimeError(f"LZ output mismatch at sigma={sigma}, n={n}, seed={seed}")

    summary = aggregate(rows)
    with summary_path.open("w", newline="", encoding="utf-8") as handle:
        writer = csv.DictWriter(handle, fieldnames=list(summary[0].keys()))
        writer.writeheader()
        writer.writerows(summary)

    for sigma in SIGMAS:
        plot_sigma(summary, sigma, plots / f"sigma-{sigma:02d}.png")

    figure, axes = plt.subplots(4, 3, figsize=(15, 15), dpi=170, sharex=True)
    for sigma, axis in zip(SIGMAS, axes.flat):
        plot_sigma(summary, sigma, Path(), compact=True, axis=axis)
    handles, labels = axes.flat[0].get_legend_handles_labels()
    figure.legend(handles, labels, loc="lower center", ncol=3, fontsize=9)
    figure.suptitle("Explicit Nielsen vs implicit LZ: frozen theory and new measurements", fontsize=16)
    figure.tight_layout(rect=(0, 0.055, 1, 0.975))
    figure.savefig(output / "overview.png", bbox_inches="tight")
    plt.close(figure)

    write_report(summary, report_path)
    print(f"wrote {raw_path}")
    print(f"wrote {summary_path}")
    print(f"wrote {report_path}")
    print(f"wrote {output / 'overview.png'}")


if __name__ == "__main__":
    main()
