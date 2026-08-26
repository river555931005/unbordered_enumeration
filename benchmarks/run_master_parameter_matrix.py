#!/usr/bin/env python3
"""Compare Nielsen and sparse-transition full Master across sigma/K grids."""

from __future__ import annotations

import argparse
import csv
import random
import statistics
import subprocess
from pathlib import Path


METHODS = ("nielsen", "master-sparse-transitions")
RAW_FIELDS = (
    "experiment", "sigma", "n", "target_k", "seed", "parent_limit",
    "repeat", "order", "method", "total_us", "words_consumed", "checksum",
)
SUMMARY_FIELDS = (
    "experiment", "sigma", "n", "target_k", "parent_limit", "method",
    "median_us", "min_us", "max_us", "words_consumed", "checksum",
)


def invoke(command: list[str], timeout: float) -> list[str]:
    result = subprocess.run(
        command, check=True, capture_output=True, text=True, timeout=timeout
    )
    return result.stdout.strip().splitlines()[-1].split(",")


def write_rows(path: Path, fields: tuple[str, ...], rows: list[dict]) -> None:
    with path.open("w", newline="", encoding="utf-8") as handle:
        writer = csv.DictWriter(handle, fieldnames=fields)
        writer.writeheader()
        writer.writerows(rows)


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--exe", required=True)
    parser.add_argument("--raw", required=True)
    parser.add_argument("--summary", required=True)
    parser.add_argument("--lengths", nargs="+", type=int, required=True)
    parser.add_argument("--ks", nargs="+", type=int,
                        default=[256, 512, 1024, 2048, 4096])
    parser.add_argument("--sigmas", nargs="+", type=int,
                        default=[2, 3, 4, 8, 26])
    parser.add_argument("--fixed-sigma", type=int, default=3)
    parser.add_argument("--fixed-k", type=int, default=1024)
    parser.add_argument("--seed", type=int, default=104729)
    parser.add_argument("--repeats", type=int, default=3)
    parser.add_argument("--timeout", type=float, default=1800.0)
    args = parser.parse_args()

    exe = str(Path(args.exe).resolve())
    raw_path = Path(args.raw).resolve()
    summary_path = Path(args.summary).resolve()
    raw_rows: list[dict] = []
    summary_rows: list[dict] = []
    configurations = [
        ("fixed-sigma", args.fixed_sigma, target_k)
        for target_k in args.ks
    ] + [
        ("fixed-k", sigma, args.fixed_k)
        for sigma in args.sigmas if sigma != args.fixed_sigma
    ]

    for experiment, sigma, target_k in configurations:
        # Every length-n Lyndon parent is itself unbordered, so K parents are a
        # correctness-safe upper bound.  Each method still stops immediately
        # after its Kth output; this avoids timing the expensive preparation
        # oracle or smuggling it into either method's measurement.
        parent_limit = target_k
        for n in args.lengths:
            base = [
                exe, str(n), str(target_k), str(args.seed),
                "--sigma", str(sigma),
                "--prepared-words", str(parent_limit),
            ]
            print(
                f"{experiment} sigma={sigma} K={target_k} n={n}",
                flush=True,
            )

            for method in METHODS:
                invoke(base + ["--method", method], args.timeout)

            point_rows: list[dict] = []
            for repeat in range(args.repeats):
                order = list(METHODS)
                random.Random(
                    args.seed ^ n ^ (sigma << 16) ^ target_k ^ repeat
                ).shuffle(order)
                for order_index, method in enumerate(order):
                    fields = invoke(
                        base + ["--method", method], args.timeout
                    )
                    row = {
                        "experiment": experiment,
                        "sigma": sigma,
                        "n": n,
                        "target_k": target_k,
                        "seed": args.seed,
                        "parent_limit": parent_limit,
                        "repeat": repeat,
                        "order": order_index,
                        "method": method,
                        "total_us": int(fields[5]),
                        "words_consumed": int(fields[6]),
                        "checksum": fields[7],
                    }
                    raw_rows.append(row)
                    point_rows.append(row)
                    write_rows(raw_path, RAW_FIELDS, raw_rows)
                    print(
                        f"  r{repeat} {method}: "
                        f"{int(fields[5]) / 1000:.3f} ms",
                        flush=True,
                    )

            for method in METHODS:
                rows = [row for row in point_rows if row["method"] == method]
                signatures = {
                    (row["words_consumed"], row["checksum"]) for row in rows
                }
                if len(signatures) != 1:
                    raise RuntimeError(
                        f"unstable result for {method}, sigma={sigma}, "
                        f"K={target_k}, n={n}"
                    )
                values = [row["total_us"] for row in rows]
                summary_rows.append({
                    "experiment": experiment,
                    "sigma": sigma,
                    "n": n,
                    "target_k": target_k,
                    "parent_limit": parent_limit,
                    "method": method,
                    "median_us": statistics.median(values),
                    "min_us": min(values),
                    "max_us": max(values),
                    "words_consumed": rows[0]["words_consumed"],
                    "checksum": rows[0]["checksum"],
                })
            write_rows(summary_path, SUMMARY_FIELDS, summary_rows)


if __name__ == "__main__":
    main()
