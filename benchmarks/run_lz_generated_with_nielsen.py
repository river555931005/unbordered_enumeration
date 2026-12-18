#!/usr/bin/env python3
"""Overlay measured bounded-memory Nielsen explicit output on archived LZ plots."""
import argparse
import csv
import hashlib
import json
import math
import statistics
import subprocess
import time
from pathlib import Path

from run_lz_factorial_generated import METHODS, memory

HEADER = ["n", "sigma", "samples", "repeats", "seed", "total_ns", "min_repeat_ns",
          "max_repeat_ns", "outputs", "checksum", "input_hash", "trials",
          "generation_ns", "expansion_ns", "ns_per_output", "explicit_bytes"]


def read_csv(path):
    if not path.exists():
        return []
    with path.open(encoding="utf-8", newline="") as source:
        return list(csv.DictReader(source))


def save_csv(path, rows):
    with path.open("w", encoding="utf-8", newline="") as target:
        writer = csv.DictWriter(target, fieldnames=list(rows[0]) if rows else HEADER)
        writer.writeheader()
        writer.writerows(rows)


def analyze(output, lz_dir, rows, sigmas, powers, seeds):
    expected = {(s, 2**p, z) for s in sigmas for p in powers for z in seeds}
    lookup = {(int(r["sigma"]), int(r["n"]), int(r["seed"])): r for r in rows}
    if len(lookup) != len(rows) or not expected <= lookup.keys():
        raise RuntimeError("duplicate or missing Nielsen measurements")
    lz_raw = read_csv(lz_dir / "raw.csv")
    lz_lookup = {(int(r["sigma"]), int(r["n"]), int(r["seed"]), r["method"]): r
                 for r in lz_raw}
    if len(lz_lookup) != len(lz_raw):
        raise RuntimeError("duplicate archived LZ measurements")
    summary = []
    for sigma in sigmas:
        for power in powers:
            n = 2**power
            for seed in seeds:
                group = [lz_lookup[sigma, n, seed, m] for m in METHODS]
                if len({(r["outputs"], r["input_hash"], r["checksum"]) for r in group}) != 1:
                    raise RuntimeError("archived LZ implementations disagree")
            for method in METHODS + ["Nielsen explicit"]:
                group = [lookup[sigma, n, z] if method == "Nielsen explicit" else
                         lz_lookup[sigma, n, z, method] for z in seeds]
                times = [int(r["total_ns"]) / int(r["outputs"]) / 1000 for r in group]
                summary.append(dict(sigma=sigma, n=n, power=power, method=method,
                    total_us=statistics.median(times), min_seed_us=min(times),
                    max_seed_us=max(times), seeds=len(seeds),
                    outputs_per_parent=statistics.median([
                        int(r["outputs"]) / int(r["samples"]) for r in group]),
                    generation_us=statistics.median([
                        int(r["generation_ns"]) / int(r["outputs"]) / 1000 for r in group]),
                    expansion_us=statistics.median([
                        int(r["expansion_ns"]) / int(r["outputs"]) / 1000 for r in group])
                        if method == "Nielsen explicit" else "",
                    measurement_date="2026-10-15" if method == "Nielsen explicit" else "2026-10-07",
                    output_model="bounded-memory explicit strings" if method == "Nielsen explicit"
                                 else "implicit rotation indicators"))
    save_csv(output / "summary.csv", summary)
    indexed = {(r["sigma"], r["n"], r["method"]): r for r in summary}
    report = ["# Six LZ variants with measured Nielsen explicit output", "",
        "All times are microseconds per output word. Seven solid curves contain actual measurements, "
        "not fitted or extrapolated timings. The additional dashed Nielsen curve is the separately "
        "profiled native expansion phase, excluding random parent preparation; it is measured, "
        "not theoretical. Error bars show the minimum/maximum across seeds.", "",
        "LZ uses the unchanged 2026-10-07 archive. Nielsen was measured on 2026-10-15; "
        "this is a historical overlay, not a same-session paired speedup experiment. "
        "Both totals include their native random-parent generation. The parents and output sets "
        "differ: LZ samples length-n Lyndon parents; Nielsen samples unbordered length-(n-2) "
        "parents and performs native even-level center insertion. Neither curve enumerates "
        "the entire length-n universe.", "",
        "Nielsen preserves native short-circuit predicates, substring allocations and complete "
        "n-byte child construction. Each child is observed by a compiler memory barrier and "
        "checksummed, then freed. No entire level is retained, no implicit Nielsen output is used, "
        "and no reusable child-buffer optimization is applied. This differs from the old retained "
        "vector<string> benchmark and from the newer reusable-buffer streamed DFS baseline. "
        "It includes child destruction; it does not measure disk I/O.", "",
        "Nielsen: one warm-up, three complete timed repeats (median), three seeds and one separate "
        "profile pass per seed. Sample counts are bounded to approximately 64 MiB of nominal "
        "child output per batch and at most 256 parents; at large n a single parent can exceed "
        "that byte budget. Peak storage remains O(n), although cumulative copied bytes can be "
        "large. raw.csv records the actual output count, sampled parents, rejection trials, "
        "explicit byte volume, and repeat range. Profile times are not summed into total. "
        "Random KMP rejection sampling is benchmark preparation, not Nielsen's recursive "
        "parent-enumeration algorithm. Consequently this generation-inclusive curve must not "
        "be used to infer the cost of complete native Nielsen enumeration; expansion_us reports "
        "the separately profiled native expansion phase without this sampling cost.", "",
        "The native expansion was independently cross-checked against KMP on all unbordered "
        "binary/ternary parents of lengths 2, 4 and 6. Repeat input hashes/counts/checksums must "
        "match within each Nielsen point. Cross-method hashes are checked only among the six "
        "LZ methods, not between different Nielsen/LZ input populations.", ""]
    for sigma in sigmas:
        report += [f"## sigma = {sigma}", "",
                   "| n | " + " | ".join(METHODS + ["Nielsen incl. preparation", "Nielsen expansion phase"]) + " |",
                   "|---:|" + "---:|" * 8]
        for power in powers:
            n = 2**power
            report.append(f"| 2^{power} ({n:,}) | " + " | ".join(
                f"{indexed[sigma,n,m]['total_us']:.6f}" for m in METHODS + ["Nielsen explicit"]) +
                f" | {indexed[sigma,n,'Nielsen explicit']['expansion_us']:.6f} |")
        report.append("")
    rerun_log = output / "rerun_log.json"
    if rerun_log.exists():
        report += ["## Measurement replacements", "",
                   "See rerun_log.json. Superseded rows are preserved separately. Current raw.csv "
                   "and charts use replacement measurements only.", ""]
    (output / "report.md").write_text("\n".join(report) + "\n", encoding="utf-8")

    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    colors = dict(zip(METHODS, plt.rcParams["axes.prop_cycle"].by_key()["color"]))
    colors["Nielsen explicit"] = "#111111"

    def total_panel(ax, sigma):
        for method in METHODS + ["Nielsen explicit"]:
            group = [indexed[sigma, 2**p, method] for p in powers]
            ax.errorbar([r["n"] for r in group], [r["total_us"] for r in group],
                yerr=[[r["total_us"] - r["min_seed_us"] for r in group],
                      [r["max_seed_us"] - r["total_us"] for r in group]],
                marker="D" if method == "Nielsen explicit" else "o", markersize=4,
                color=colors[method], linewidth=2 if method == "Nielsen explicit" else 1.5,
                capsize=2, label="Nielsen + parent preparation" if method == "Nielsen explicit" else method)
        phase_groups = [[lookup[sigma, 2**p, seed] for seed in seeds] for p in powers]
        phase_times = [[int(r["expansion_ns"])/int(r["outputs"])/1000 for r in group]
                       for group in phase_groups]
        phase_medians = [statistics.median(values) for values in phase_times]
        ax.errorbar([2**p for p in powers], phase_medians,
            yerr=[[mid-min(values) for mid, values in zip(phase_medians,phase_times)],
                  [max(values)-mid for mid, values in zip(phase_medians,phase_times)]],
            color="#777777", linestyle="--", marker="s", markersize=4, capsize=2,
            label="Nielsen expansion phase only")
        ax.set_yscale("log")
        ax.set_title(f"sigma = {sigma}")
        decorate(ax)

    def decorate(ax):
        ax.set_xscale("log", base=2)
        ax.set_xticks([2**p for p in powers], [f"$2^{{{p}}}$" for p in powers])
        ax.set_xlabel("word length n")
        ax.set_ylabel("microseconds / output word")
        ax.grid(alpha=.25, which="major")

    columns = min(2, len(sigmas))
    count = math.ceil(len(sigmas) / columns)
    fig, axes = plt.subplots(count, columns, figsize=(14, count * 4.8), squeeze=False)
    for ax, sigma in zip(axes.flat, sigmas):
        total_panel(ax, sigma)
    for ax in list(axes.flat)[len(sigmas):]:
        ax.set_visible(False)
    handles, labels = axes.flat[0].get_legend_handles_labels()
    fig.suptitle("Six LZ implicit variants and Nielsen explicit output\n"
                 "Solid: generation-inclusive totals. Dashed: measured Nielsen expansion only.", fontsize=15, y=.99)
    fig.legend(handles, labels, loc="upper center", bbox_to_anchor=(.5,.93), ncol=4, frameon=False)
    fig.text(.5, .015, "LZ: 2026-10-07 archive. Nielsen: 2026-10-15 bounded-memory explicit. "
             "Both axes log; seed medians/ranges. Dashed curve is not a fitted model.", ha="center", fontsize=9)
    fig.tight_layout(rect=(0,.04,1,.86))
    fig.savefig(output / "all_sigmas_with_nielsen.png", dpi=180)
    plt.close(fig)

    lz_summary = read_csv(lz_dir / "summary.csv")
    for sigma in sigmas:
        fig, axes = plt.subplots(1,3,figsize=(19,5.7))
        total_panel(axes[0], sigma)
        axes[0].set_title("Total: six LZ variants + Nielsen (log y)")
        for method in METHODS:
            group = sorted((r for r in lz_summary if int(r["sigma"]) == sigma and
                            r["method"] == method and int(r["power"]) in powers), key=lambda r:int(r["n"]))
            axes[1].plot([int(r["n"]) for r in group], [float(r["factor_us"]) for r in group],
                         marker="o", color=colors[method], label=method)
            axes[2].plot([int(r["n"]) for r in group], [float(r["generation_us"]) for r in group],
                         marker="o", color=colors[method], label=method)
        for ax, title in zip(axes[1:], ["LZ post-SA factorization only", "LZ Lyndon generation only"]):
            decorate(ax)
            ax.set_title(title)
            ax.set_ylim(bottom=0)
        fig.suptitle(f"sigma = {sigma}. Times per output word; archived LZ values unchanged.", y=.99)
        fig.legend(handles, labels, loc="upper center", bbox_to_anchor=(.5,.94), ncol=4, frameon=False)
        fig.text(.5,.02,"Nielsen: native allocating explicit children, released after consumption. "
                 "Only the total panel compares Nielsen; LZ phase panels remain unchanged.",ha="center",fontsize=9)
        fig.tight_layout(rect=(0,.05,1,.86))
        fig.savefig(output / f"sigma{sigma}_with_nielsen.png", dpi=160)
        plt.close(fig)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", type=Path, default=Path("build-win/nielsen_generated_explicit.exe"))
    parser.add_argument("--lz-dir", type=Path, default=Path("benchmarks/results/lz_factorial_generated_2026-10-07"))
    parser.add_argument("--output", type=Path, default=Path("benchmarks/results/lz_generated_with_nielsen_2026-10-15"))
    parser.add_argument("--powers", type=int, nargs="+", default=[10,14,18,20,22,24])
    parser.add_argument("--sigmas", type=int, nargs="+", default=[2,3,4,26])
    parser.add_argument("--seeds", type=int, nargs="+", default=[20261007,20365736,20470465])
    parser.add_argument("--core", type=int, default=2)
    parser.add_argument("--analyze-only", action="store_true")
    parser.add_argument("--rerun-points", nargs="*", default=[],
                        help="Remeasure sigma:power cells, backing up existing raw CSV first")
    args = parser.parse_args()
    if len(set(args.powers)) != len(args.powers) or len(set(args.sigmas)) != len(args.sigmas) or len(set(args.seeds)) != len(args.seeds):
        parser.error("duplicate grid values")
    if any(p < 2 or p > 29 for p in args.powers) or any(s < 2 or s > 26 for s in args.sigmas):
        parser.error("powers must be 2..29; sigma must be 2..26")
    if args.analyze_only and args.rerun_points:
        parser.error("--analyze-only cannot replace measurements")
    try:
        points = {tuple(map(int, point.split(":"))) for point in args.rerun_points}
    except ValueError:
        parser.error("rerun points must be sigma:power pairs")
    if any(len(point) != 2 or point[0] not in args.sigmas or point[1] not in args.powers for point in points):
        parser.error("rerun points must belong to the requested grid")
    args.output.mkdir(parents=True, exist_ok=True)
    archived_keys = {(int(r["sigma"]), int(r["n"]), int(r["seed"]), r["method"])
                     for r in read_csv(args.lz_dir / "raw.csv")}
    required_keys = {(s,2**p,z,m) for s in args.sigmas for p in args.powers
                     for z in args.seeds for m in METHODS}
    if not required_keys <= archived_keys:
        parser.error("requested grid has missing archived LZ data")
    raw = args.output / "raw.csv"
    rows = read_csv(raw)
    if points:
        if not rows:
            parser.error("no existing measurements to replace")
        backup = "raw_superseded_" + time.strftime("%Y%m%d_%H%M%S") + ".csv"
        save_csv(args.output / backup, rows)
        rows = [r for r in rows if (int(r["sigma"]), int(r["n"]).bit_length()-1) not in points]
        save_csv(raw, rows)
        (args.output / "rerun_log.json").write_text(json.dumps(dict(points=sorted(points),
            superseded_raw=backup, reason="Replace cells potentially overlapping a short diagnostic timing run"),
            indent=2),encoding="utf-8")
    done = {(int(r["sigma"]), int(r["n"]), int(r["seed"])) for r in rows}
    if not args.analyze_only:
        subprocess.run([str(args.binary), "--self-test"], check=True)
        manifest = args.output / "manifest.json"
        if not manifest.exists():
            source = Path("benchmarks/nielsen_generated_explicit.cpp")
            manifest.write_text(json.dumps(dict(powers=args.powers, sigmas=args.sigmas,
                seeds=args.seeds, core=args.core, repeats=3, warmups=1, profile_repeats=1,
                measured_date="2026-10-15", started=time.strftime("%Y-%m-%d %H:%M:%S"),
                binary=str(args.binary.resolve()), binary_sha256=hashlib.sha256(args.binary.read_bytes()).hexdigest(),
                source_sha256=hashlib.sha256(source.read_bytes()).hexdigest(),
                lz_dir=str(args.lz_dir.resolve()), start_memory=memory(),
                compiler=subprocess.run(["g++","--version"],capture_output=True,text=True,check=True).stdout.splitlines()[0],
                output_model="complete allocating child strings; observe then destroy; O(n) peak storage",
                generation="uniform unbordered n-2 parents, KMP rejection; inside total"),indent=2),encoding="utf-8")
        for power in args.powers:
            n = 2**power
            for sigma in args.sigmas:
                for seed in args.seeds:
                    if (sigma,n,seed) in done:
                        continue
                    if memory()["available_physical"] < 16*n + 256*1024**2:
                        raise RuntimeError("insufficient free memory for Nielsen benchmark")
                    samples = max(1, min(256, (64*1024**2)//(n*sigma*sigma)))
                    cmd = [str(args.binary),str(n),str(sigma),str(samples),"3",str(seed),str(args.core)]
                    print(f"START Nielsen sigma={sigma} n=2^{power} seed={seed} samples={samples}",flush=True)
                    result = subprocess.run(cmd,capture_output=True,text=True,check=True,timeout=300)
                    values = next(csv.reader([result.stdout.strip()]))
                    if len(values) != len(HEADER):
                        raise RuntimeError("unexpected Nielsen CSV schema")
                    row = dict(zip(HEADER,values))
                    if (int(row["sigma"]),int(row["n"]),int(row["seed"])) != (sigma,n,seed):
                        raise RuntimeError("Nielsen returned wrong point")
                    outputs = int(row["outputs"])
                    if not samples*(sigma*sigma-1) <= outputs <= samples*sigma*sigma:
                        raise RuntimeError("unexpected native child count")
                    if int(row["explicit_bytes"]) != outputs*n:
                        raise RuntimeError("explicit byte count mismatch")
                    with raw.open("a",encoding="utf-8",newline="") as target:
                        writer = csv.DictWriter(target,fieldnames=HEADER)
                        if target.tell() == 0:
                            writer.writeheader()
                        writer.writerow(row)
                    rows.append(row)
                    done.add((sigma,n,seed))
                    print(f"DONE {float(row['ns_per_output'])/1000:.6f} us/output; "
                          f"{outputs} complete strings",flush=True)
    analyze(args.output,args.lz_dir,rows,args.sigmas,args.powers,args.seeds)
    (args.output / "completion.json").write_text(json.dumps(dict(complete=True,
        powers=args.powers,sigmas=args.sigmas,seeds=args.seeds,
        nielsen_rows=len(args.powers)*len(args.sigmas)*len(args.seeds),
        lz_methods=METHODS),indent=2),encoding="utf-8")
    print(f"COMPLETE: {args.output}",flush=True)


if __name__ == "__main__":
    main()
