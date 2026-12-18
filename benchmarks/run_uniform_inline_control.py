"""Sensitivity to allowing the full-output RAM adapter to inline.

The memory-observation barrier remains in both builds: every record is still
fully copied. Only the noinline attribute changes. No LZ timings are reused as
if they had been run with this adapter; these are separate controls.
"""
import argparse
import hashlib
import json
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CASES = ((2, 24), (3, 14), (4, 12), (5, 10), (8, 7), (12, 6), (16, 6), (26, 5))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--directory", type=Path,
                        default=ROOT / "benchmarks/results/uniform_full_2026-10-14")
    parser.add_argument("--exe", type=Path, default=ROOT / "build-win/uniform_full_inline.exe")
    args = parser.parse_args()
    primary = [json.loads(line) for line in (args.directory / "raw.jsonl").read_text(
        encoding="utf-8").splitlines() if line]
    output = args.directory / "inline_control.jsonl"
    previous = [json.loads(line) for line in output.read_text(encoding="utf-8").splitlines()] if output.exists() else []
    for sigma, n in CASES:
        for method in ("uniform", "nielsen"):
            if any((r["sigma"], r["n"], r["method"]) == (sigma, n, method) for r in previous):
                continue
            command = [str(args.exe), "--sigma", str(sigma), "--n", str(n),
                       "--method", method, "--sink", "memory", "--repeats", "5",
                       "--warmup", "1", "--core", "2"]
            run = subprocess.run(command, capture_output=True, text=True, timeout=90, check=True)
            row = json.loads(run.stdout)
            reference = next(r for r in primary if r["status"] == "ok" and r["phase"] == "compare"
                             and (r["sigma"], r["n"], r["method"]) == (sigma, n, method))
            assert all(row[k] == reference[k] for k in ("outputs", "records", "bytes", "digest"))
            row["control"] = "inline-output-adapter"
            row["executable_sha256"] = hashlib.sha256(args.exe.read_bytes()).hexdigest()
            with output.open("a", encoding="utf-8", newline="") as stream:
                stream.write(json.dumps(row) + "\n")
            print(f'inline sigma={sigma} n={n} {method}: {row["median_ns"]/1e9:.6f}s', flush=True)


if __name__ == "__main__":
    main()
