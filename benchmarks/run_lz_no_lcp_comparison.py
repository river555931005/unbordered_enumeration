#!/usr/bin/env python3
"""Compare the established LCP-based Master with the no-LCP LZ parser.

Duval preparation is performed once per (n, K) and excluded from every method
time.  The CSV is rewritten after every completed method so a long run always
leaves all results obtained so far on disk.
"""

from __future__ import annotations

import argparse
import csv
import subprocess
from pathlib import Path


PHASES = [
    "scratch_reset_ns",
    "doubled_text_ns",
    "coverage_init_ns",
    "sa_build_ns",
    "plcp_build_ns",
    "lcp_build_ns",
    "lz_factor_postprocess_ns",
    "lz_bucket_init_ns",
    "lz_crossing_ns",
    "lz_propagation_ns",
    "indicator_finish_ns",
    "rotation_scan_ns",
    "output_materialization_ns",
]

FIELDS = [
    "source", "sigma", "n", "target_k", "seed", "prepared_words",
    "method", "total_us", "words_consumed", "checksum", *PHASES,
    "unclassified_ns",
]


def invoke(command: list[str], timeout: float) -> list[str]:
    completed = subprocess.run(
        command, check=True, capture_output=True, text=True, timeout=timeout
    )
    line = completed.stdout.strip().splitlines()[-1]
    return line.split(",")


def save(path: Path, rows: list[dict[str, object]]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("w", newline="", encoding="utf-8") as output:
        writer = csv.DictWriter(output, fieldnames=FIELDS)
        writer.writeheader()
        writer.writerows(rows)


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--exe", required=True)
    parser.add_argument("--output", required=True)
    parser.add_argument("--sigma", type=int, default=3)
    parser.add_argument("--seed", type=int, default=104729)
    parser.add_argument(
        "--points", nargs="+", type=int, default=[4096, 16384, 65536],
        help="Values used for both n and K.",
    )
    parser.add_argument("--timeout", type=float, default=7200.0)
    args = parser.parse_args()

    exe = str(Path(args.exe).resolve())
    output = Path(args.output).resolve()
    rows: list[dict[str, object]] = []
    methods = [
        "master", "master-no-lcp",
        "master-profile", "master-no-lcp-profile",
    ]

    for point in args.points:
        base = [exe, str(point), str(point), str(args.seed),
                "--sigma", str(args.sigma)]
        prepared_fields = invoke(base + ["--method", "prepare"], args.timeout)
        prepared_words = prepared_fields[5]
        print(f"n=K={point} prepared={prepared_words}", flush=True)

        point_checksums: set[str] = set()
        for method in methods:
            fields = invoke(
                base + ["--method", method,
                        "--prepared-words", prepared_words],
                args.timeout,
            )
            row: dict[str, object] = {
                "source": "duval-k-output-stream-lz-parser-comparison",
                "sigma": fields[3],
                "n": fields[0],
                "target_k": fields[1],
                "seed": fields[2],
                "prepared_words": prepared_words,
                "method": fields[4],
                "total_us": fields[5],
                "words_consumed": fields[6],
                "checksum": fields[7],
            }
            point_checksums.add(fields[7])
            if len(fields) > 8:
                values = [int(value) for value in fields[8:]]
                for name, value in zip(PHASES, values):
                    row[name] = value
                classified = sum(values)
                row["unclassified_ns"] = int(fields[5]) * 1000 - classified
            rows.append(row)
            save(output, rows)
            print(f"  {method}: {int(fields[5]) / 1_000_000:.6f}s "
                  f"checksum={fields[7]}", flush=True)

        if len(point_checksums) != 1:
            raise RuntimeError(f"checksum mismatch at n=K={point}")


if __name__ == "__main__":
    main()
