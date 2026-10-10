#!/usr/bin/env python3
"""Measure the two main LZ Master optimizations independently.

A = LCP/LPF parser + separate crossing
B = no-LCP parser + separate crossing
C = no-LCP parser + shared crossing

Formal totals are measured without profiling.  Phase attribution is measured in
separate profiled processes so instrumentation cannot contaminate formal totals.
"""

from __future__ import annotations

import argparse
import csv
import random
import statistics
import subprocess
from pathlib import Path


METHODS = ("master", "master-no-lcp", "master-shared-crossing")
PROFILE_METHODS = tuple(f"{method}-profile" for method in METHODS)
PHASES = (
    "scratch_reset_ns", "doubled_text_ns", "coverage_init_ns",
    "sa_build_ns", "plcp_build_ns", "lcp_build_ns",
    "lz_factor_postprocess_ns", "lz_bucket_init_ns", "lz_crossing_ns",
    "lz_propagation_ns", "indicator_finish_ns", "rotation_scan_ns",
    "output_materialization_ns",
)
FIELDS = (
    "n", "target_k", "seed", "sigma", "repeat", "order", "method",
    "profiled", "prepared_words", "total_us", "words_consumed", "checksum",
    *PHASES, "unclassified_ns",
)


def invoke(command: list[str], timeout: float) -> list[str]:
    result = subprocess.run(
        command, check=True, capture_output=True, text=True, timeout=timeout
    )
    return result.stdout.strip().splitlines()[-1].split(",")


def median(rows: list[dict[str, object]], field: str) -> float:
    return statistics.median(float(row[field]) for row in rows)


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--exe", required=True)
    parser.add_argument("--output-dir", type=Path, required=True)
    parser.add_argument("--points", nargs="+", type=int,
                        default=[2048, 4096, 8192])
    parser.add_argument("--repeats", type=int, default=5)
    parser.add_argument("--sigma", type=int, default=3)
    parser.add_argument("--seed", type=int, default=104729)
    parser.add_argument("--timeout", type=float, default=1800.0)
    args = parser.parse_args()

    exe = str(Path(args.exe).resolve())
    args.output_dir.mkdir(parents=True, exist_ok=True)
    raw_path = args.output_dir / "raw.csv"
    rows: list[dict[str, object]] = []
    rng = random.Random(20260922)

    for n in args.points:
        base = [exe, str(n), str(n), str(args.seed), "--sigma", str(args.sigma)]
        prepared = int(invoke(base + ["--method", "prepare"], args.timeout)[5])
        print(f"n=K={n}, prepared_words={prepared}", flush=True)

        point_checksums: set[str] = set()
        for repeat in range(args.repeats):
            for profiled, candidates in ((False, METHODS), (True, PROFILE_METHODS)):
                order = list(candidates)
                rng.shuffle(order)
                for order_index, method in enumerate(order):
                    fields = invoke(
                        base + ["--method", method,
                                "--prepared-words", str(prepared)],
                        args.timeout,
                    )
                    row: dict[str, object] = {
                        "n": int(fields[0]), "target_k": int(fields[1]),
                        "seed": int(fields[2]), "sigma": int(fields[3]),
                        "repeat": repeat, "order": order_index,
                        "method": fields[4], "profiled": int(profiled),
                        "prepared_words": prepared, "total_us": int(fields[5]),
                        "words_consumed": int(fields[6]), "checksum": fields[7],
                    }
                    point_checksums.add(fields[7])
                    if profiled:
                        values = [int(value) for value in fields[8:]]
                        for name, value in zip(PHASES, values):
                            row[name] = value
                        row["unclassified_ns"] = int(fields[5]) * 1000 - sum(values)
                    rows.append(row)
                    with raw_path.open("w", newline="", encoding="utf-8") as output:
                        writer = csv.DictWriter(output, fieldnames=FIELDS)
                        writer.writeheader()
                        writer.writerows(rows)
                    print(
                        f"  repeat={repeat + 1}/{args.repeats} {method}: "
                        f"{int(fields[5]) / 1000:.3f} ms",
                        flush=True,
                    )
        if len(point_checksums) != 1:
            raise RuntimeError(f"checksum mismatch at n={n}: {point_checksums}")

    summary_fields = (
        "n", "sigma", "prepared_words",
        "master_ms", "no_lcp_ms", "shared_ms",
        "no_lcp_saved_ms", "no_lcp_total_pct",
        "shared_saved_ms", "shared_total_pct",
        "combined_saved_ms", "combined_total_pct",
        "original_parse_ms", "no_lcp_parse_ms",
        "parse_phase_saved_ms", "parse_phase_pct",
        "separate_crossing_ms", "shared_crossing_ms",
        "crossing_phase_saved_ms", "crossing_phase_pct",
    )
    summary_rows: list[dict[str, object]] = []
    for n in args.points:
        selected = [row for row in rows if int(row["n"]) == n]
        formal = {
            method: [row for row in selected
                     if row["method"] == method and not int(row["profiled"])]
            for method in METHODS
        }
        profiled = {
            method: [row for row in selected
                     if row["method"] == f"{method}-profile"]
            for method in METHODS
        }
        a = median(formal["master"], "total_us") / 1000
        b = median(formal["master-no-lcp"], "total_us") / 1000
        c = median(formal["master-shared-crossing"], "total_us") / 1000

        def parse_ns(row: dict[str, object]) -> float:
            return sum(float(row[name]) for name in (
                "sa_build_ns", "plcp_build_ns", "lcp_build_ns",
                "lz_factor_postprocess_ns",
            ))

        parse_a = statistics.median(parse_ns(row) for row in profiled["master"]) / 1e6
        parse_b = statistics.median(
            parse_ns(row) for row in profiled["master-no-lcp"]
        ) / 1e6
        cross_b = median(profiled["master-no-lcp"], "lz_crossing_ns") / 1e6
        cross_c = median(profiled["master-shared-crossing"], "lz_crossing_ns") / 1e6
        summary_rows.append({
            "n": n, "sigma": args.sigma,
            "prepared_words": formal["master"][0]["prepared_words"],
            "master_ms": a, "no_lcp_ms": b, "shared_ms": c,
            "no_lcp_saved_ms": a - b,
            "no_lcp_total_pct": 100 * (a - b) / a,
            "shared_saved_ms": b - c,
            "shared_total_pct": 100 * (b - c) / b,
            "combined_saved_ms": a - c,
            "combined_total_pct": 100 * (a - c) / a,
            "original_parse_ms": parse_a, "no_lcp_parse_ms": parse_b,
            "parse_phase_saved_ms": parse_a - parse_b,
            "parse_phase_pct": 100 * (parse_a - parse_b) / parse_a,
            "separate_crossing_ms": cross_b, "shared_crossing_ms": cross_c,
            "crossing_phase_saved_ms": cross_b - cross_c,
            "crossing_phase_pct": 100 * (cross_b - cross_c) / cross_b,
        })

    summary_path = args.output_dir / "summary.csv"
    with summary_path.open("w", newline="", encoding="utf-8") as output:
        writer = csv.DictWriter(output, fieldnames=summary_fields)
        writer.writeheader()
        writer.writerows(summary_rows)

    report = [
        "# Two main LZ Master optimizations",
        "",
        f"sigma={args.sigma}, K=n, seed={args.seed}, "
        f"{args.repeats} fresh-process repeats; entries are medians.",
        "Formal totals are unprofiled. Phase measurements come from separate "
        "profiled processes.",
        "",
        "| n | A original (ms) | B no-LCP (ms) | C shared (ms) | "
        "A-B | % of A | B-C | % of B | A-C | % of A |",
        "|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|",
    ]
    for row in summary_rows:
        report.append(
            f"| {row['n']} | {row['master_ms']:.3f} | {row['no_lcp_ms']:.3f} | "
            f"{row['shared_ms']:.3f} | {row['no_lcp_saved_ms']:.3f} | "
            f"{row['no_lcp_total_pct']:.2f}% | {row['shared_saved_ms']:.3f} | "
            f"{row['shared_total_pct']:.2f}% | {row['combined_saved_ms']:.3f} | "
            f"{row['combined_total_pct']:.2f}% |"
        )
    report += [
        "",
        "| n | original parse (ms) | no-LCP parse (ms) | saved | parse reduction | "
        "separate crossing (ms) | shared crossing (ms) | saved | crossing reduction |",
        "|---:|---:|---:|---:|---:|---:|---:|---:|---:|",
    ]
    for row in summary_rows:
        report.append(
            f"| {row['n']} | {row['original_parse_ms']:.3f} | "
            f"{row['no_lcp_parse_ms']:.3f} | {row['parse_phase_saved_ms']:.3f} | "
            f"{row['parse_phase_pct']:.2f}% | {row['separate_crossing_ms']:.3f} | "
            f"{row['shared_crossing_ms']:.3f} | "
            f"{row['crossing_phase_saved_ms']:.3f} | "
            f"{row['crossing_phase_pct']:.2f}% |"
        )
    report += [
        "",
        "A-B isolates the no-LCP parser. B-C isolates shared crossing. "
        "A-C is the combined reduction.",
    ]
    (args.output_dir / "report.md").write_text("\n".join(report) + "\n", encoding="utf-8")
    print(f"wrote {raw_path}, {summary_path}, and report.md", flush=True)


if __name__ == "__main__":
    main()
