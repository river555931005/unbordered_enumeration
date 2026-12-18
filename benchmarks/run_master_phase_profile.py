#!/usr/bin/env python3
"""Profile the optimized Master/LZ phases under the streamed time-to-K workload."""

import argparse
import csv
import os
import subprocess


PHASES = (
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
)


def invoke(command, timeout):
    result = subprocess.run(command, capture_output=True, text=True,
                            timeout=timeout)
    if result.returncode != 0:
        raise RuntimeError(result.stderr.strip() or result.stdout.strip())
    lines = [line.strip() for line in result.stdout.splitlines() if line.strip()]
    if len(lines) != 1:
        raise RuntimeError(f"unexpected output: {result.stdout!r}")
    return lines[0].split(",")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--executable",
                        default="build-win/duval_k_output_stream_benchmark.exe")
    parser.add_argument("--out", required=True)
    parser.add_argument("--sigma", type=int, default=3)
    parser.add_argument("--lengths", type=int, nargs="+", required=True)
    parser.add_argument("--targets", type=int, nargs="+", required=True)
    parser.add_argument("--seed", type=int, default=104729)
    parser.add_argument("--prepare-timeout", type=float, default=3600.0)
    parser.add_argument("--profile-timeout", type=float, default=3600.0)
    args = parser.parse_args()

    exe = os.path.abspath(args.executable)
    columns = ["source", "sigma", "n", "target_k", "seed",
               "prepared_words", "total_us", "words_consumed", "checksum",
               *PHASES, "unclassified_ns"]
    os.makedirs(os.path.dirname(args.out) or ".", exist_ok=True)

    with open(args.out, "w", newline="") as handle:
        writer = csv.DictWriter(handle, fieldnames=columns)
        writer.writeheader()
        for target in args.targets:
            for length in args.lengths:
                base = [exe, str(length), str(target), str(args.seed),
                        "--sigma", str(args.sigma)]
                prepared = invoke(base + ["--method", "prepare"],
                                  args.prepare_timeout)
                prepared_words = prepared[5]
                fields = invoke(
                    base + ["--method", "master-profile", "--prepared-words",
                            prepared_words],
                    args.profile_timeout,
                )
                if len(fields) != 21:
                    raise RuntimeError(f"unexpected profile field count: {len(fields)}")
                phase_values = [int(value) for value in fields[8:]]
                total_ns = int(fields[5]) * 1000
                row = {
                    "source": "duval-k-output-stream-master-profile",
                    "sigma": fields[3], "n": fields[0], "target_k": fields[1],
                    "seed": fields[2], "prepared_words": prepared_words,
                    "total_us": fields[5], "words_consumed": fields[6],
                    "checksum": fields[7],
                    "unclassified_ns": total_ns - sum(phase_values),
                }
                row.update(dict(zip(PHASES, phase_values)))
                writer.writerow(row)
                handle.flush()
                print(f"n={length} K={target} prepared={prepared_words} "
                      f"total_us={fields[5]}", flush=True)


if __name__ == "__main__":
    main()
