#!/usr/bin/env python3
"""Length sweep for Nielsen and the two complete Master backends."""

from __future__ import annotations

import argparse
import csv
import random
import statistics
import subprocess
from pathlib import Path


METHODS = ("nielsen", "master-shared-crossing", "master-sparse-transitions")
RAW_FIELDS = (
    "sigma", "n", "target_k", "seed", "prepared_words", "repeat",
    "order", "method", "total_us", "words_consumed", "checksum",
)
SUMMARY_FIELDS = (
    "sigma", "n", "target_k", "prepared_words", "method", "median_us",
    "min_us", "max_us", "words_consumed", "checksum",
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
    parser.add_argument("--k", type=int, default=1024)
    parser.add_argument("--sigma", type=int, default=3)
    parser.add_argument("--seed", type=int, default=104729)
    parser.add_argument("--repeats", type=int, default=5)
    parser.add_argument("--timeout", type=float, default=1800.0)
    parser.add_argument("--methods", nargs="+", choices=METHODS,
                        default=list(METHODS))
    parser.add_argument("--prepared-words", type=int, default=0,
                        help="reuse a separately verified preparation count")
    args = parser.parse_args()

    exe = str(Path(args.exe).resolve())
    raw_path = Path(args.raw).resolve()
    summary_path = Path(args.summary).resolve()
    raw_rows: list[dict] = []
    summary_rows: list[dict] = []

    for n in args.lengths:
        base = [exe, str(n), str(args.k), str(args.seed),
                "--sigma", str(args.sigma)]
        prepared = (str(args.prepared_words) if args.prepared_words > 0 else
                    invoke(base + ["--method", "prepare"], args.timeout)[5])
        timed_base = base + ["--prepared-words", prepared]
        print(f"n={n} prepared={prepared}", flush=True)

        for method in args.methods:
            invoke(timed_base + ["--method", method], args.timeout)

        point_rows: list[dict] = []
        for repeat in range(args.repeats):
            order = list(args.methods)
            random.Random(args.seed ^ n ^ repeat).shuffle(order)
            for order_index, method in enumerate(order):
                fields = invoke(
                    timed_base + ["--method", method], args.timeout)
                row = {
                    "sigma": args.sigma, "n": n, "target_k": args.k,
                    "seed": args.seed, "prepared_words": prepared,
                    "repeat": repeat, "order": order_index, "method": method,
                    "total_us": int(fields[5]),
                    "words_consumed": int(fields[6]), "checksum": fields[7],
                }
                raw_rows.append(row)
                point_rows.append(row)
                write_rows(raw_path, RAW_FIELDS, raw_rows)
                print(f"  r{repeat} {method}: {int(fields[5]) / 1000:.3f} ms",
                      flush=True)

        masters = [row for row in point_rows
                   if row["method"].startswith("master-")]
        if len({(row["words_consumed"], row["checksum"])
                for row in masters}) > 1:
            raise RuntimeError(f"complete Master mismatch at n={n}")
        for method in args.methods:
            rows = [row for row in point_rows if row["method"] == method]
            values = [row["total_us"] for row in rows]
            summary_rows.append({
                "sigma": args.sigma, "n": n, "target_k": args.k,
                "prepared_words": prepared, "method": method,
                "median_us": statistics.median(values),
                "min_us": min(values), "max_us": max(values),
                "words_consumed": rows[0]["words_consumed"],
                "checksum": rows[0]["checksum"],
            })
        write_rows(summary_path, SUMMARY_FIELDS, summary_rows)


if __name__ == "__main__":
    main()
