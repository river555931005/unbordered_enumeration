#!/usr/bin/env python3
"""Compare no-LCP Master before/after shared factor-boundary crossing."""

from __future__ import annotations

import argparse
import csv
import subprocess
from pathlib import Path


PHASES = [
    "scratch_reset_ns", "doubled_text_ns", "coverage_init_ns",
    "sa_build_ns", "plcp_build_ns", "lcp_build_ns",
    "lz_factor_postprocess_ns", "lz_bucket_init_ns", "lz_crossing_ns",
    "lz_propagation_ns", "indicator_finish_ns", "rotation_scan_ns",
    "output_materialization_ns",
]
FIELDS = [
    "source", "sigma", "n", "target_k", "seed", "prepared_words",
    "method", "total_us", "words_consumed", "checksum", *PHASES,
    "unclassified_ns",
]


def invoke(command: list[str], timeout: float) -> list[str]:
    result = subprocess.run(
        command, check=True, capture_output=True, text=True, timeout=timeout
    )
    return result.stdout.strip().splitlines()[-1].split(",")


def save(path: Path, rows: list[dict[str, object]]) -> None:
    with path.open("w", newline="", encoding="utf-8") as output:
        writer = csv.DictWriter(output, fieldnames=FIELDS)
        writer.writeheader()
        writer.writerows(rows)


def load_prepared(path: Path) -> dict[int, int]:
    prepared: dict[int, int] = {}
    with path.open(newline="", encoding="utf-8") as source:
        for row in csv.DictReader(source):
            if row["method"] == "master-no-lcp":
                prepared[int(row["n"])] = int(row["prepared_words"])
    return prepared


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--exe", required=True)
    parser.add_argument("--reference-csv", required=True)
    parser.add_argument("--output", required=True)
    parser.add_argument("--points", nargs="+", type=int,
                        default=[4096, 16384, 65536])
    parser.add_argument("--sigma", type=int, default=3)
    parser.add_argument("--seed", type=int, default=104729)
    parser.add_argument("--timeout", type=float, default=7200.0)
    args = parser.parse_args()

    exe = str(Path(args.exe).resolve())
    output = Path(args.output).resolve()
    prepared_by_n = load_prepared(Path(args.reference_csv).resolve())
    methods = [
        "master-no-lcp", "master-shared-crossing",
        "master-no-lcp-profile", "master-shared-crossing-profile",
    ]
    rows: list[dict[str, object]] = []

    for point in args.points:
        prepared = prepared_by_n[point]
        base = [exe, str(point), str(point), str(args.seed),
                "--sigma", str(args.sigma)]
        checksums: set[str] = set()
        print(f"n=K={point} prepared={prepared}", flush=True)
        for method in methods:
            fields = invoke(
                base + ["--method", method,
                        "--prepared-words", str(prepared)],
                args.timeout,
            )
            row: dict[str, object] = {
                "source": "duval-k-output-stream-lz-crossing-comparison",
                "sigma": fields[3], "n": fields[0], "target_k": fields[1],
                "seed": fields[2], "prepared_words": prepared,
                "method": fields[4], "total_us": fields[5],
                "words_consumed": fields[6], "checksum": fields[7],
            }
            checksums.add(fields[7])
            if len(fields) > 8:
                values = [int(value) for value in fields[8:]]
                for name, value in zip(PHASES, values):
                    row[name] = value
                row["unclassified_ns"] = int(fields[5]) * 1000 - sum(values)
            rows.append(row)
            save(output, rows)
            print(f"  {method}: {int(fields[5]) / 1_000_000:.6f}s "
                  f"checksum={fields[7]}", flush=True)
        if len(checksums) != 1:
            raise RuntimeError(f"checksum mismatch at n=K={point}")


if __name__ == "__main__":
    main()
