#!/usr/bin/env python3
"""Run full per-word Duval enumeration for the requested target counts.

Unlike the common-target recognizer benchmark, each method scans every
rotation of every Duval word up to and including the word that crosses K.
The final word is never truncated at the K-th output.
"""

import argparse
import csv
import itertools
import os
import random
import subprocess
import time


def run_one(executable, n, target, seed, sigma, timeout):
    command = [os.path.abspath(executable), str(n), str(target), str(seed),
               "--sigma", str(sigma)]
    result = subprocess.run(command, capture_output=True, text=True,
                            timeout=timeout)
    if result.returncode != 0:
        raise RuntimeError(result.stderr.strip() or result.stdout.strip())
    lines = [line.strip() for line in result.stdout.splitlines() if line.strip()]
    if len(lines) != 1:
        raise RuntimeError(f"unexpected benchmark output: {result.stdout!r}")
    fields = lines[0].split(",")
    if len(fields) != 13:
        raise RuntimeError(f"unexpected field count {len(fields)}: {lines[0]}")
    return fields


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--executable", default="build-win/duval_full_enumeration.exe")
    parser.add_argument("--out", default="benchmarks/duval_full_enumeration_results.csv")
    parser.add_argument("--sigma", type=int, default=26)
    parser.add_argument("--lengths", type=int, nargs="*",
                        default=[256, 512, 1024, 2048])
    parser.add_argument("--targets", type=int, nargs="*",
                        default=[256, 512, 1024, 2048, 3072, 4096])
    parser.add_argument("--seeds", type=int, nargs="*", default=[104729])
    parser.add_argument("--timeout", type=float, default=600.0)
    parser.add_argument("--shuffle-seed", type=int, default=20260817)
    args = parser.parse_args()

    tasks = list(itertools.product(args.lengths, args.targets, args.seeds))
    random.Random(args.shuffle_seed).shuffle(tasks)
    columns = [
        "source", "sigma", "n", "target_k", "seed", "duval_words",
        "candidates_scanned", "outputs_collected", "trace_setup_us",
        "output_hash", "nielsen_full_us", "main_lorentz_full_us",
        "nss_full_us", "master_optimized_full_us",
    ]
    os.makedirs(os.path.dirname(args.out) or ".", exist_ok=True)
    started = time.time()
    with open(args.out, "w", newline="") as handle:
        writer = csv.writer(handle)
        writer.writerow(columns)
        for index, (n, target, seed) in enumerate(tasks, start=1):
            fields = run_one(args.executable, n, target, seed, args.sigma,
                             args.timeout)
            if tuple(map(int, fields[:3])) != (n, target, seed):
                raise RuntimeError("benchmark metadata disagrees with task")
            # executable emits n,K,seed,sigma,words,candidates,outputs,setup,
            # hash,nielsen,main,nss,master
            writer.writerow([
                "duval-full", fields[3], fields[0], fields[1], fields[2],
                fields[4], fields[5], fields[6], fields[7], fields[8],
                fields[9], fields[10], fields[11], fields[12],
            ])
            handle.flush()
            elapsed = time.time() - started
            print(f"[{index}/{len(tasks)}] {elapsed:.1f}s: n={n} K={target}",
                  flush=True)
    print(f"wrote {len(tasks)} rows to {args.out}")


if __name__ == "__main__":
    main()
