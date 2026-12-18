#!/usr/bin/env python3
"""Large-n time-to-K benchmark with independently timed methods."""

import argparse
import csv
import os
import subprocess
import time


METHODS = ("nielsen", "main", "nss", "master")


def invoke(command, timeout):
    try:
        result = subprocess.run(command, capture_output=True, text=True,
                                timeout=timeout)
    except subprocess.TimeoutExpired:
        return None, "timeout"
    if result.returncode != 0:
        message = result.stderr.strip() or result.stdout.strip() or "failed"
        return None, message.replace(",", ";")
    lines = [line.strip() for line in result.stdout.splitlines() if line.strip()]
    if len(lines) != 1:
        return None, "unexpected output"
    return lines[0].split(","), "ok"


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--executable",
                        default="build-win/duval_k_output_stream_benchmark.exe")
    parser.add_argument("--out", required=True)
    parser.add_argument("--sigma", type=int, default=26)
    parser.add_argument("--lengths", type=int, nargs="+", required=True)
    parser.add_argument("--targets", type=int, nargs="+", required=True)
    parser.add_argument("--seed", type=int, default=104729)
    parser.add_argument("--prepare-timeout", type=float, default=1800.0)
    parser.add_argument("--method-timeout", type=float, default=600.0)
    parser.add_argument("--nielsen-timeout", type=float)
    parser.add_argument("--main-timeout", type=float)
    parser.add_argument("--nss-timeout", type=float)
    parser.add_argument("--master-timeout", type=float)
    args = parser.parse_args()

    exe = os.path.abspath(args.executable)
    columns = ["source", "sigma", "n", "target_k", "seed",
               "prepared_words"]
    for method in METHODS:
        columns.extend((f"{method}_us", f"{method}_status"))

    os.makedirs(os.path.dirname(args.out) or ".", exist_ok=True)
    tasks = [(n, k) for k in args.targets for n in args.lengths]
    started = time.time()
    with open(args.out, "w", newline="") as handle:
        writer = csv.DictWriter(handle, fieldnames=columns)
        writer.writeheader()
        for index, (n, target) in enumerate(tasks, 1):
            base = [exe, str(n), str(target), str(args.seed),
                    "--sigma", str(args.sigma)]
            prepared, prepare_status = invoke(
                base + ["--method", "prepare"], args.prepare_timeout
            )
            row = {"source": "duval-k-output-stream", "sigma": args.sigma,
                   "n": n, "target_k": target, "seed": args.seed,
                   "prepared_words": ""}
            if prepare_status != "ok":
                for method in METHODS:
                    row[f"{method}_us"] = ""
                    row[f"{method}_status"] = "prepare_" + prepare_status
            else:
                prepared_words = prepared[5]
                row["prepared_words"] = prepared_words
                for method in METHODS:
                    method_timeout = getattr(args, f"{method}_timeout")
                    if method_timeout is None:
                        method_timeout = args.method_timeout
                    fields, status = invoke(
                        base + ["--method", method, "--prepared-words",
                                prepared_words],
                        method_timeout,
                    )
                    row[f"{method}_us"] = fields[5] if status == "ok" else ""
                    row[f"{method}_status"] = status
            writer.writerow(row)
            handle.flush()
            print(f"[{index}/{len(tasks)}] {time.time()-started:.1f}s: "
                  f"n={n} K={target}", flush=True)
    print(f"wrote {len(tasks)} rows to {args.out}")


if __name__ == "__main__":
    main()
