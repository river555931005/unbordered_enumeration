#!/usr/bin/env python3
"""Driver for the v2 unbordered-rotation sweep.

Design points that exist because the v1 harness lacked them:

* One process per (method, family, sigma, n, seed, mode).  v1 ran every method
  inside a single process, so whichever method drew first paid the page faults
  and arena growth for a 100 MB allocation and the rest ran on a warm heap.
  Three seeds gave three of the 720 possible orders, which cannot average that
  away.
* Process-level shuffling of the whole task list, not a six-element shuffle.
* Cross-binary hash verification actually executed.  v1's README described this
  check; no script in the repository performed it.
* A per-process deadline, so an O(n^2) method on an adversarial family degrades
  to missing rows instead of stalling the run.
* Tuning and evaluation seeds are disjoint, because `auto` carries a fitted
  threshold and v1 fitted it on the same lengths the results were reported at.
"""

import argparse
import collections
import csv
import itertools
import os
import platform
import random
import subprocess
import sys
import time

# Seeds 0-5 tune, 6-11 evaluate.  Only evaluation seeds may be quoted for the
# Auto backend, whose heuristic was fitted against this same input distribution.
TUNING_SEEDS = [104729, 155921, 206369, 262147, 314159, 373587]
EVAL_SEEDS = [401017, 452939, 512827, 573259, 631657, 694847]

LENGTHS = [1000, 4000, 16000, 64000, 256000, 1024000]

# (family, sigma).  Fibonacci, Thue-Morse and almost-unary are binary by
# construction, so the sigma axis only varies the two random families.
COMBOS = [
    ("uniform", 2),
    ("uniform", 3),
    ("uniform", 4),
    ("uniform", 26),
    ("near_periodic", 3),
    ("fibonacci", 2),
    ("thue_morse", 2),
    ("almost_unary", 2),
]

OPTIMIZED_METHODS = [
    "kmp", "kmp_fast", "naive", "nielsen",
    "lz", "main_lorentz", "lyndon_tree", "nss", "auto",
]
ORIGINAL_METHODS = ["original", "kmp"]

# Two budgets, because two different things are being bought.
#
# FULL_COVERAGE_BUDGET buys the S = n operating point -- every rotation of the
# word, which is what the implicit representation exists for.  It costs n^2
# character operations for a per-rotation method, so it is affordable only up
# to n ~ 22000.
#
# SCAN_BUDGET buys the crossover region above that.  The crossover sits near
# S* ~ 100, so a window of a few hundred to a few thousand rotations brackets
# it with room to spare; pushing S to n at n = 1e6 would cost ~1e12 character
# operations for one measurement and buy nothing the model does not already
# give.  Equal S*n also means every length does the same amount of work.
FULL_COVERAGE_BUDGET = 120_000_000
SCAN_BUDGET = 100_000_000

# Materializing S accepted rotations of length n costs Theta(S*n) memory, which
# is why it is a separate axis rather than part of the primary measurement.
MATERIALIZE_BUDGET = 256 * 1024 * 1024

# Above this length the per-task cost is dominated by the largest scan point,
# so the seed count and repeat count drop.  The crossover itself is pinned down
# at the smaller lengths where full coverage is affordable; the large lengths
# only have to confirm that S* stays flat.
LARGE_N = 128_000


def scan_cap(n, scan_budget=SCAN_BUDGET):
    if n * n <= FULL_COVERAGE_BUDGET:
        return n
    return max(1, min(n, scan_budget // n))


def seeds_for(n, args):
    if args.single_seed:
        return [TUNING_SEEDS[0]]
    count = args.seeds if n < LARGE_N else max(2, (args.seeds * 3 + 4) // 5)
    return list(TUNING_SEEDS[:count]) + list(EVAL_SEEDS[:count])


def repeats_for(n, args):
    return args.repeats if n < LARGE_N else max(1, args.repeats - 1)


def build_tasks(args):
    combos = COMBOS
    if args.families:
        wanted = set(args.families)
        combos = [c for c in COMBOS if c[0] in wanted or f"{c[0]}:{c[1]}" in wanted]
    tasks = []
    for (family, sigma), n in itertools.product(combos, args.lengths):
        for seed in seeds_for(n, args):
            role = "tuning" if seed in TUNING_SEEDS else "eval"
            common = dict(family=family, sigma=sigma, n=n, seed=seed, role=role,
                          repeats=repeats_for(n, args))
            for method in OPTIMIZED_METHODS:
                if args.target_count:
                    tasks.append(dict(binary="optimized", method=method, mode="target",
                                      max_scan=n, target_count=args.target_count, **common))
                else:
                    tasks.append(dict(binary="optimized", method=method, mode="decide",
                                      max_scan=scan_cap(n, args.scan_budget), **common))
            if args.with_original:
                for method in ORIGINAL_METHODS:
                    if args.target_count:
                        tasks.append(dict(binary="original", method=method, mode="target",
                                          max_scan=n, target_count=args.target_count, **common))
                    else:
                        tasks.append(dict(binary="original", method=method, mode="decide",
                                          max_scan=scan_cap(n, args.scan_budget), **common))
            if args.materialize and not args.target_count:
                cap = max(1, min(scan_cap(n), MATERIALIZE_BUDGET // n))
                for method in OPTIMIZED_METHODS:
                    tasks.append(dict(binary="optimized", method=method,
                                      mode="materialize", max_scan=cap, **common))
    return tasks


def command_for(task, args):
    if args.counted:
        binary = args.counted_binary
    else:
        binary = args.optimized if task["binary"] == "optimized" else args.original
    # CreateProcess rejects relative paths written with forward slashes, which
    # is what a POSIX-style shell hands us on Windows.
    binary = os.path.normpath(os.path.abspath(binary))
    return [
        binary, "run",
        "--method", task["method"],
        "--family", task["family"],
        "--sigma", str(task["sigma"]),
        "--n", str(task["n"]),
        "--seed", str(task["seed"]),
        "--mode", task["mode"],
        "--repeats", str(task["repeats"]),
        "--max-scan", str(task["max_scan"]),
        *( ["--target-count", str(task["target_count"])]
           if task.get("target_count") else [] ),
        "--deadline-sec", str(args.deadline),
        "--min-span-ms", str(args.min_span_ms),
        "--platform", args.platform,
        "--pin-core", str(args.pin_core),
    ]


def run_task(task, args):
    command = command_for(task, args)
    note = None
    try:
        result = subprocess.run(command, capture_output=True, text=True,
                                timeout=args.hard_timeout)
        stdout, returncode = result.stdout, result.returncode
        stderr = result.stderr
    except subprocess.TimeoutExpired as expired:
        # A single scan point can outrun any in-process deadline: naive is
        # quadratic per candidate on Sturmian input, so one point at n = 1e6 is
        # ~1e14 character operations.  Keep the scan points that did finish and
        # record the truncation rather than losing the task.
        stdout = expired.stdout or ""
        if isinstance(stdout, bytes):
            stdout = stdout.decode(errors="replace")
        stderr, returncode, note = "", 0, "hard timeout"
    if returncode != 0:
        return None, f"exit {returncode}: {stderr.strip()}", note
    rows = []
    for line in stdout.splitlines():
        line = line.strip()
        if not line or line.startswith("platform,"):
            continue
        fields = line.split(",")
        if len(fields) == len(columns_for(args)):
            rows.append(fields)
    return rows, None, note


def columns_for(args):
    return COUNTED_COLUMNS if args.counted else COLUMNS


COLUMNS = ["platform", "build", "method", "family", "sigma", "n", "seed", "mode",
           "scan", "repeat", "ns_per_op", "inner_iters", "accept_count",
           "word_hash", "accept_hash"]

# The counted binary emits exact operation counts and no timings, so it carries
# its own schema.  Running it is cheap and order-independent: nothing about it
# is a wall-clock measurement.
COUNTED_COLUMNS = ["platform", "build", "method", "family", "sigma", "n", "seed",
                   "mode", "scan", "accept_count", "word_hash", "accept_hash",
                   "char_cmp", "cells", "coverage_marks", "coverage_probes",
                   "repetitions", "lz_factors", "ml_calls", "sa_calls",
                   "heuristic_chars"]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--optimized", default="build-win/scan_sweep_bench.exe")
    parser.add_argument("--original", default="build-win/scan_sweep_bench_original.exe")
    parser.add_argument("--out", default="benchmarks/scan_sweep_results.csv")
    parser.add_argument("--platform", default=platform.system().lower())
    parser.add_argument("--repeats", type=int, default=3)
    parser.add_argument("--seeds", type=int, default=6,
                        help="seeds taken from each of the tuning and eval pools")
    parser.add_argument("--single-seed", action="store_true",
                        help="use one deterministic tuning seed at every length")
    parser.add_argument("--lengths", type=int, nargs="*", default=LENGTHS)
    parser.add_argument("--families", nargs="*", default=None,
                        help="restrict to these families, or family:sigma pairs")
    parser.add_argument("--scan-budget", type=int, default=SCAN_BUDGET,
                        help="S_max * n ceiling above the full-coverage range")
    parser.add_argument("--deadline", type=float, default=60.0,
                        help="in-process budget, checked between scan points")
    parser.add_argument("--hard-timeout", type=float, default=180.0,
                        help="wall-clock kill, for a single scan point that "
                             "outruns the in-process deadline")
    parser.add_argument("--min-span-ms", type=float, default=5.0)
    parser.add_argument("--pin-core", type=int, default=2,
                        help="core the measured process pins itself to; "
                             "-1 disables pinning")
    parser.add_argument("--with-original", action="store_true")
    parser.add_argument("--counted", action="store_true",
                        help="collect operation counts instead of timings")
    parser.add_argument("--counted-binary",
                        default="build-win/scan_sweep_bench_counted.exe")
    parser.add_argument("--materialize", action="store_true")
    parser.add_argument("--target-count", type=int, default=0,
                        help="secondary mode: stop after K accepted rotations")
    parser.add_argument("--shuffle-seed", type=int, default=20260808)
    args = parser.parse_args()
    if args.counted:
        # The counted binary is built from current sources only; there is no
        # instrumented Original, and repeats would just restate the same
        # deterministic counts.
        args.with_original = False
        args.repeats = 1

    tasks = build_tasks(args)
    random.Random(args.shuffle_seed).shuffle(tasks)

    print(f"{len(tasks)} tasks", flush=True)
    started = time.time()

    # (family, sigma, n, seed, mode, scan) -> (word_hash, accept_hash, method)
    witness = {}
    mismatches = []
    failures = []
    truncated = []
    written = 0

    os.makedirs(os.path.dirname(args.out) or ".", exist_ok=True)
    columns = columns_for(args)
    with open(args.out, "w", newline="") as handle:
        writer = csv.writer(handle)
        writer.writerow(columns + ["role"])

        for index, task in enumerate(tasks, start=1):
            rows, error, note = run_task(task, args)
            if note:
                truncated.append(task)
            if error is not None:
                failures.append((task, error))
                continue
            for row in rows:
                record = dict(zip(columns, row))
                key = (record["family"], record["sigma"], record["n"],
                       record["seed"], record["mode"], record["scan"])
                signature = (record["word_hash"], record["accept_hash"])
                if key in witness:
                    if witness[key][:2] != signature:
                        mismatches.append((key, witness[key], signature, record["method"]))
                else:
                    witness[key] = signature + (record["method"],)
                writer.writerow(row + [task["role"]])
                written += 1
            handle.flush()

            if index % 50 == 0 or index == len(tasks):
                elapsed = time.time() - started
                rate = elapsed / index
                print(f"[{index}/{len(tasks)}] {elapsed/60:.1f} min elapsed, "
                      f"~{rate*(len(tasks)-index)/60:.1f} min left, "
                      f"{written} rows, {len(mismatches)} mismatches, "
                      f"{len(failures)} failures, {len(truncated)} truncated",
                      flush=True)

    print(f"\nwrote {written} rows to {args.out}")
    if truncated:
        print(f"{len(truncated)} tasks truncated by the hard timeout "
              f"(scan points that finished were kept):")
        counts = collections.Counter(
            (t["method"], t["family"], t["n"]) for t in truncated)
        for (method, family, n), count in counts.most_common(10):
            print(f"  {method} on {family} at n={n}: {count}")
    if failures:
        print(f"{len(failures)} task failures:")
        for task, error in failures[:10]:
            print(f"  {task['binary']}/{task['method']} {task['family']}"
                  f"/{task['sigma']} n={task['n']} seed={task['seed']}: {error}")

    if mismatches:
        print(f"\nFAIL: {len(mismatches)} output mismatches across methods/binaries")
        for key, expected, observed, method in mismatches[:10]:
            print(f"  {key}: {method} gave {observed}, {expected[2]} gave {expected[:2]}")
        return 1

    print(f"output verification: {len(witness)} configurations, "
          f"all methods and binaries agree")
    return 0


if __name__ == "__main__":
    sys.exit(main())
