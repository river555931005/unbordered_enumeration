#!/usr/bin/env python3
"""Plot fixed-output Master/Nielsen K-ratio sweep results."""

from __future__ import annotations

import argparse
import csv
import math
from collections import defaultdict
from pathlib import Path

import matplotlib.pyplot as plt
from matplotlib.ticker import FuncFormatter


METHOD_LABELS = {
    "master-sparse-transitions": "Optimized Master",
    "nielsen": "Nielsen",
}
METHOD_COLORS = {
    "master-sparse-transitions": "#1f77b4",
    "nielsen": "#d62728",
}
METHOD_MARKERS = {
    "master-sparse-transitions": "o",
    "nielsen": "s",
}


def load_rows(path: Path) -> list[dict]:
    with path.open(newline="", encoding="utf-8-sig") as handle:
        rows = list(csv.DictReader(handle))
    for row in rows:
        for key in (
            "n", "target_k", "prepared_words", "median_us", "min_us",
            "max_us", "mean_us", "stdev_us", "words_consumed", "repeats",
        ):
            row[key] = float(row[key])
        row["k_ratio"] = float(row["k_ratio"])
    return rows


def format_duration_us(value: float, _position=None) -> str:
    if value >= 1_000_000:
        return f"{value / 1_000_000:g}s"
    if value >= 1_000:
        return f"{value / 1_000:g}ms"
    return f"{value:g}µs"


def set_log_limits(ax, rows: list[dict]) -> None:
    low = min(row["min_us"] for row in rows)
    high = max(row["max_us"] for row in rows)
    log_span = math.log10(high / low)
    padding_decades = max(0.06, log_span * 0.06)
    factor = 10 ** padding_decades
    ax.set_ylim(low / factor, high * factor)


def plot_series(ax, rows: list[dict], x_key: str) -> None:
    # Select the logarithmic transform before adding error bars. Switching an
    # already autoscaled linear axis to log can retain a near-zero lower bound
    # and waste most of the plot area.
    ax.set_yscale("log")
    grouped = defaultdict(list)
    for row in rows:
        grouped[row["method"]].append(row)
    for method in ("master-sparse-transitions", "nielsen"):
        values = sorted(grouped[method], key=lambda row: row[x_key])
        xs = [row[x_key] for row in values]
        ys = [row["median_us"] for row in values]
        lower = [row["median_us"] - row["min_us"] for row in values]
        upper = [row["max_us"] - row["median_us"] for row in values]
        ax.errorbar(
            xs, ys, yerr=[lower, upper],
            label=METHOD_LABELS[method], color=METHOD_COLORS[method],
            marker=METHOD_MARKERS[method], linewidth=2.0, markersize=5.5,
            capsize=3, alpha=0.95,
        )
    ax.yaxis.set_major_formatter(FuncFormatter(format_duration_us))
    set_log_limits(ax, rows)
    ax.grid(True, which="both", alpha=0.25, linewidth=0.7)
    ax.legend(frameon=False)


def save_figure(fig, path: Path) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    fig.savefig(path, dpi=220, bbox_inches="tight")
    plt.close(fig)


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--summary", required=True)
    parser.add_argument("--out-dir", required=True)
    args = parser.parse_args()

    summary_path = Path(args.summary).resolve()
    out_dir = Path(args.out_dir).resolve()
    rows = load_rows(summary_path)
    lengths = sorted({int(row["n"]) for row in rows})
    ratios = sorted({row["k_ratio"] for row in rows})
    expected = len(lengths) * len(ratios) * len(METHOD_LABELS)
    if len(rows) != expected:
        raise RuntimeError(f"expected {expected} summary rows, found {len(rows)}")

    for n in lengths:
        selected = [row for row in rows if int(row["n"]) == n]
        fig, ax = plt.subplots(figsize=(9.6, 6.2), constrained_layout=True)
        plot_series(ax, selected, "target_k")
        ax.set_title(f"Fixed-output benchmark · σ=3 · n={n:,}")
        ax.set_xlabel("Target outputs K")
        ax.set_ylabel("Timed method execution (µs, log scale)")
        ax.set_xticks([n * ratio for ratio in ratios])
        ax.set_xticklabels([f"{ratio:g}n\n{int(n * ratio):,}" for ratio in ratios])
        save_figure(fig, out_dir / f"master-nielsen-n{n}.png")

    for ratio in ratios:
        selected = [row for row in rows if row["k_ratio"] == ratio]
        fig, ax = plt.subplots(figsize=(9.6, 6.2), constrained_layout=True)
        plot_series(ax, selected, "n")
        ax.set_title(f"Fixed-output benchmark · σ=3 · K={ratio:g}n")
        ax.set_xlabel("Parent length n")
        ax.set_ylabel("Timed method execution (µs, log scale)")
        ax.set_xticks(lengths)
        ax.set_xticklabels([f"{n:,}" for n in lengths])
        save_figure(fig, out_dir / f"master-nielsen-ratio-{ratio:g}.png")

    fig, axes = plt.subplots(
        1, len(lengths), figsize=(6.0 * len(lengths), 5.8),
        sharey=True, constrained_layout=True,
    )
    if len(lengths) == 1:
        axes = [axes]
    for ax, n in zip(axes, lengths):
        selected = [row for row in rows if int(row["n"]) == n]
        plot_series(ax, selected, "target_k")
        ax.set_title(f"n={n:,}")
        ax.set_xlabel("K / n")
        ax.set_xticks([n * ratio for ratio in ratios])
        ax.set_xticklabels([f"{ratio:g}" for ratio in ratios])
    set_log_limits(axes[0], rows)
    axes[0].set_ylabel("Timed method execution (µs, log scale)")
    fig.suptitle("Optimized Master vs Nielsen · σ=3 · five fresh-process repeats")
    save_figure(fig, out_dir / "master-nielsen-overview.png")

    print(f"wrote {len(lengths) + len(ratios) + 1} plots to {out_dir}")


if __name__ == "__main__":
    main()
