"""Reproducible full-enumeration timings; never samples parents or outputs.

Compare medians use a warm-up plus repeated complete runs. Capacity probes use
one complete run per length and a stated per-run time budget. Timed-out probes
are killed, recorded as incomplete, and never reported as completed enumeration.
"""
import argparse
import csv
import hashlib
import json
import os
import platform
import random
import subprocess
import time
from datetime import datetime, timezone
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
METHODS = ("uniform", "nielsen", "lz-shared", "lz-stack")
MATRIX = {
    2: (12, 16, 20, 22, 24),
    3: (8, 10, 12, 14),
    4: (6, 8, 10, 12),
    5: (5, 7, 9, 10),
    8: (4, 5, 6, 7),
    12: (3, 4, 5, 6),
    16: (3, 4, 5, 6),
    26: (2, 3, 4, 5),
}


def expected_outputs(n, sigma):
    counts = [1]
    for m in range(1, n + 1):
        counts.append(sigma * counts[-1] - (counts[m // 2] if m % 2 == 0 else 0))
    return counts[-1]


def expected_parents(n, sigma):
    primitive = [0] * (n + 1)
    for m in range(1, n + 1):
        primitive[m] = sigma**m - sum(primitive[d] for d in range(1, m) if m % d == 0)
    return primitive[n] // n


def load_rows(path):
    if not path.exists():
        return []
    return [json.loads(line) for line in path.read_text(encoding="utf-8").splitlines() if line]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path, default=ROOT / "build-win/uniform_full_enumeration.exe")
    parser.add_argument("--out", type=Path,
                        default=ROOT / "benchmarks/results/uniform_full_2026-10-14")
    parser.add_argument("--phase", choices=("compare", "capacity", "controls", "all"), default="all")
    parser.add_argument("--sigmas", type=int, nargs="+", default=list(MATRIX))
    parser.add_argument("--methods", nargs="+", choices=METHODS, default=list(METHODS))
    parser.add_argument("--repeats", type=int, default=3)
    parser.add_argument("--budget", type=float, default=10.0,
                        help="seconds allowed for one complete capacity run")
    parser.add_argument("--compare-timeout", type=float, default=180.0,
                        help="wall time allowed for warm-up plus all comparison repeats")
    parser.add_argument("--retry-timeouts", action="store_true")
    parser.add_argument("--core", type=int, default=2)
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    raw = args.out / "raw.jsonl"
    rows = load_rows(raw)
    metadata = {
        "created_utc": datetime.now(timezone.utc).isoformat(),
        "platform": platform.platform(), "processor": platform.processor(),
        "processor_identifier": os.environ.get("PROCESSOR_IDENTIFIER"),
        "logical_processors": os.cpu_count(), "core": args.core,
        "executable": str(args.exe), "budget_seconds": args.budget,
        "executable_sha256": hashlib.sha256(args.exe.read_bytes()).hexdigest(),
        "sink_buffer_bytes": 8 * 1024 * 1024,
        "capacity_repeats": 1, "compare_repeats": args.repeats,
        "command": __import__("sys").argv,
        "sources": {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest()
                    for p in (ROOT / "src/uniform_enumeration.h",
                              ROOT / "src/nielsen_enumeration.h",
                              ROOT / "benchmarks/uniform_full_enumeration.cpp")},
    }
    metadata_path = args.out / f"metadata_{args.phase}_{time.time_ns()}.json"
    metadata_path.write_text(json.dumps(metadata, indent=2), encoding="utf-8")

    def existing(phase, sigma, n, method, sink="memory"):
        return next((r for r in reversed(rows) if
                     (r["phase"], r["sigma"], r["n"], r["method"], r["sink"]) ==
                     (phase, sigma, n, method, sink)), None)

    def run_case(phase, sigma, n, method, repeats, warmup, timeout, sink="memory"):
        prior = existing(phase, sigma, n, method, sink)
        if prior and not (args.retry_timeouts and prior["status"] == "timeout"):
            return prior
        command = [str(args.exe), "--n", str(n), "--sigma", str(sigma),
                   "--method", method, "--sink", sink, "--repeats", str(repeats),
                   "--warmup", str(warmup), "--core", str(args.core)]
        start = time.monotonic()
        row = dict(phase=phase, sigma=sigma, n=n, method=method, sink=sink,
                   expected_outputs=expected_outputs(n, sigma),
                   expected_parents=expected_parents(n, sigma), timeout_seconds=timeout)
        if phase == "capacity":
            row["capacity_budget_seconds"] = args.budget
        try:
            process = subprocess.run(command, capture_output=True, text=True, timeout=timeout)
            if process.returncode:
                row.update(status="error", stderr=process.stderr, stdout=process.stdout)
            else:
                row.update(json.loads(process.stdout))
                row["status"] = "ok"
                if row["outputs"] != row["expected_outputs"]:
                    raise RuntimeError("wrong complete output count")
                records = row["outputs"] if method == "nielsen" else row["expected_parents"]
                record_bytes = n if method == "nielsen" else n + ((n + 63) // 64) * 8
                if row["records"] != records or row["bytes"] != records * record_bytes:
                    raise RuntimeError("wrong full serialized output size")
                if method != "nielsen" and sink == "memory":
                    peers = [r for r in rows if r["status"] == "ok" and r["sigma"] == sigma
                             and r["n"] == n and r["method"] != "nielsen"
                             and r["sink"] == "memory"]
                    if any(r["digest"] != row["digest"] or r["bytes"] != row["bytes"]
                           for r in peers):
                        raise RuntimeError("compressed stream digests disagree")
        except subprocess.TimeoutExpired:
            row["status"] = "timeout"
        row["wall_seconds"] = time.monotonic() - start
        with raw.open("a", encoding="utf-8", newline="") as stream:
            stream.write(json.dumps(row) + "\n")
            stream.flush()
        rows.append(row)
        timing = f'{row["median_ns"]/1e9:.6f}s' if row["status"] == "ok" else row["status"]
        print(f"{phase} sigma={sigma} n={n} {method} {sink}: {timing}", flush=True)
        if row["status"] == "error":
            raise RuntimeError(row)
        return row

    if args.phase in ("compare", "all"):
        for sigma in args.sigmas:
            for n in MATRIX[sigma]:
                order = list(args.methods)
                random.Random(sigma * 1000 + n).shuffle(order)
                for method in order:
                    run_case("compare", sigma, n, method, args.repeats, 1,
                             max(args.compare_timeout, args.budget * (args.repeats + 1) * 2))

    if args.phase in ("capacity", "all"):
        for sigma in args.sigmas:
            for method in args.methods:
                successful = [r["n"] for r in rows if r["status"] == "ok"
                              and r["sigma"] == sigma and r["method"] == method
                              and r["sink"] == "memory"
                              and r["median_ns"] <= args.budget * 1e9]
                n = max(successful, default=MATRIX[sigma][0] - 1) + 1
                while True:
                    known = existing("compare", sigma, n, method)
                    if known and known["status"] == "ok" and known["median_ns"] > args.budget * 1e9:
                        print(f"capacity sigma={sigma} n={n} {method}: "
                              "already over budget in repeated comparison", flush=True)
                        break
                    row = run_case("capacity", sigma, n, method, 1, 0, args.budget + 2)
                    if row["status"] != "ok" or row["median_ns"] > args.budget * 1e9:
                        break
                    n += 1

    if args.phase in ("controls", "all"):
        for sigma in args.sigmas:
            n = MATRIX[sigma][-1]
            for method in args.methods:
                run_case("controls", sigma, n, method, args.repeats, 1, 90, sink="none")
            run_case("operations", sigma, n, "uniform-counted", 1, 0, 90)

    fields = sorted(set().union(*(r.keys() for r in rows)) - {"durations_ns"})
    with (args.out / "summary.csv").open("w", encoding="utf-8-sig", newline="") as stream:
        writer = csv.DictWriter(stream, fieldnames=fields, extrasaction="ignore")
        writer.writeheader()
        writer.writerows(rows)


if __name__ == "__main__":
    main()
