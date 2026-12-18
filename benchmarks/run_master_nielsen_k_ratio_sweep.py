#!/usr/bin/env python3
"""Fresh-process fixed-output sweep for optimized Master versus Nielsen."""

from __future__ import annotations

import argparse
import csv
import json
import math
import random
import statistics
import subprocess
import time
from pathlib import Path


METHODS = ("master-sparse-transitions", "nielsen")
RAW_FIELDS = (
    "sigma", "n", "k_ratio", "target_k", "seed", "prepared_words",
    "repeat", "order", "method", "total_us", "words_consumed", "checksum",
)
SUMMARY_FIELDS = (
    "sigma", "n", "k_ratio", "target_k", "seed", "prepared_words",
    "method", "median_us", "min_us", "max_us", "mean_us", "stdev_us",
    "words_consumed", "checksum", "repeats",
)


def invoke(command: list[str], timeout: float) -> list[str]:
    result = subprocess.run(
        command,
        check=True,
        capture_output=True,
        text=True,
        timeout=timeout,
    )
    lines = [line.strip() for line in result.stdout.splitlines() if line.strip()]
    if len(lines) != 1:
        raise RuntimeError(
            f"expected exactly one output line, got {len(lines)}: {command}"
        )
    return lines[0].split(",")


def write_csv(path: Path, fields: tuple[str, ...], rows: list[dict]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = path.with_suffix(path.suffix + ".tmp")
    with temporary.open("w", newline="", encoding="utf-8") as handle:
        writer = csv.DictWriter(handle, fieldnames=fields)
        writer.writeheader()
        writer.writerows(rows)
    temporary.replace(path)


def parse_method_result(
    fields: list[str], *, n: int, target: int, seed: int, sigma: int,
    method: str, prepared_words: int,
) -> dict:
    if len(fields) != 8:
        raise RuntimeError(f"unexpected {method} output: {fields}")
    expected_prefix = [str(n), str(target), str(seed), str(sigma), method]
    if fields[:5] != expected_prefix:
        raise RuntimeError(
            f"{method} output metadata mismatch: expected {expected_prefix}, "
            f"got {fields[:5]}"
        )
    total_us = int(fields[5])
    words_consumed = int(fields[6])
    checksum = int(fields[7])
    if total_us < 0:
        raise RuntimeError(f"negative time from {method}")
    if words_consumed <= 0 or words_consumed > prepared_words:
        raise RuntimeError(
            f"invalid words_consumed={words_consumed} from {method}; "
            f"prepared_words={prepared_words}"
        )
    return {
        "total_us": total_us,
        "words_consumed": words_consumed,
        "checksum": checksum,
    }


def ratio_label(value: float) -> str:
    return f"{value:g}"


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--exe", required=True)
    parser.add_argument("--raw", required=True)
    parser.add_argument("--summary", required=True)
    parser.add_argument("--metadata", required=True)
    parser.add_argument("--lengths", nargs="+", type=int,
                        default=[16384, 32768, 65536])
    parser.add_argument("--ratios", nargs="+", type=float,
                        default=[0.25, 0.5, 1.0, 1.5, 2.0, 4.0])
    parser.add_argument("--sigma", type=int, default=3)
    parser.add_argument("--seed", type=int, default=104729)
    parser.add_argument("--repeats", type=int, default=5)
    parser.add_argument("--timeout", type=float, default=7200.0)
    args = parser.parse_args()

    exe = Path(args.exe).resolve()
    raw_path = Path(args.raw).resolve()
    summary_path = Path(args.summary).resolve()
    metadata_path = Path(args.metadata).resolve()
    if not exe.is_file():
        raise FileNotFoundError(exe)
    if args.repeats < 1:
        raise ValueError("--repeats must be positive")
    if args.sigma < 2 or args.sigma > 52:
        raise ValueError("--sigma must be in [2, 52]")
    if any(n < 2 or n % 2 for n in args.lengths):
        raise ValueError("all lengths must be positive and even")
    if any(not math.isfinite(ratio) or ratio <= 0 for ratio in args.ratios):
        raise ValueError("all K/n ratios must be positive and finite")

    points = []
    for n in args.lengths:
        for ratio in args.ratios:
            exact_target = n * ratio
            target = round(exact_target)
            if not math.isclose(target, exact_target, rel_tol=0, abs_tol=1e-9):
                raise ValueError(f"K=n*ratio is not integral: n={n}, ratio={ratio}")
            points.append((n, ratio, target))

    raw_rows: list[dict] = []
    summary_rows: list[dict] = []
    started = time.time()
    total_recorded_runs = len(points) * len(METHODS) * args.repeats
    completed_recorded_runs = 0

    metadata = {
        "protocol": "fresh-process fixed-output Master/Nielsen K-ratio sweep",
        "executable": str(exe),
        "methods": list(METHODS),
        "sigma": args.sigma,
        "lengths": args.lengths,
        "k_over_n": args.ratios,
        "seed": args.seed,
        "repeats": args.repeats,
        "timeout_seconds_per_process": args.timeout,
        "preparation_timed": False,
        "duval_generation_timed": False,
        "warmup": "one fresh unrecorded process per method and point",
        "recorded_processes": "fresh process; method order shuffled per repeat",
        "started_at_local": time.strftime("%Y-%m-%dT%H:%M:%S%z"),
    }
    metadata_path.parent.mkdir(parents=True, exist_ok=True)
    metadata_path.write_text(
        json.dumps(metadata, indent=2) + "\n", encoding="utf-8"
    )

    for point_index, (n, ratio, target) in enumerate(points, 1):
        ratio_text = ratio_label(ratio)
        base = [
            str(exe), str(n), str(target), str(args.seed),
            "--sigma", str(args.sigma),
        ]
        point_started = time.time()
        print(
            f"[{point_index}/{len(points)}] prepare n={n} K={target} "
            f"(K/n={ratio_text})",
            flush=True,
        )
        prepare_fields = invoke(base + ["--method", "prepare"], args.timeout)
        expected_prepare = [
            str(n), str(target), str(args.seed), str(args.sigma), "prepare",
        ]
        if len(prepare_fields) != 6 or prepare_fields[:5] != expected_prepare:
            raise RuntimeError(f"unexpected prepare output: {prepare_fields}")
        prepared_words = int(prepare_fields[5])
        if prepared_words <= 0:
            raise RuntimeError("prepare returned no Lyndon words")
        timed_base = base + ["--prepared-words", str(prepared_words)]
        print(f"  prepared_words={prepared_words}; warming methods", flush=True)

        for method in METHODS:
            warm_fields = invoke(timed_base + ["--method", method], args.timeout)
            parse_method_result(
                warm_fields, n=n, target=target, seed=args.seed,
                sigma=args.sigma, method=method,
                prepared_words=prepared_words,
            )

        point_rows: list[dict] = []
        for repeat in range(args.repeats):
            order = list(METHODS)
            random.Random(
                args.seed ^ n ^ target ^ (repeat * 0x9E3779B1)
            ).shuffle(order)
            for order_index, method in enumerate(order):
                fields = invoke(timed_base + ["--method", method], args.timeout)
                parsed = parse_method_result(
                    fields, n=n, target=target, seed=args.seed,
                    sigma=args.sigma, method=method,
                    prepared_words=prepared_words,
                )
                row = {
                    "sigma": args.sigma,
                    "n": n,
                    "k_ratio": ratio_text,
                    "target_k": target,
                    "seed": args.seed,
                    "prepared_words": prepared_words,
                    "repeat": repeat,
                    "order": order_index,
                    "method": method,
                    **parsed,
                }
                raw_rows.append(row)
                point_rows.append(row)
                write_csv(raw_path, RAW_FIELDS, raw_rows)
                completed_recorded_runs += 1
                print(
                    f"  r{repeat + 1}/{args.repeats} {method}: "
                    f"{parsed['total_us'] / 1000:.3f} ms "
                    f"({completed_recorded_runs}/{total_recorded_runs})",
                    flush=True,
                )

        for method in METHODS:
            rows = [row for row in point_rows if row["method"] == method]
            words_and_checksums = {
                (row["words_consumed"], row["checksum"]) for row in rows
            }
            if len(words_and_checksums) != 1:
                raise RuntimeError(
                    f"non-deterministic output for {method}, n={n}, K={target}: "
                    f"{words_and_checksums}"
                )
            values = [int(row["total_us"]) for row in rows]
            words_consumed, checksum = next(iter(words_and_checksums))
            summary_rows.append({
                "sigma": args.sigma,
                "n": n,
                "k_ratio": ratio_text,
                "target_k": target,
                "seed": args.seed,
                "prepared_words": prepared_words,
                "method": method,
                "median_us": statistics.median(values),
                "min_us": min(values),
                "max_us": max(values),
                "mean_us": statistics.mean(values),
                "stdev_us": statistics.stdev(values) if len(values) > 1 else 0,
                "words_consumed": words_consumed,
                "checksum": checksum,
                "repeats": len(values),
            })
        write_csv(summary_path, SUMMARY_FIELDS, summary_rows)
        print(
            f"  point complete in {(time.time() - point_started) / 60:.1f} min; "
            f"total {(time.time() - started) / 60:.1f} min",
            flush=True,
        )

    metadata["finished_at_local"] = time.strftime("%Y-%m-%dT%H:%M:%S%z")
    metadata["elapsed_seconds"] = time.time() - started
    metadata["raw_csv"] = str(raw_path)
    metadata["summary_csv"] = str(summary_path)
    metadata["completed_points"] = len(points)
    metadata["completed_recorded_runs"] = completed_recorded_runs
    metadata_path.write_text(
        json.dumps(metadata, indent=2) + "\n", encoding="utf-8"
    )
    print(f"wrote {raw_path}", flush=True)
    print(f"wrote {summary_path}", flush=True)
    print(f"wrote {metadata_path}", flush=True)


if __name__ == "__main__":
    main()

