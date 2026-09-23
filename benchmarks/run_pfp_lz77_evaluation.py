#!/usr/bin/env python3
"""Compare the in-memory no-LCP parser with the official PFP-LZ77 pipeline.

PFP-LZ77 is kept as an external GPL program.  This harness measures both its
required Big-BWT prefix-free parsing stage and its LZ77 stage.  Inputs model the
Master workload: a word followed by a second copy and a '$' terminator.
"""

from __future__ import annotations

import argparse
import csv
import random
import re
import statistics
import subprocess
import time
from pathlib import Path


FIELDS = (
    "case", "n", "text_length", "repeat", "native_inner_repeats",
    "native_ns", "native_factor_count", "pfp_prepare_ns", "pfp_lz_wall_ns",
    "pfp_lz_internal_ns", "pfp_total_ns", "pfp_factor_count",
)


def make_word(case: str, n: int, seed: int) -> str:
    if case == "random":
        rng = random.Random(seed + n)
        return "".join(rng.choice("abc") for _ in range(n))
    if case == "periodic":
        motif = "abacabc"
        return (motif * ((n + len(motif) - 1) // len(motif)))[:n]
    raise ValueError(case)


def run(command: list[str], cwd: Path, timeout: float) -> tuple[int, str]:
    begin = time.perf_counter_ns()
    completed = subprocess.run(
        command, cwd=cwd, check=True, capture_output=True, text=True,
        timeout=timeout,
    )
    return time.perf_counter_ns() - begin, completed.stdout + completed.stderr


def native_inner_repeats(n: int) -> int:
    if n <= 2048:
        return 100
    if n <= 8192:
        return 30
    if n <= 32768:
        return 10
    return 3


def write_rows(path: Path, rows: list[dict[str, object]]) -> None:
    with path.open("w", newline="", encoding="utf-8") as output:
        writer = csv.DictWriter(output, fieldnames=FIELDS)
        writer.writeheader()
        writer.writerows(rows)


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--native-exe", type=Path, required=True)
    parser.add_argument("--pfp-prepare-exe", type=Path, required=True)
    parser.add_argument("--pfp-lz-exe", type=Path, required=True)
    parser.add_argument("--output-dir", type=Path, required=True)
    parser.add_argument("--points", nargs="+", type=int,
                        default=[512, 2048, 8192, 32768, 131072])
    parser.add_argument("--cases", nargs="+", choices=["random", "periodic"],
                        default=["random", "periodic"])
    parser.add_argument("--repeats", type=int, default=5)
    parser.add_argument("--seed", type=int, default=104729)
    parser.add_argument("--window", type=int, default=10)
    parser.add_argument("--modulus", type=int, default=100)
    parser.add_argument("--timeout", type=float, default=1800.0)
    args = parser.parse_args()

    native_exe = str(args.native_exe.resolve())
    prepare_exe = str(args.pfp_prepare_exe.resolve())
    pfp_lz_exe = str(args.pfp_lz_exe.resolve())
    args.output_dir = args.output_dir.resolve()
    args.output_dir.mkdir(parents=True, exist_ok=True)
    work = args.output_dir / "work"
    work.mkdir(exist_ok=True)
    rows: list[dict[str, object]] = []

    phrase_pattern = re.compile(r"phrase number:\s+(\d+)")
    elapsed_pattern = re.compile(r"Elapsed time \(s\):\s+([0-9.eE+-]+)")

    for case in args.cases:
        for n in args.points:
            text = make_word(case, n, args.seed)
            text = text + text + "$"
            canonical = work / f"{case}-n{n}.txt"
            canonical.write_bytes(text.encode("ascii"))
            inner = native_inner_repeats(n)
            print(f"case={case} n={n} text={len(text)}", flush=True)

            for repeat in range(args.repeats):
                native_wall_ns, native_output = run(
                    [native_exe, "no-lcp", str(canonical), str(inner)],
                    work, args.timeout,
                )
                native_fields = native_output.strip().splitlines()[-1].split(",")
                native_ns = float(native_fields[4])
                native_factors = int(native_fields[5])

                pfp_input = work / f"{case}-n{n}-r{repeat}.txt"
                pfp_input.write_bytes(text.encode("ascii"))
                prepare_ns, _ = run(
                    [prepare_exe, "-w", str(args.window), "-p",
                     str(args.modulus), str(pfp_input)],
                    work, args.timeout,
                )
                lz_wall_ns, lz_output = run(
                    [pfp_lz_exe, "-w", str(args.window), str(pfp_input)],
                    work, args.timeout,
                )
                phrase_matches = phrase_pattern.findall(lz_output)
                elapsed_matches = elapsed_pattern.findall(lz_output)
                if not phrase_matches or not elapsed_matches:
                    raise RuntimeError(f"cannot parse PFP output:\n{lz_output}")
                pfp_factors = int(phrase_matches[-1])
                pfp_internal_ns = float(elapsed_matches[-1]) * 1e9
                row = {
                    "case": case, "n": n, "text_length": len(text),
                    "repeat": repeat, "native_inner_repeats": inner,
                    "native_ns": native_ns,
                    "native_factor_count": native_factors,
                    "pfp_prepare_ns": prepare_ns,
                    "pfp_lz_wall_ns": lz_wall_ns,
                    "pfp_lz_internal_ns": pfp_internal_ns,
                    "pfp_total_ns": prepare_ns + lz_wall_ns,
                    "pfp_factor_count": pfp_factors,
                }
                rows.append(row)
                write_rows(args.output_dir / "raw.csv", rows)
                print(
                    f"  {repeat + 1}/{args.repeats}: native={native_ns / 1e6:.3f} ms "
                    f"pfp={row['pfp_total_ns'] / 1e6:.3f} ms "
                    f"factors={native_factors}/{pfp_factors} "
                    f"native-process={native_wall_ns / 1e6:.3f} ms",
                    flush=True,
                )

    summary_fields = (
        "case", "n", "text_length", "native_ms", "pfp_prepare_ms",
        "pfp_lz_wall_ms", "pfp_lz_internal_ms", "pfp_total_ms",
        "pfp_over_native", "native_factor_count", "pfp_factor_count",
    )
    summary: list[dict[str, object]] = []
    for case in args.cases:
        for n in args.points:
            group = [row for row in rows if row["case"] == case and row["n"] == n]
            med = lambda field: statistics.median(float(row[field]) for row in group) / 1e6
            native_ms = med("native_ns")
            pfp_total_ms = med("pfp_total_ns")
            summary.append({
                "case": case, "n": n, "text_length": group[0]["text_length"],
                "native_ms": native_ms,
                "pfp_prepare_ms": med("pfp_prepare_ns"),
                "pfp_lz_wall_ms": med("pfp_lz_wall_ns"),
                "pfp_lz_internal_ms": med("pfp_lz_internal_ns"),
                "pfp_total_ms": pfp_total_ms,
                "pfp_over_native": pfp_total_ms / native_ms,
                "native_factor_count": group[0]["native_factor_count"],
                "pfp_factor_count": group[0]["pfp_factor_count"],
            })

    with (args.output_dir / "summary.csv").open("w", newline="", encoding="utf-8") as output:
        writer = csv.DictWriter(output, fieldnames=summary_fields)
        writer.writeheader()
        writer.writerows(summary)

    report = [
        "# PFP-LZ77 evaluation for the Master workload",
        "",
        f"Official PFP-LZ77 pipeline, w={args.window}, p={args.modulus}, "
        f"{args.repeats} fresh-process repetitions; medians reported.",
        "Inputs are `word + word + '$'`. Native time is the in-process no-LCP "
        "parser kernel. PFP total includes required Big-BWT parsing and the "
        "PFP-LZ77 process.",
        "",
        "| case | n | text length | native no-LCP (ms) | PFP prepare (ms) | "
        "PFP LZ wall (ms) | PFP total (ms) | PFP/native | factors native/PFP |",
        "|---|---:|---:|---:|---:|---:|---:|---:|---:|",
    ]
    for row in summary:
        report.append(
            f"| {row['case']} | {row['n']} | {row['text_length']} | "
            f"{row['native_ms']:.4f} | {row['pfp_prepare_ms']:.3f} | "
            f"{row['pfp_lz_wall_ms']:.3f} | {row['pfp_total_ms']:.3f} | "
            f"{row['pfp_over_native']:.1f}x | "
            f"{row['native_factor_count']}/{row['pfp_factor_count']} |"
        )
    report += [
        "",
        "The PFP internal LZ timer excludes prefix-free parsing and process/file "
        "overhead; it is retained in summary.csv but is not the replacement cost.",
    ]
    (args.output_dir / "report.md").write_text("\n".join(report) + "\n", encoding="utf-8")
    print(f"wrote {args.output_dir / 'report.md'}", flush=True)


if __name__ == "__main__":
    main()
