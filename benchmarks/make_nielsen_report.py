#!/usr/bin/env python3
"""Render the Nielsen comparison into a self-contained HTML page.

Reuses the chart primitives and design tokens from make_report.py so the two
pages read as one set.
"""

import argparse
import csv
import html
import json
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from make_report import CSS, line_chart, table, si, legend, scatter_chart  # noqa: E402


def unbordered_counts(limit, sigma=3):
    values = {1: sigma, 2: sigma * sigma - sigma}
    for n in range(3, limit + 1):
        values[n] = (sigma * values[n - 1] if n % 2
                     else sigma * values[n - 1] - values[n // 2])
    return values


def load(path):
    with open(path) as handle:
        return json.load(handle)


# Labels carry the complexity in the chart's own unit -- per output word --
# not the per-Lyndon-word cost.  Those differ by a factor of n, which is the
# whole point, so mixing them in one legend makes the chart contradict itself.
SERIES = [
    ("Nielsen, as shipped — Θ(n)", "nielsen_orig", 2),
    ("Nielsen, allocations removed — Θ(n)", "nielsen_tuned", 4),
    ("this repo at master — Θ(1)", "repo_master", 8),
    ("ours, NSS runs (what Auto picks) — Θ(1)", "nss", 1),
    ("ours, Main-Lorentz — Θ(log n)", "main_lorentz", 3),
]

VALIDATION = [(12, 78.4, 72.7), (13, 71.9, 70.9), (14, 82.3, 74.4),
              (15, 74.4, 70.5), (16, 82.6, 87.2)]

SMALL_N = [
    ("Nielsen (real full enumeration)", [82.4, 72.7, 87.2]),
    ("ours — NSS runs", [233, 239, 254]),
    ("ours — Main-Lorentz", [430, 400, 378]),
    ("ours — LZ factorisation", [2870, 2556, 2449]),
    ("ours — Lyndon tree", [6102, 5005, 4762]),
]


def crossing(rows, key, against="nss"):
    """Largest n where Nielsen is still cheaper, and the first where it is not."""
    previous = None
    for row in rows:
        if not row.get(key) or not row.get(against):
            continue
        ratio = row[key] / row[against]
        if previous and previous[1] < 1 <= ratio:
            return previous[0], row["n"]
        previous = (row["n"], ratio)
    return None


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--data", required=True)
    parser.add_argument("--out", default="benchmarks/nielsen_report.html")
    args = parser.parse_args()

    rows = load(args.data)
    lengths = [r["n"] for r in rows]

    # ---- cost curves
    cost_series = [(name, slot, [(r["n"], r[key]) for r in rows if r.get(key)])
                   for name, key, slot in SERIES]
    chart_cost = line_chart(cost_series, "n — word length",
                            "nanoseconds per output word",
                            y_format=lambda v: f"{v:g}", chart_id="cost",
                            direct_labels=False)
    chart_cost += legend([s[0] for s in SERIES], [s[2] for s in SERIES])

    # ---- ratio curves
    ratio_series = [
        ("vs Nielsen as shipped", 2,
         [(r["n"], r["nielsen_orig"] / r["nss"]) for r in rows
          if r.get("nielsen_orig")]),
        ("vs Nielsen with allocations removed", 4,
         [(r["n"], r["nielsen_tuned"] / r["nss"]) for r in rows]),
    ]
    chart_ratio = line_chart(ratio_series, "n — word length",
                             "Nielsen cost ÷ our cost",
                             y_format=lambda v: f"{v:g}", chart_id="ratio",
                             annotations=(), direct_labels=False)
    chart_ratio += legend([s[0] for s in ratio_series],
                          [s[1] for s in ratio_series])

    # ---- validation
    validation_series = [
        ("predicted from sampling", 1, [(n, p) for n, p, _m in VALIDATION]),
        ("measured, full enumeration", 2, [(n, m) for n, _p, m in VALIDATION]),
    ]
    chart_validation = line_chart(validation_series, "n — word length",
                                  "nanoseconds per output word",
                                  y_format=lambda v: f"{v:g}",
                                  chart_id="valid", width=760, height=300,
                                  direct_labels=False)
    chart_validation += legend([s[0] for s in validation_series],
                               [s[1] for s in validation_series])

    cross_orig = crossing(rows, "nielsen_orig")
    cross_tuned = crossing(rows, "nielsen_tuned")
    cross_master = crossing(rows, "nielsen_orig", "repo_master")

    cost_table = table(
        ["n", "Nielsen as shipped", "Nielsen, allocations removed",
         "this repo at master", "ours (NSS)", "ours (Main-Lorentz)",
         "master ÷ ours"],
        [[r["n"],
          f"{r['nielsen_orig']:.0f}" if r.get("nielsen_orig") else "–",
          f"{r['nielsen_tuned']:.0f}",
          f"{r['repo_master']:.0f}" if r.get("repo_master") else "–",
          f"{r['nss']:.0f}", f"{r['main_lorentz']:.0f}",
          f"{r['repo_master'] / r['nss']:.1f}×" if r.get("repo_master") else "–"]
         for r in rows], "num")

    validation_table = table(
        ["n", "predicted from sampling", "measured", "ratio"],
        [[n, f"{p:.1f}", f"{m:.1f}", f"{p / m:.2f}"] for n, p, m in VALIDATION],
        "num")

    small_table = table(
        ["method", "n = 8", "n = 12", "n = 16"],
        [[name] + [f"{v:,.0f}" for v in values] for name, values in SMALL_N],
        "num")

    counts = unbordered_counts(64)
    reach_table = table(
        ["n", "unbordered words of that length", "held by the shipped enumerator"],
        [[n, f"{counts[n]:,}", f"{counts[n] * n * 3.5 / 2**30:,.1f} GB"]
         for n in (16, 18, 20, 24, 32, 48, 64)], "num")

    ratio_note = (f"n = {cross_orig[0]}–{cross_orig[1]}"
                  if cross_orig else "outside the measured range")
    cross_master_note = (f"n = {cross_master[0]}–{cross_master[1]}"
                         if cross_master else "outside the measured range")
    tuned_note = (f"n = {cross_tuned[0]}–{cross_tuned[1]}"
                  if cross_tuned else "beyond the measured range")

    body = f"""<div class="wrap">
<h1>Enumerating unbordered words: our method against Nielsen's</h1>
<p class="lede">Both sides are measured by sampling their generating unit, so
neither has to enumerate anything and neither is capped by memory. That is what
lets the comparison run to n = 8,192 on a machine where the shipped enumerator
stops at 17.</p>

<div class="kpis">
<div class="kpi"><b>{ratio_note.split(chr(61))[-1]}</b><span>crossover, NSS backend against the shipped enumerator</span></div>
<div class="kpi"><b>1.18×</b><span>median round-to-round spread, pinned and interleaved</span></div>
<div class="kpi"><b>8,192</b><span>longest length measured, against a memory limit of 17</span></div>
<div class="kpi"><b>{cross_master_note.split(chr(61))[-1]}</b><span>crossover, this repo at master against the same</span></div>
</div>

<h2>Cost per output word</h2>
<p>Two units are in play and they differ by a factor of n. Our per-word costs
are O(n) for the NSS runs backend and O(n log n) for Main-Lorentz — but a Lyndon
word of length n yields Θ(n) unbordered rotations, so <em>per output word</em>
those become Θ(1) and Θ(log n). Nielsen materialises every word it produces, so
it is Θ(n) in both units. The axis below is per output word, which is why our
curve is flat and Nielsen's rises; the curves therefore cross exactly once, and
the crossing is measured rather than extrapolated.</p>

<div class="scroll"><table class="num"><thead><tr><th>method</th>
<th>per Lyndon word</th><th>per output word</th></tr></thead><tbody>
<tr><td>Nielsen</td><td>Θ(n)</td><td>Θ(n)</td></tr>
<tr><td>ours, NSS runs</td><td>O(n)</td><td>Θ(1)</td></tr>
<tr><td>ours, Main-Lorentz</td><td>O(n log n)</td><td>Θ(log n)</td></tr>
</tbody></table></div>
<div class="panel">{chart_cost}
<p class="caption">σ = 3, both axes logarithmic. 2,000 sampled units per point,
5 rounds alternating the two sides, pinned to one core, minimum taken, ratio of
sums. The shipped variant is measured to n = 512; beyond that its per-word
allocations make the sample itself the bottleneck. Our curve is flat to within
7% from n = 16 to 1,536 and rises about 40% by n = 8,192, where the working set
leaves L2 — the Θ(1) is in the operation count, not in the memory system.</p></div>

{cost_table}

<div class="note"><b>Three of these five curves are the same two algorithms.</b>
The shipped Nielsen enumerator allocates a <code>std::string</code> per word and,
in its condition check, builds two substrings for every one of the σ²=9
candidates even though that comparison does not depend on the inserted pair.
Removing both changes no output and no asymptotics, and is worth 3–14×. On our
side the same thing holds: <code>this repo at master</code> passes
<code>w w $</code> to <code>find_all_repetition</code> <em>by value</em>,
materialises every run into a vector of tuples, and reallocates its working
vectors for each word; the NSS backend does the same job with one reusable
context and no run list, and is worth 7–11×. Neither gap is algorithmic, and
each one moves the crossover by an order of magnitude in n.</div>

<div class="note"><b>Where each pairing crosses.</b> Against the enumerator as
shipped, this repo at master crosses at {cross_master_note}, and the NSS backend
at {ratio_note}. Against Nielsen with its allocations removed, the NSS backend
crosses at {tuned_note} and master does not cross in the measured range. So the
comparison has two independent implementation choices in it, and the answer
ranges over two orders of magnitude in n depending on how they are set.</div>

<div class="note"><b>The NSS row is what the library now picks by default.</b>
When this page was first written it was not: <code>Auto</code> chose between
Main-Lorentz and LZ, and the NSS backend was reachable only by naming it. A
backend sweep since then — one whole-word indicator per process, five input
families, n from 16 to 65,536 — found no crossover to look for on aperiodic
input. NSS is the cheapest backend at every length on uniform words at σ =
2/3/4/26 and on Thue-Morse, by 3–5× over Main-Lorentz, widening with n. LZ won
no point at all.
<br><br>
It has one failure mode, and it is structural rather than asymptotic: its LCE
scans are direct, so a long low-period stretch turns them quadratic. On
<code>a^(n-1)b</code> it falls behind at n = 32 and then diverges — 14.2 s
against Main-Lorentz's 9.3 ms at n = 65,536. <code>select_backend</code>
therefore runs NSS unless a period scan finds a small period, in which case
Main-Lorentz takes over. Confirmed on a disjoint evaluation seed pool over 200
points: <code>Auto</code> is within 1.13× of the best named backend except at
n = 48–64 on periodic input (1.93×, the cost of leaving the enumeration hot
path unscanned) and on Sturmian input above n = 4,096 (1.39–1.56×, where a
Fibonacci word has no small period for the scan to find). The cliff is gone:
<code>Auto</code> costs 9.18 ms at the point raw NSS costs 14.2 s.</div>

<div class="note"><b>How firm are these numbers?</b> Round to round on a quiet
machine the same point varies by 1.09–1.21× at the median (worst 1.94×), and the
two crossovers reproduce exactly against an earlier run taken while the machine
was loaded, where the same points varied by 2.2–4.0×. Pinning to one core and
alternating the two sides within each round is what makes that hold: measuring
one side to completion and then the other lets the machine drift between them,
and because the curves meet at a shallow angle that drift moves the crossing a
long way along n. Earlier protocols without it put the first crossover anywhere
from n = 20 to n = 3,300.</div>

<h2>The ratio is the asymptotic separation</h2>
<p>Plotting Nielsen's cost divided by ours removes the need for the curves to
meet anywhere in particular. On log–log axes the slope is what the theory
predicts: Θ(n) against Θ(1) gives slope 1, Θ(n) against Θ(log n) gives slightly
less, and a method that only wins by a constant gives slope 0.</p>
<div class="panel">{chart_ratio}
<p class="caption">Above 1, our method is cheaper per output word.</p></div>

<h2>Why the sampled numbers can be trusted</h2>
<p>Nielsen expands each parent independently, and level m is exactly the set of
unbordered words of length m, so a uniform parent is a random word accepted by a
border test. Summing u(k) × (sampled per-child cost) over all levels predicts
what a real full enumeration takes:</p>
<div class="panel">{chart_validation}</div>
{validation_table}

<h2>Where the memory limit came from</h2>
<p>The shipped enumerator is breadth-first: it keeps a whole level in order to
build the next. That is a property of the traversal, not the algorithm — a
depth-first walk of the same insertion tree needs one word per level — but it is
what caps the machine at n = 17.</p>
{reach_table}

<h2>The other backends, at lengths that can be fully enumerated</h2>
<p>Complete enumeration of every Lyndon word, nanoseconds per output word. This
is where the suffix-array routes are ruled out: libsais costs 8,346 ns on a
17-byte input and 9,659 ns on 33 bytes — a fixed cost, independent of length —
against a budget under a microsecond per Lyndon word.</p>
{small_table}

<h2>What was tried and dropped</h2>
<p>Two earlier optimisations were reverted rather than kept. A 64-character base
case for the Main-Lorentz recursion is O(window²), so for n ≤ 31 it <em>was</em>
the computation and the cost per output grew linearly; the crossover it produced
reflected that quadratic scan, not the linear algorithm. A single-word bit-parallel
path was faster still — 18.8 ns per output at n = 16, competitive with Nielsen —
but it is O(σn²/w) and cannot support a claim of asymptotic superiority.</p>

<p class="meta">σ = 3 throughout. Estimator: batch time ÷ batch outputs, never
the mean of per-unit ratios. Sampled units are drawn uniformly — a random word
accepted by a border test for Nielsen's parents, a random primitive word
canonicalised to its least rotation for ours — and held in one flat buffer so
the access pattern matches what a real enumerator sees. Nielsen's totals sum
u(k) × per-child cost over every level. Harness:
<code>benchmarks/nielsen_kernel.cpp</code>,
<code>benchmarks/enum_throughput.cpp</code>.</p>
</div>"""

    with open(args.out, "w", encoding="utf-8") as handle:
        handle.write("<title>Unbordered enumeration against Nielsen</title>\n"
                     f"<style>{CSS}</style>\n{body}\n")
    print(f"wrote {args.out}")
    print(f"crossover vs shipped: {cross_orig}, vs tuned: {cross_tuned}")


if __name__ == "__main__":
    main()
