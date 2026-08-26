#!/usr/bin/env python3
"""Run the Duval-sequence common-target benchmark.

Unlike the single-word target mode, this runner advances through Duval's
fixed-length Lyndon-word sequence until K unbordered rotations have been
collected.  Consequently K may exceed n while every method still receives the
same ordered output trace.
"""

import argparse
import csv
import itertools
import os
import random
import subprocess
import time


METHOD_COLUMNS = [
    "kmp_us", "nielsen_us", "lz_us", "main_lorentz_us", "nss_us",
    "lyndon_tree_us", "auto_us",
]


def run_one(executable, n, target, seed, sigma, timeout):
    command = [
        os.path.abspath(executable), str(n), str(target), str(seed),
        "--duval", "--sigma", str(sigma),
    ]
    result = subprocess.run(
        command, capture_output=True, text=True, timeout=timeout,
    )
    if result.returncode != 0:
        raise RuntimeError(result.stderr.strip() or result.stdout.strip())
    lines = [line.strip() for line in result.stdout.splitlines() if line.strip()]
    if len(lines) != 1:
        raise RuntimeError(f"unexpected benchmark output: {result.stdout!r}")
    fields = lines[0].split(",")
    if len(fields) != 15:
        raise RuntimeError(f"unexpected field count {len(fields)}: {lines[0]}")
    return fields


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--executable", default="build-win/common_target_bench.exe")
    parser.add_argument("--out", default="benchmarks/duval_target_results.csv")
    parser.add_argument("--sigma", type=int, default=26)
    parser.add_argument("--lengths", type=int, nargs="*",
                        default=[256, 512, 1024, 2048])
    parser.add_argument("--targets", type=int, nargs="*",
                        default=[256, 512, 1024, 2048, 3072, 4096])
    parser.add_argument("--seeds", type=int, nargs="*", default=[104729])
    parser.add_argument("--timeout", type=float, default=180.0)
    parser.add_argument("--shuffle-seed", type=int, default=20260817)
    args = parser.parse_args()

    tasks = list(itertools.product(args.lengths, args.targets, args.seeds))
    random.Random(args.shuffle_seed).shuffle(tasks)
    columns = [
        "source", "sigma", "n", "target_k", "seed", "duval_words",
        "candidates_scanned", "trace_setup_us", "trace_hash", "output_hash",
        *METHOD_COLUMNS,
    ]
    os.makedirs(os.path.dirname(args.out) or ".", exist_ok=True)
    started = time.time()
    with open(args.out, "w", newline="") as handle:
        writer = csv.writer(handle)
        writer.writerow(columns)
        for index, (n, target, seed) in enumerate(tasks, start=1):
            fields = run_one(args.executable, n, target, seed, args.sigma,
                             args.timeout)
            # common_target_bench emits:
            # n,K,seed,duval_words,candidates,setup,trace_hash,output_hash,
            # kmp,nielsen,lz,main,nss,lyndon,auto
            if int(fields[0]) != n or int(fields[1]) != target or int(fields[2]) != seed:
                raise RuntimeError("benchmark metadata disagrees with task")
            writer.writerow([
                "duval", args.sigma, fields[0], fields[1], fields[2],
                fields[3], fields[4], fields[5], fields[6], fields[7],
                *fields[8:],
            ])
            handle.flush()
            elapsed = time.time() - started
            print(f"[{index}/{len(tasks)}] {elapsed:.1f}s: n={n} K={target} seed={seed}",
                  flush=True)

    print(f"wrote {len(tasks)} rows to {args.out}")


if __name__ == "__main__":
    main()
