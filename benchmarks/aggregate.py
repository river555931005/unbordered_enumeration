#!/usr/bin/env python3
"""Aggregate the v2 sweep into the tables the paper needs.

Three things the v1 aggregation could not produce:

* A median with a spread.  v1 took the median of three runs that were three
  different workloads, so the number carried no measurement-noise information
  at all.  Here each (config, seed) contributes min-over-repeats, and the
  median plus IQR is taken across seeds.
* The crossover S*: the number of scanned rotations at which precomputing the
  whole indicator starts to pay.  This is the result the fixed-K design hid.
* A linearity check, so a superlinear time curve over a linear operation curve
  is reported as a memory effect rather than read as an algorithmic one.
"""

import argparse
import collections
import csv
import math
import statistics
import sys

BACKENDS = ["lz", "main_lorentz", "lyndon_tree", "nss", "auto", "original"]
PREDICATES = ["kmp", "kmp_fast", "naive", "nielsen"]


def load(path):
    with open(path, newline="") as handle:
        return list(csv.DictReader(handle))


def best_per_seed(rows):
    """min over repeats, keyed by everything else."""
    best = {}
    for row in rows:
        key = (row["platform"], row["build"], row["method"], row["family"],
               int(row["sigma"]), int(row["n"]), int(row["seed"]),
               row["mode"], int(row["scan"]))
        value = float(row["ns_per_op"])
        if key not in best or value < best[key]:
            best[key] = value
    return best


def across_seeds(best):
    """median and IQR over seeds."""
    grouped = collections.defaultdict(list)
    for key, value in best.items():
        platform, build, method, family, sigma, n, _seed, mode, scan = key
        grouped[(platform, build, method, family, sigma, n, mode, scan)].append(value)
    summary = {}
    for key, values in grouped.items():
        values.sort()
        median = statistics.median(values)
        if len(values) >= 4:
            half = len(values) // 2
            low = statistics.median(values[:half])
            high = statistics.median(values[-half:])
        else:
            low, high = values[0], values[-1]
        summary[key] = dict(median=median, q1=low, q3=high,
                            n_seeds=len(values), spread=(high - low) / median if median else 0.0)
    return summary


def write_medians(summary, path):
    with open(path, "w", newline="") as handle:
        writer = csv.writer(handle)
        writer.writerow(["platform", "build", "method", "family", "sigma", "n",
                         "mode", "scan", "median_ns", "q1_ns", "q3_ns",
                         "n_seeds", "relative_iqr", "ns_per_scanned_char",
                         "median_us"])
        for key in sorted(summary):
            platform, build, method, family, sigma, n, mode, scan = key
            entry = summary[key]
            writer.writerow([platform, build, method, family, sigma, n, mode, scan,
                             f"{entry['median']:.1f}", f"{entry['q1']:.1f}",
                             f"{entry['q3']:.1f}", entry["n_seeds"],
                             f"{entry['spread']:.4f}",
                             f"{entry['median'] / (scan * n):.6f}",
                             f"{entry['median'] / 1000.0:.1f}"])


def crossovers(summary, path):
    """Smallest scan at which each backend beats each predicate.

    A backend pays its full O(n) construction even at S = 1, so it always loses
    for small S and wins for large S; the switch point is the quantity that
    actually characterises the method pair, and it is roughly constant in n
    because backend cost c*n and predicate cost a*n*S meet at S = c/a.
    """
    scans = collections.defaultdict(dict)
    for key, entry in summary.items():
        platform, build, method, family, sigma, n, mode, scan = key
        scans[(platform, family, sigma, n, mode)][(method, scan)] = entry["median"]

    rows = []
    for context, table in sorted(scans.items()):
        platform, family, sigma, n, mode = context
        available = sorted({scan for _method, scan in table})

        # Synthetic "best of each side" entries.  Reporting S* for one nominated
        # pair understates it whenever some other predicate is faster -- `naive`
        # usually is on unstructured input -- so the headline crossover is taken
        # against the fastest predicate and the fastest backend at each scan.
        # `original` is excluded: it is the prior version of this code, not a
        # competing method.
        for scan in available:
            backend_times = [table[(m, scan)] for m in BACKENDS
                             if m != "original" and (m, scan) in table]
            predicate_times = [table[(m, scan)] for m in PREDICATES
                               if (m, scan) in table]
            if backend_times:
                table[("best_backend", scan)] = min(backend_times)
            if predicate_times:
                table[("best_predicate", scan)] = min(predicate_times)

        for backend in BACKENDS + ["best_backend"]:
            for predicate in PREDICATES + ["best_predicate"]:
                crossing = None
                for scan in available:
                    backend_ns = table.get((backend, scan))
                    predicate_ns = table.get((predicate, scan))
                    if backend_ns is None or predicate_ns is None:
                        continue
                    if backend_ns < predicate_ns:
                        crossing = scan
                        break
                largest = available[-1] if available else 0
                backend_ns = table.get((backend, largest))
                predicate_ns = table.get((predicate, largest))
                ratio = (predicate_ns / backend_ns
                         if backend_ns and predicate_ns else None)
                rows.append([platform, family, sigma, n, mode, backend, predicate,
                             crossing if crossing is not None else "never",
                             largest,
                             f"{ratio:.2f}" if ratio else ""])

    with open(path, "w", newline="") as handle:
        writer = csv.writer(handle)
        writer.writerow(["platform", "family", "sigma", "n", "mode", "backend",
                         "predicate", "crossover_scan", "max_scan",
                         "speedup_at_max_scan"])
        writer.writerows(rows)
    return rows


def nominal_work_slope(method, n1, n2, s1, s2):
    """Expected log-log slope of work against n, from the method's own cost model.

    The two kinds do not share one: a predicate decides one rotation at a time
    and costs about a*n*S, so its work is `S*n`; a backend builds the indicator
    for every rotation in one pass and costs about c*n whatever S is, so its
    work is `n` alone.

    Using `S*n` for both -- which this function used to do -- makes every
    backend look superlinear the moment the scan budget starts capping S.  Above
    n^2 > 5e8 the cap holds `S*n` constant while a backend's time still grows
    with n, so the comparison reported an excess near 1.0 for lz, main_lorentz,
    lyndon_tree, nss, auto and original alike.  That was an artefact of the work
    model, not a bandwidth effect.

    The operation counters cannot stand in here.  They cover the backends
    unevenly -- nss increments char_cmp and cells, main_lorentz only ml_calls,
    lz only lz_factors and sa_calls, lyndon_tree nothing -- so char_cmp+cells is
    zero for three of the five and no counter is common to all.  Where the
    counters do exist they agree with this model: at n 64000->256000, uniform
    sigma=3, nss counts work^0.978 against time^1.019, and auto work^0.993
    against time^1.027, both an excess under 0.05.
    """
    if n2 <= n1 or n1 <= 0:
        return float("nan")
    if method in BACKENDS:
        return 1.0
    if s1 * n1 <= 0:
        return float("nan")
    return math.log((s2 * n2) / (s1 * n1)) / math.log(n2 / n1)


def linearity(summary, path):
    """log-log slope of median time against n, at full available coverage.

    Slope ~1 is linear.  A slope well above the method's own work model is a
    memory effect, not an algorithmic one: the v1 data jumped 4.9-5.4x for a 4x
    increase in n uniformly across all six methods, which is bandwidth.
    """
    series = collections.defaultdict(dict)
    for key, entry in summary.items():
        platform, build, method, family, sigma, n, mode, scan = key
        bucket = series[(platform, build, method, family, sigma, mode)]
        # Keep the largest scan measured at each n.
        if n not in bucket or scan > bucket[n][0]:
            bucket[n] = (scan, entry["median"])

    rows = []
    for key, bucket in sorted(series.items()):
        platform, build, method, family, sigma, mode = key
        points = sorted(bucket.items())
        if len(points) < 3:
            continue
        for (n1, (s1, t1)), (n2, (s2, t2)) in zip(points, points[1:]):
            if t1 <= 0 or t2 <= 0:
                continue
            slope = math.log(t2 / t1) / math.log(n2 / n1)
            work_slope = nominal_work_slope(method, n1, n2, s1, s2)
            rows.append([platform, build, method, family, sigma, mode, n1, n2,
                         s1, s2, f"{slope:.3f}", f"{work_slope:.3f}",
                         f"{slope - work_slope:.3f}"])

    with open(path, "w", newline="") as handle:
        writer = csv.writer(handle)
        writer.writerow(["platform", "build", "method", "family", "sigma", "mode",
                         "n_from", "n_to", "scan_from", "scan_to",
                         "time_slope", "work_slope", "excess"])
        writer.writerows(rows)
    return rows


def report(summary, crossover_rows, linearity_rows):
    print("=" * 76)
    print("CROSSOVER S*  (scanned rotations at which the backend starts winning)")
    print("=" * 76)
    interesting = [r for r in crossover_rows
                   if r[5] == "best_backend" and r[6] == "best_predicate"
                   and r[4] == "decide"]
    print(f"{'family':<15}{'sig':>4}{'n':>9}{'S*':>8}{'Smax':>9}{'speedup@Smax':>14}")
    for row in sorted(interesting, key=lambda r: (r[1], r[2], r[3])):
        print(f"{row[1]:<15}{row[2]:>4}{row[3]:>9}{str(row[7]):>8}"
              f"{row[8]:>9}{row[9]:>14}")

    print()
    print("=" * 76)
    print("MEASUREMENT SPREAD  (relative IQR across seeds, at the largest scan)")
    print("=" * 76)
    spreads = collections.defaultdict(list)
    for key, entry in summary.items():
        _platform, _build, method, _family, _sigma, _n, mode, _scan = key
        if mode == "decide":
            spreads[method].append(entry["spread"])
    for method in sorted(spreads):
        values = sorted(spreads[method])
        print(f"  {method:<14} median {statistics.median(values):.3f}   "
              f"p90 {values[int(0.9 * (len(values) - 1))]:.3f}")

    print()
    print("=" * 76)
    print("SUPERLINEAR STEPS  (time slope exceeding work slope by > 0.25)")
    print("=" * 76)
    flagged = [r for r in linearity_rows if float(r[12]) > 0.25]
    if not flagged:
        print("  none")
    for row in flagged[:25]:
        print(f"  {row[2]:<14}{row[3]:<15}sig={row[4]:<3}"
              f"n {row[6]}->{row[7]}  time^{row[10]} vs work^{row[11]}"
              f"  excess {row[12]}")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("results")
    parser.add_argument("--prefix", default="benchmarks/scan_sweep")
    args = parser.parse_args()

    rows = load(args.results)
    if not rows:
        print("no rows", file=sys.stderr)
        return 1

    summary = across_seeds(best_per_seed(rows))
    write_medians(summary, f"{args.prefix}_medians.csv")
    crossover_rows = crossovers(summary, f"{args.prefix}_crossover.csv")
    linearity_rows = linearity(summary, f"{args.prefix}_linearity.csv")
    report(summary, crossover_rows, linearity_rows)

    print()
    print(f"wrote {args.prefix}_medians.csv, {args.prefix}_crossover.csv, "
          f"{args.prefix}_linearity.csv")
    return 0


if __name__ == "__main__":
    sys.exit(main())
