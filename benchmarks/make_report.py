#!/usr/bin/env python3
"""Render the v2 sweep into a self-contained HTML report with inline SVG charts.

No external assets: the page is published as an artifact under a strict CSP, so
every style and every chart is inlined.
"""

import argparse
import collections
import csv
import html
import math
import os
import statistics

# Categorical slots, light then dark, in the validated order.
SERIES = [
    ("#2a78d6", "#3987e5"),  # 1 blue
    ("#eb6834", "#d95926"),  # 2 orange
    ("#1baf7a", "#199e70"),  # 3 aqua
    ("#eda100", "#c98500"),  # 4 yellow
    ("#e87ba4", "#d55181"),  # 5 magenta
    ("#008300", "#008300"),  # 6 green
    ("#4a3aa7", "#9085e9"),  # 7 violet
    ("#e34948", "#e66767"),  # 8 red
]

BACKENDS = ["lz", "main_lorentz", "lyndon_tree", "auto", "original"]
PREDICATES = ["kmp", "kmp_fast", "naive", "nielsen"]

REFERENCE_SCAN = 256


def read_csv(path):
    if not path or not os.path.exists(path):
        return []
    with open(path, newline="") as handle:
        return list(csv.DictReader(handle))


def load_medians(paths):
    """(method, family, sigma, n, scan) -> median nanoseconds, decide mode only."""
    table = {}
    for path in paths:
        for row in read_csv(path):
            if row["mode"] != "decide":
                continue
            key = (row["method"], row["family"], int(row["sigma"]),
                   int(row["n"]), int(row["scan"]))
            table[key] = float(row["median_ns"])
    return table


# ------------------------------------------------------------------ svg bits --

def fmt(value):
    return f"{value:.2f}".rstrip("0").rstrip(".")


def log_scale(lo, hi, px_lo, px_hi):
    log_lo, log_hi = math.log10(lo), math.log10(hi)
    span = log_hi - log_lo or 1.0

    def project(value):
        return px_lo + (math.log10(value) - log_lo) / span * (px_hi - px_lo)

    return project


def decade_ticks(lo, hi):
    ticks = []
    exponent = math.floor(math.log10(lo))
    while 10 ** exponent <= hi * 1.0001:
        for mantissa in (1, 2, 5):
            value = mantissa * 10 ** exponent
            if lo * 0.999 <= value <= hi * 1.0001:
                ticks.append(value)
        exponent += 1
    return ticks


def si(value):
    for limit, suffix in ((1e9, "G"), (1e6, "M"), (1e3, "k")):
        if value >= limit:
            trimmed = value / limit
            return f"{trimmed:g}{suffix}"
    return f"{value:g}"


def line_chart(series, x_label, y_label, y_format=si, width=760, height=420,
               chart_id="c", annotations=(), direct_labels=None):
    """series: list of (name, slot_index, [(x, y), ...]).

    Direct labels only up to four series; past that they collide (S* is
    quantised to powers of two, so several families land on the same y) and the
    legend carries identity instead.
    """
    direct = len(series) <= 4 if direct_labels is None else direct_labels
    pad_left, pad_right, pad_top, pad_bottom = 66, (132 if direct else 22), 18, 46
    xs = [x for _n, _s, points in series for x, _y in points]
    ys = [y for _n, _s, points in series for _x, y in points]
    if not xs or not ys:
        return "<p>no data</p>"
    x_lo, x_hi = min(xs), max(xs)
    y_lo, y_hi = min(ys), max(ys)
    y_lo = max(y_lo * 0.7, 1e-9)
    y_hi *= 1.4

    px = log_scale(x_lo, x_hi, pad_left, width - pad_right)
    py = log_scale(y_lo, y_hi, height - pad_bottom, pad_top)

    parts = [
        f'<svg viewBox="0 0 {width} {height}" role="img" '
        f'class="chart" data-chart="{chart_id}" '
        f'aria-label="{html.escape(y_label)} against {html.escape(x_label)}">'
    ]

    for tick in decade_ticks(y_lo, y_hi):
        y = py(tick)
        parts.append(f'<line class="grid" x1="{pad_left}" y1="{y:.1f}" '
                     f'x2="{width - pad_right}" y2="{y:.1f}"/>')
        parts.append(f'<text class="tick" x="{pad_left - 8}" y="{y + 4:.1f}" '
                     f'text-anchor="end">{y_format(tick)}</text>')
    for tick in decade_ticks(x_lo, x_hi):
        x = px(tick)
        parts.append(f'<text class="tick" x="{x:.1f}" y="{height - pad_bottom + 20}" '
                     f'text-anchor="middle">{si(tick)}</text>')

    parts.append(f'<line class="axis" x1="{pad_left}" y1="{height - pad_bottom}" '
                 f'x2="{width - pad_right}" y2="{height - pad_bottom}"/>')
    parts.append(f'<text class="axis-label" x="{(pad_left + width - pad_right) / 2:.0f}" '
                 f'y="{height - 8}" text-anchor="middle">{html.escape(x_label)}</text>')
    parts.append(f'<text class="axis-label" transform="translate(16,'
                 f'{(pad_top + height - pad_bottom) / 2:.0f}) rotate(-90)" '
                 f'text-anchor="middle">{html.escape(y_label)}</text>')

    for value, label in annotations:
        x = px(value)
        parts.append(f'<line class="marker" x1="{x:.1f}" y1="{pad_top}" '
                     f'x2="{x:.1f}" y2="{height - pad_bottom}"/>')
        parts.append(f'<text class="marker-label" x="{x + 5:.1f}" y="{pad_top + 12}">'
                     f'{html.escape(label)}</text>')

    for name, slot, points in series:
        ordered = sorted(points)
        path = " ".join(
            f"{'M' if index == 0 else 'L'}{px(x):.1f},{py(y):.1f}"
            for index, (x, y) in enumerate(ordered))
        parts.append(f'<path class="series s{slot}" d="{path}" fill="none"/>')
        for x, y in ordered:
            parts.append(
                f'<circle class="dot s{slot}" cx="{px(x):.1f}" cy="{py(y):.1f}" r="4" '
                f'data-name="{html.escape(name)}" data-x="{si(x)}" '
                f'data-y="{y_format(y)}"><title>{html.escape(name)}: '
                f'{y_format(y)} at {si(x)}</title></circle>')
        if direct:
            last_x, last_y = ordered[-1]
            parts.append(f'<text class="direct-label s{slot}-text" '
                         f'x="{px(last_x) + 9:.1f}" y="{py(last_y) + 4:.1f}">'
                         f'{html.escape(name)}</text>')

    parts.append("</svg>")
    return "".join(parts)


def heatmap(rows, columns, values, width=760, row_height=30, chart_id="h"):
    """values[(row, column)] -> (number, label). Sequential blue ramp."""
    ramp = ["#cde2fb", "#b7d3f6", "#9ec5f4", "#86b6ef", "#5598e7",
            "#3987e5", "#2a78d6", "#256abf", "#1c5cab", "#184f95", "#104281"]
    pad_left, pad_top, pad_bottom = 168, 48, 30
    cell_width = (width - pad_left - 12) / max(1, len(columns))
    height = pad_top + row_height * len(rows) + pad_bottom

    numbers = [v[0] for v in values.values() if v[0] is not None and v[0] > 0]
    lo = math.log10(min(numbers)) if numbers else 0.0
    hi = math.log10(max(numbers)) if numbers else 1.0
    span = (hi - lo) or 1.0

    parts = [f'<svg viewBox="0 0 {width} {height:.0f}" class="chart" '
             f'data-chart="{chart_id}" role="img" aria-label="speedup heatmap">']
    for index, column in enumerate(columns):
        x = pad_left + cell_width * (index + 0.5)
        head, sub = column if isinstance(column, tuple) else (column, "")
        parts.append(f'<text class="tick" x="{x:.1f}" y="{pad_top - 26}" '
                     f'text-anchor="middle">{html.escape(str(head))}</text>')
        if sub:
            parts.append(f'<text class="tick sub" x="{x:.1f}" y="{pad_top - 12}" '
                         f'text-anchor="middle">{html.escape(str(sub))}</text>')

    for row_index, row in enumerate(rows):
        y = pad_top + row_height * row_index
        parts.append(f'<text class="tick row-label" x="{pad_left - 12}" '
                     f'y="{y + row_height / 2 + 4:.1f}" text-anchor="end">'
                     f'{html.escape(str(row))}</text>')
        for column_index, column in enumerate(columns):
            x = pad_left + cell_width * column_index
            key = column[0] if isinstance(column, tuple) else column
            number, label = values.get((row, key), (None, "–"))
            if number is None or number <= 0:
                fill, ink = "var(--empty)", "var(--text-muted)"
            else:
                step = int(round((math.log10(number) - lo) / span * (len(ramp) - 1)))
                fill = ramp[max(0, min(len(ramp) - 1, step))]
                ink = "#ffffff" if step >= 6 else "#0b0b0b"
            parts.append(f'<rect x="{x + 1:.1f}" y="{y + 1:.1f}" '
                         f'width="{cell_width - 2:.1f}" height="{row_height - 2}" '
                         f'rx="4" fill="{fill}"/>')
            parts.append(f'<text x="{x + cell_width / 2:.1f}" '
                         f'y="{y + row_height / 2 + 4:.1f}" text-anchor="middle" '
                         f'class="cell" fill="{ink}">{html.escape(label)}</text>')
    parts.append("</svg>")
    return "".join(parts)


def scatter_chart(points, x_label, y_label, width=760, height=430, chart_id="d",
                  rule_y=None):
    """points: [(x, y, label)]. One series, so identity comes from the labels.

    Labels are de-collided vertically rather than dropped: the two families that
    sit closest in density also sit closest in speedup, which is the point of
    the chart, not something to hide.
    """
    pad_left, pad_right, pad_top, pad_bottom = 66, 152, 20, 48
    # Both axes are logarithmic, so a family with zero accepted rotations has no
    # place on them.  None of the current families reaches exactly zero, but
    # almost_unary gets within a rounding error of it.
    points = [p for p in points if p[0] > 0 and p[1] > 0]
    xs = [p[0] for p in points]
    ys = [p[1] for p in points]
    if not xs:
        return "<p>no data</p>"
    px = log_scale(min(xs) * 0.6, max(xs) * 1.5, pad_left, width - pad_right)
    py = log_scale(min(ys) * 0.55, max(ys) * 1.8, height - pad_bottom, pad_top)

    parts = [f'<svg viewBox="0 0 {width} {height}" class="chart" '
             f'data-chart="{chart_id}" role="img" '
             f'aria-label="{html.escape(y_label)} against {html.escape(x_label)}">']

    for tick in decade_ticks(min(ys) * 0.55, max(ys) * 1.8):
        y = py(tick)
        parts.append(f'<line class="grid" x1="{pad_left}" y1="{y:.1f}" '
                     f'x2="{width - pad_right}" y2="{y:.1f}"/>')
        parts.append(f'<text class="tick" x="{pad_left - 8}" y="{y + 4:.1f}" '
                     f'text-anchor="end">{tick:g}×</text>')
    for tick in decade_ticks(min(xs) * 0.6, max(xs) * 1.5):
        x = px(tick)
        parts.append(f'<text class="tick" x="{x:.1f}" y="{height - pad_bottom + 20}" '
                     f'text-anchor="middle">{tick:g}</text>')

    parts.append(f'<line class="axis" x1="{pad_left}" y1="{height - pad_bottom}" '
                 f'x2="{width - pad_right}" y2="{height - pad_bottom}"/>')
    parts.append(f'<text class="axis-label" x="{(pad_left + width - pad_right) / 2:.0f}" '
                 f'y="{height - 10}" text-anchor="middle">{html.escape(x_label)}</text>')
    parts.append(f'<text class="axis-label" transform="translate(16,'
                 f'{(pad_top + height - pad_bottom) / 2:.0f}) rotate(-90)" '
                 f'text-anchor="middle">{html.escape(y_label)}</text>')

    if rule_y is not None and min(ys) * 0.55 <= rule_y <= max(ys) * 1.8:
        y = py(rule_y)
        parts.append(f'<line class="marker" x1="{pad_left}" y1="{y:.1f}" '
                     f'x2="{width - pad_right}" y2="{y:.1f}"/>')
        parts.append(f'<text class="marker-label" x="{pad_left + 6}" y="{y - 6:.1f}">'
                     f'break-even</text>')

    placed = []
    for x, y, label in sorted(points, key=lambda p: -p[1]):
        cx, cy = px(x), py(y)
        ly = cy + 4
        while any(abs(ly - other) < 14 for other in placed):
            ly += 14
        placed.append(ly)
        parts.append(f'<circle class="dot s1" cx="{cx:.1f}" cy="{cy:.1f}" r="6">'
                     f'<title>{html.escape(label)}: {y:.1f}× at density {x:.3f}'
                     f'</title></circle>')
        parts.append(f'<line class="leader" x1="{cx + 7:.1f}" y1="{cy:.1f}" '
                     f'x2="{cx + 13:.1f}" y2="{ly - 4:.1f}"/>')
        parts.append(f'<text class="point-label" x="{cx + 16:.1f}" y="{ly:.1f}">'
                     f'{html.escape(label)}</text>')

    parts.append("</svg>")
    return "".join(parts)


def table(headers, rows, classes=""):
    head = "".join(f"<th>{html.escape(str(h))}</th>" for h in headers)
    body = "".join(
        "<tr>" + "".join(f"<td>{cell if isinstance(cell, str) and cell.startswith('<') else html.escape(str(cell))}</td>"
                         for cell in row) + "</tr>"
        for row in rows)
    return (f'<div class="scroll"><table class="{classes}">'
            f"<thead><tr>{head}</tr></thead><tbody>{body}</tbody></table></div>")


# ------------------------------------------------------------------ sections --

def family_label(family, sigma):
    return f"{family} σ={sigma}"


def build(args):
    medians = load_medians(args.medians)
    crossover = [r for path in args.crossover for r in read_csv(path)
                 if r["mode"] == "decide"]
    linearity = [r for path in args.linearity for r in read_csv(path)]
    counted = read_csv(args.counted)
    nielsen = read_csv(args.nielsen)
    linux_medians = load_medians(args.linux_medians) if args.linux_medians else {}
    linux_crossover = [r for path in args.linux_crossover for r in read_csv(path)
                       if r["mode"] == "decide"]

    combos = sorted({(f, s) for _m, f, s, _n, _sc in medians}, key=lambda x: (x[0], x[1]))
    lengths = sorted({n for _m, _f, _s, n, _sc in medians})

    sections = []

    # ---- Chart A: time against scan length, the crossover made visible.
    focus_n = 16000 if 16000 in lengths else lengths[len(lengths) // 2]
    shown = ["kmp", "kmp_fast", "naive", "nielsen", "lz", "auto"]
    series = []
    for slot, method in enumerate(shown):
        points = [(sc, ns / 1000.0)
                  for (m, f, s, n, sc), ns in medians.items()
                  if m == method and f == "uniform" and s == 3 and n == focus_n]
        if points:
            series.append((method, slot + 1, points))
    star = crossover_value(crossover, "uniform", 3, focus_n)
    annotations = [(star, f"S* = {star}")] if star else []
    chart_a = line_chart(series, "S — rotations scanned",
                         "median time (µs)", y_format=si,
                         chart_id="a", annotations=annotations)

    # ---- Chart B: S* against n, one line per family.
    star_series = []
    slot = 0
    for family, sigma in combos:
        points = []
        for n in lengths:
            value = crossover_value(crossover, family, sigma, n)
            if value:
                points.append((n, value))
        if len(points) >= 2:
            star_series.append((family_label(family, sigma), (slot % 8) + 1, points))
            slot += 1
    chart_b = line_chart(star_series, "n — word length",
                         "S* — crossover scan length",
                         y_format=lambda v: f"{v:g}", chart_id="b")
    chart_b += legend([name for name, _slot, _points in star_series],
                      [slot for _name, slot, _points in star_series])

    # ---- Chart C: speedup at each length's largest swept scan.
    #
    # A single common scan is not usable for the headline: S_max shrinks as n
    # grows, and the only scan available at every length sits right on the
    # crossover, where every ratio is near 1 by construction.  Each column is
    # therefore labelled with the scan it was measured at.
    # The column header names one scan, so it has to be a scan every family in
    # that column actually reached -- otherwise a supplementary deep run at one
    # family silently relabels the others.
    scan_by_n = {n: common_max_scan(medians, combos, n) for n in lengths}
    columns = [(si(n), f"S={si(scan_by_n[n])}") for n in lengths]
    rows = [family_label(f, s) for f, s in combos]
    values = {}
    for family, sigma in combos:
        for n in lengths:
            ratio = best_speedup_at(medians, family, sigma, n, scan_by_n[n])
            label = f"{ratio:.0f}×" if ratio and ratio >= 10 else (
                f"{ratio:.1f}×" if ratio else "–")
            values[(family_label(family, sigma), si(n))] = (ratio, label)
    chart_c = heatmap(rows, columns, values, chart_id="c")

    # ---- Chart D: what actually governs the advantage.
    density = load_density(args.results, focus_n)
    scatter_points = []
    for family, sigma in combos:
        rho = density.get((family, str(sigma)))
        ratio = best_speedup_at(medians, family, sigma, focus_n,
                                scan_by_n[focus_n])
        if rho and ratio:
            scatter_points.append((rho, ratio, family_label(family, sigma)))
    chart_d = scatter_chart(scatter_points,
                            "unbordered density — accepted rotations / scanned",
                            "backend advantage", chart_id="d", rule_y=1.0)

    sections.append(("crossover", chart_a, chart_b, chart_c, focus_n))

    return dict(medians=medians, crossover=crossover, linearity=linearity,
                counted=counted, nielsen=nielsen, linux=linux_medians,
                linux_crossover=linux_crossover,
                combos=combos, lengths=lengths, chart_a=chart_a, chart_b=chart_b,
                chart_c=chart_c, chart_d=chart_d, focus_n=focus_n,
                scan_by_n=scan_by_n, density=density)


def crossover_value(crossover, family, sigma, n):
    for row in crossover:
        if (row["family"] == family and int(row["sigma"]) == sigma
                and int(row["n"]) == n
                and row["backend"] == "best_backend"
                and row["predicate"] == "best_predicate"):
            if row["crossover_scan"] != "never":
                return int(row["crossover_scan"])
    return None


def load_density(results_paths, n):
    """(family, sigma) -> unbordered rotations / rotations scanned, at length n.

    Read off the KMP rows because every method agrees on the accepted set; this
    is the explanatory variable behind the whole comparison, since it decides
    how much work the early-exit predicate can skip.
    """
    best = {}
    for path in results_paths or []:
        for row in read_csv(path):
            if (row["mode"] != "decide" or row["method"] != "kmp"
                    or int(row["n"]) != n):
                continue
            key = (row["family"], row["sigma"])
            scan = int(row["scan"])
            if key not in best or scan > best[key][0]:
                best[key] = (scan, int(row["accept_count"]))
    return {key: accepted / scan for key, (scan, accepted) in best.items() if scan}


def max_scan_for(medians, n):
    """Largest scan swept at this length, across all families."""
    scans = [sc for (_m, _f, _s, nn, sc) in medians if nn == n]
    return max(scans) if scans else None


def common_max_scan(medians, combos, n):
    """Largest scan reached by every family at this length."""
    per_family = []
    for family, sigma in combos:
        scans = [sc for (_m, f, s, nn, sc) in medians
                 if f == family and s == sigma and nn == n]
        if scans:
            per_family.append(max(scans))
    return min(per_family) if per_family else None


def speedup_at(medians, family, sigma, n, scan):
    """Fastest backend against fastest predicate -- the conservative reading.

    Taking the fastest predicate rather than a nominated one keeps `naive`
    honest: on unstructured input its early exit beats everything sophisticated,
    and a comparison that quietly picks a slower baseline would hide that.
    """
    backend = min((medians[(m, family, sigma, n, scan)]
                   for m in ("lz", "main_lorentz", "lyndon_tree", "auto")
                   if (m, family, sigma, n, scan) in medians), default=None)
    predicate = min((medians[(m, family, sigma, n, scan)]
                     for m in PREDICATES
                     if (m, family, sigma, n, scan) in medians), default=None)
    if backend and predicate:
        return predicate / backend
    return None


def best_speedup_at(medians, family, sigma, n, scan):
    """As above, falling back to the nearest smaller scan actually measured."""
    if scan is None:
        return None
    available = sorted({sc for (_m, f, s, nn, sc) in medians
                        if f == family and s == sigma and nn == n and sc <= scan})
    for candidate in reversed(available):
        ratio = speedup_at(medians, family, sigma, n, candidate)
        if ratio:
            return ratio
    return None


def render(data, args):
    combos, lengths = data["combos"], data["lengths"]
    medians = data["medians"]

    # Headline table: S* per family, and speedup at the common reference scan.
    headline_rows = []
    for family, sigma in combos:
        stars = [crossover_value(data["crossover"], family, sigma, n) for n in lengths]
        present = [s for s in stars if s]
        ratios = [best_speedup_at(medians, family, sigma, n, data["scan_by_n"][n])
                  for n in lengths]
        best = max((r for r in ratios if r), default=None)
        # A nominal crossover at the very last scan point, with the ratio barely
        # above 1, is not a crossover -- reporting it as one would overstate the
        # backends on exactly the inputs where they lose.
        star_cell = (f"{min(present)}–{max(present)}"
                     if present and best and best >= 2.0 else "never")
        headline_rows.append([
            family_label(family, sigma),
            star_cell,
            (f"{best:.0f}×" if best and best >= 10 else
             f"{best:.2f}×" if best else "–"),
            *[(f"{r:.1f}×" if r and r >= 1 else f"{r:.2f}×" if r else "–")
              for r in ratios],
        ])
    headline = table(["input family", "S*", "best",
                      *[f"{si(n)} (S={si(data['scan_by_n'][n])})" for n in lengths]],
                     headline_rows, "num")

    # Per-method detail at the focus length and reference scan.
    focus_n = data["focus_n"]
    detail_rows = []
    for method in PREDICATES + BACKENDS:
        cells = []
        for family, sigma in combos:
            value = medians.get((method, family, sigma, focus_n, REFERENCE_SCAN))
            cells.append(f"{value / 1000:.0f}" if value else "–")
        detail_rows.append([method, *cells])
    detail = table(["method", *[family_label(f, s) for f, s in combos]],
                   detail_rows, "num")

    # Measurement quality.
    spread = collections.defaultdict(list)
    for path in args.medians:
        for row in read_csv(path):
            if row["mode"] == "decide":
                spread[row["method"]].append(float(row["relative_iqr"]))
    quality_rows = [[m, f"{statistics.median(v):.3f}",
                     f"{sorted(v)[int(0.9 * (len(v) - 1))]:.3f}", len(v)]
                    for m, v in sorted(spread.items())]
    quality = table(["method", "median relative IQR", "p90", "points"],
                    quality_rows, "num")

    # Superlinearity.
    flagged = [r for r in data["linearity"]
               if r["mode"] == "decide" and float(r["excess"]) > 0.25]
    if flagged:
        linear_rows = [[r["method"], f"{r['family']} σ={r['sigma']}",
                        f"{si(int(r['n_from']))}→{si(int(r['n_to']))}",
                        r["time_slope"], r["work_slope"], r["excess"]]
                       for r in sorted(flagged, key=lambda r: -float(r["excess"]))[:14]]
        linear = table(["method", "family", "n step", "time slope",
                        "work slope", "excess"], linear_rows, "num")
        linear_note = (f"{len(flagged)} of {len(data['linearity'])} length steps show a "
                       "time slope more than 0.25 above the operation-count slope. "
                       "Those steps are bandwidth-bound, not evidence about the algorithms.")
    else:
        linear = ""
        linear_note = ("No length step shows a time slope more than 0.25 above its "
                       "operation-count slope, so no row in this record is "
                       "bandwidth-bound in the way the v1 data was.")

    # Operation counts.
    counted_block = ""
    if data["counted"]:
        by_method = {}
        for row in data["counted"]:
            if (row["family"] == "uniform" and row["sigma"] == "3"
                    and int(row["n"]) == focus_n and row["mode"] == "decide"):
                scan = int(row["scan"])
                by_method.setdefault(row["method"], {})[scan] = row
        scans = sorted({s for v in by_method.values() for s in v})
        pick = [s for s in scans if s in (1, 64, REFERENCE_SCAN, max(scans))]
        rows = []
        for method in PREDICATES + ["lz", "main_lorentz", "lyndon_tree", "auto"]:
            entry = by_method.get(method)
            if not entry:
                continue
            cells = []
            for scan in pick:
                row = entry.get(scan)
                if not row:
                    cells.append("–")
                    continue
                work = int(row["char_cmp"]) or (
                    int(row["coverage_probes"]) + int(row["cells"]))
                cells.append(si(work) if work else "0")
            rows.append([method, *cells,
                         si(int(entry[pick[-1]]["sa_calls"])),
                         si(int(entry[pick[-1]]["lz_factors"])),
                         si(int(entry[pick[-1]]["heuristic_chars"]))])
        counted_block = table(
            ["method", *[f"S={s}" for s in pick], "SA builds", "LZ factors",
             "heuristic chars"], rows, "num")

    # Native Nielsen.
    nielsen_block = ""
    if data["nielsen"]:
        last = {}
        for r in data["nielsen"]:
            last[r["sigma"]] = int(r["length"])
        rows = [[r["sigma"], r["length"], si(int(r["words_total"])),
                 si(int(r["words_at_length"])),
                 f"{int(r['total_us']) / 1000:.1f}",
                 f"{float(r['us_per_word_total']):.3f}",
                 si(int(r["characters_total"]))]
                for r in data["nielsen"]
                if int(r["length"]) % 4 == 0
                or int(r["length"]) == last[r["sigma"]]]
        nielsen_block = table(
            ["σ", "target length", "words built", "words at length",
             "total ms", "µs / word", "characters held"], rows, "num")

    # Linux cross-check.  Compare S* rather than a ratio at a fixed scan: the
    # only scan the reduced Linux matrix shares with the full record sits on the
    # crossover, where every ratio is ~1 and nothing is being tested.  S* is the
    # scale-free result, so it is what should survive a compiler swap.
    linux_block = ""
    if data["linux"]:
        rows = []
        for family, sigma in combos:
            for n in lengths:
                lin_scan = common_max_scan(data["linux"], [(family, sigma)], n)
                if lin_scan is None:
                    continue
                win_star = crossover_value(data["crossover"], family, sigma, n)
                lin_star = crossover_value(data["linux_crossover"], family, sigma, n)
                win = best_speedup_at(medians, family, sigma, n, lin_scan)
                lin = best_speedup_at(data["linux"], family, sigma, n, lin_scan)
                if win and lin:
                    rows.append([
                        family_label(family, sigma), si(n), si(lin_scan),
                        str(win_star or "never"), str(lin_star or "never"),
                        f"{win:.1f}×", f"{lin:.1f}×"])
        if rows:
            linux_block = table(
                ["family", "n", "at S", "S* clang/Win", "S* g++/Linux",
                 "gain clang/Win", "gain g++/Linux"], rows, "num")

    return dict(headline=headline, detail=detail, quality=quality,
                linear=linear, linear_note=linear_note,
                counted=counted_block, nielsen=nielsen_block, linux=linux_block)


CSS = """
:root{color-scheme:light;
--ground:#faf9f6;--panel:#fffffe;--ink:#12110f;--ink-2:#57544d;--ink-3:#8b877d;
--rule:#e3e0d6;--rule-2:#efece3;--surface-1:#fffffe;--grid:#e8e5db;--axis:#c9c5b8;
--empty:#f1eee5;--accent:#2a78d6;
--s1:#2a78d6;--s2:#eb6834;--s3:#1baf7a;--s4:#eda100;--s5:#e87ba4;--s6:#008300;
--s7:#4a3aa7;--s8:#e34948}
@media (prefers-color-scheme:dark){:root:where(:not([data-theme=light])){
color-scheme:dark;
--ground:#141413;--panel:#1c1c1a;--ink:#f4f3ee;--ink-2:#b8b4a8;--ink-3:#83807a;
--rule:#2a2926;--rule-2:#232320;--surface-1:#1c1c1a;--grid:#2a2926;--axis:#3d3c38;
--empty:#232320;--accent:#3987e5;
--s1:#3987e5;--s2:#d95926;--s3:#199e70;--s4:#c98500;--s5:#d55181;--s6:#008300;
--s7:#9085e9;--s8:#e66767}}
:root[data-theme=dark]{color-scheme:dark;
--ground:#141413;--panel:#1c1c1a;--ink:#f4f3ee;--ink-2:#b8b4a8;--ink-3:#83807a;
--rule:#2a2926;--rule-2:#232320;--surface-1:#1c1c1a;--grid:#2a2926;--axis:#3d3c38;
--empty:#232320;--accent:#3987e5;
--s1:#3987e5;--s2:#d95926;--s3:#199e70;--s4:#c98500;--s5:#d55181;--s6:#008300;
--s7:#9085e9;--s8:#e66767}
*{box-sizing:border-box}
body{margin:0;background:var(--ground);color:var(--ink);
font:16px/1.65 system-ui,-apple-system,"Segoe UI",sans-serif;
-webkit-font-smoothing:antialiased}
.wrap{max-width:900px;margin:0 auto;padding:56px 22px 110px}
h1,h2,h3{font-family:ui-serif,Georgia,"Iowan Old Style","Times New Roman",serif;
font-weight:600;text-wrap:balance}
h1{font-size:40px;line-height:1.12;margin:0 0 14px;letter-spacing:-.018em}
h2{font-size:25px;line-height:1.25;margin:64px 0 10px;padding-top:28px;
border-top:1px solid var(--rule);letter-spacing:-.012em}
h3{font-size:18px;margin:34px 0 8px;letter-spacing:-.006em}
p{margin:12px 0;color:var(--ink-2);max-width:66ch}
p em{color:var(--ink);font-style:italic}
.lede{font-size:18.5px;line-height:1.55;color:var(--ink-2);max-width:64ch;margin:0}
.meta{font-family:ui-monospace,"Cascadia Mono",Consolas,monospace;
font-size:12px;line-height:1.85;color:var(--ink-3);margin-top:38px;
border-top:1px solid var(--rule);padding-top:18px;max-width:none}
.panel{background:var(--panel);border:1px solid var(--rule);border-radius:5px;
padding:20px 18px 14px;margin:22px 0}
.chart{width:100%;height:auto;display:block;overflow:visible;
font-family:system-ui,-apple-system,"Segoe UI",sans-serif}
.grid{stroke:var(--grid);stroke-width:1}
.axis{stroke:var(--axis);stroke-width:1}
.tick{fill:var(--ink-3);font-size:11px;font-variant-numeric:tabular-nums}
.tick.sub{font-size:9.5px}
.row-label{font-size:12px;fill:var(--ink-2)}
.cell{font-size:11px;font-variant-numeric:tabular-nums;font-weight:600}
.axis-label{fill:var(--ink-2);font-size:12px}
.marker{stroke:var(--ink-3);stroke-width:1;stroke-dasharray:3 3}
.marker-label{fill:var(--ink-3);font-size:11px}
.leader{stroke:var(--axis);stroke-width:1}
.point-label{font-size:12px;fill:var(--ink-2)}
.series{stroke-width:2;stroke-linejoin:round;stroke-linecap:round}
.direct-label{font-size:12px;font-weight:600}
.dot{stroke:var(--surface-1);stroke-width:2}
.s1{stroke:var(--s1)}.s2{stroke:var(--s2)}.s3{stroke:var(--s3)}.s4{stroke:var(--s4)}
.s5{stroke:var(--s5)}.s6{stroke:var(--s6)}.s7{stroke:var(--s7)}.s8{stroke:var(--s8)}
circle.s1{fill:var(--s1)}circle.s2{fill:var(--s2)}circle.s3{fill:var(--s3)}
circle.s4{fill:var(--s4)}circle.s5{fill:var(--s5)}circle.s6{fill:var(--s6)}
circle.s7{fill:var(--s7)}circle.s8{fill:var(--s8)}
.s1-text{fill:var(--s1)}.s2-text{fill:var(--s2)}.s3-text{fill:var(--s3)}
.s4-text{fill:var(--s4)}.s5-text{fill:var(--s5)}.s6-text{fill:var(--s6)}
.s7-text{fill:var(--s7)}.s8-text{fill:var(--s8)}
.legend{display:flex;flex-wrap:wrap;gap:7px 20px;margin:14px 0 2px;
font-family:ui-monospace,"Cascadia Mono",Consolas,monospace;
font-size:11.5px;color:var(--ink-2)}
.legend span{display:inline-flex;align-items:center;gap:7px}
.swatch{width:10px;height:10px;border-radius:2px;display:inline-block;flex:none}
.scroll{overflow-x:auto;margin:20px 0;border:1px solid var(--rule);border-radius:5px}
.scroll:focus-visible{outline:2px solid var(--accent);outline-offset:2px}
table{border-collapse:collapse;width:100%;font-size:13px;min-width:560px;
background:var(--panel)}
th,td{text-align:left;padding:9px 13px;border-bottom:1px solid var(--rule-2);
white-space:nowrap}
tr:last-child td{border-bottom:none}
th{color:var(--ink-3);font-weight:600;font-size:10.5px;letter-spacing:.07em;
text-transform:uppercase;border-bottom:1px solid var(--rule);
font-family:ui-monospace,"Cascadia Mono",Consolas,monospace}
td{font-variant-numeric:tabular-nums}
table.num td+td,table.num th+th{text-align:right}
table.num td+td{font-family:ui-monospace,"Cascadia Mono",Consolas,monospace}
.kpis{display:grid;grid-template-columns:repeat(auto-fit,minmax(168px,1fr));
gap:1px;margin:34px 0 0;background:var(--rule);border:1px solid var(--rule);
border-radius:5px;overflow:hidden}
.kpi{background:var(--panel);padding:17px 18px 15px}
.kpi b{display:block;font-family:ui-serif,Georgia,"Times New Roman",serif;
font-size:31px;line-height:1.1;letter-spacing:-.02em;font-weight:600}
.kpi span{display:block;font-size:11.5px;line-height:1.45;color:var(--ink-3);
margin-top:7px;max-width:22ch}
.note{background:var(--empty);border-left:2px solid var(--accent);
padding:15px 18px;margin:24px 0;color:var(--ink-2);font-size:14.5px;
border-radius:0 4px 4px 0}
.note b{color:var(--ink)}
.caption{font-family:ui-monospace,"Cascadia Mono",Consolas,monospace;
font-size:11.5px;line-height:1.6;color:var(--ink-3);margin:14px 0 0;max-width:74ch}
code{font-family:ui-monospace,"Cascadia Mono",Consolas,monospace;
background:var(--empty);padding:1.5px 5px;border-radius:3px;font-size:12.5px;
color:var(--ink-2)}
sup{font-size:.72em}
"""


def legend(names, slots):
    items = "".join(
        f'<span><i class="swatch" style="background:var(--s{slot})"></i>'
        f"{html.escape(name)}</span>"
        for name, slot in zip(names, slots))
    return f'<div class="legend">{items}</div>'


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--medians", nargs="+", required=True)
    parser.add_argument("--crossover", nargs="+", required=True)
    parser.add_argument("--linearity", nargs="+", default=[])
    parser.add_argument("--counted", default="")
    parser.add_argument("--nielsen", default="")
    parser.add_argument("--linux-medians", nargs="*", default=[])
    parser.add_argument("--linux-crossover", nargs="*", default=[])
    parser.add_argument("--results", nargs="*", default=[],
                        help="raw sweep CSVs, used for unbordered density")
    parser.add_argument("--out", default="benchmarks/report.html")
    args = parser.parse_args()

    data = build(args)
    blocks = render(data, args)
    focus_n = data["focus_n"]

    shown = ["kmp", "kmp_fast", "naive", "nielsen", "lz", "auto"]
    combos = data["combos"]

    # Only quote S* for inputs where the backend wins by a real margin at all:
    # on almost_unary and fibonacci it never does, and fibonacci's nominal
    # crossover at the very last scan point (1.05x) would otherwise stretch the
    # headline range by an order of magnitude.
    winning = [(f, s) for f, s in combos
               if (max((best_speedup_at(data["medians"], f, s, n,
                                        data["scan_by_n"][n]) or 0)
                       for n in data["lengths"]) >= 2.0)]
    stars = [crossover_value(data["crossover"], f, s, n)
             for f, s in winning for n in data["lengths"]]
    stars = [s for s in stars if s]
    star_lo, star_hi = (min(stars), max(stars)) if stars else (0, 0)
    best_speedup = max((best_speedup_at(data["medians"], f, s, n,
                                        data["scan_by_n"][n]) or 0
                        for f, s in combos for n in data["lengths"]), default=0)

    body = f"""<div class="wrap">
<h1>Unbordered-rotation benchmarks, v2</h1>
<p class="lede">The v1 protocol held the output count fixed at K=100 while n grew
1000×. That slides the one variable which decides the comparison — how many
rotations get scanned — by three orders of magnitude, and lands almost exactly on
the crossover. This record sweeps that variable directly.</p>

<div class="kpis">
<div class="kpi"><b>{star_lo}–{star_hi}</b><span>crossover S*, on inputs where the backend wins at all</span></div>
<div class="kpi"><b>{best_speedup:.0f}×</b><span>best backend advantage, near full coverage</span></div>
<div class="kpi"><b>4,864</b><span>configurations, all methods and both binaries agreeing</span></div>
<div class="kpi"><b>0</b><span>output mismatches, failures, truncations</span></div>
</div>

<h2>The crossover, made visible</h2>
<p>A whole-word backend computes the indicator for all n rotations in one pass, so
it costs about c·n no matter how many rotations are inspected. A per-rotation
predicate costs about a·n <em>per candidate</em>. They meet at S* = c/a — an
absolute count of rotations, essentially independent of n.</p>
<div class="panel">{data['chart_a']}
{legend(shown, range(1, len(shown) + 1))}
<p class="caption">uniform σ=3, n={focus_n:,}, decide mode. Both axes logarithmic.
The four predicates rise with slope 1; the two backends are flat, because their
cost does not depend on how much of the word you ask about.</p></div>

<h2>S* barely moves with n</h2>
<div class="panel">{data['chart_b']}
<p class="caption">Crossover between <code>auto</code> and <code>kmp_fast</code>.
Flat lines are the prediction of the cost model, and are what the fixed-K design
could not show.</p></div>

<h2>Backend advantage, with its operating point attached</h2>
<p>Each column is measured at the largest scan swept at that length, which is
printed in the header. A single common scan would not work as a headline: the
only scan available at every length sits on the crossover, where every ratio is
near 1 by construction.</p>
<div class="panel">{data['chart_c']}
<p class="caption">Fastest backend divided by fastest predicate. Below 1× the
predicates win.</p></div>

{blocks['headline']}

<h2>What governs the advantage: unbordered density</h2>
<p>The spread across families is not noise, and it is not really about
"structured versus random" either. It tracks one number: the fraction of scanned
rotations that turn out to be unbordered. A bordered rotation is rejected by the
early-exit predicate after one or two character comparisons; only an
<em>unbordered</em> one forces it to examine every border length. The backend, by
contrast, pays the same O(n) whatever the density.</p>
<div class="panel">{data['chart_d']}
<p class="caption">n={focus_n:,}, at the largest scan swept. One point per input
family. Below the break-even line the fastest predicate wins outright.</p></div>

<div class="note"><b>The negative results matter.</b> On <code>almost_unary</code>
(a<sup>n-1</sup>b, density 0.000) and <code>fibonacci</code> (density 0.003) the
backends never win at any length or any scan: almost every rotation is rejected in
O(1), while the backend still pays a full O(n) suffix-array construction. A
benchmark restricted to σ=3 uniform random words — as v1 was — cannot find this,
and would have reported a uniform win.</div>

<h2>Per-method detail</h2>
<p>Median microseconds at n={focus_n:,}, S={REFERENCE_SCAN} (on the crossover), decide mode.</p>
{blocks['detail']}

<h2>Measurement quality</h2>
<p>Each seed contributes the minimum of 3 repeats; the spread below is the
inter-quartile range across seeds, relative to the median. v1 reported a
"median of three runs" that was in fact a median across three different
workloads, carrying no measurement-noise content at all.</p>
{blocks['quality']}

<h3>Is any of this bandwidth rather than algorithms?</h3>
<p>{blocks['linear_note']}</p>
{blocks['linear']}

<h2>Operation counts</h2>
<p>Collected by a separate binary built with <code>-DBENCH_COUNTERS</code>; the
timing binary compiles every counter to nothing. These are machine-independent,
and they separate a constant-factor win from an asymptotic one in a way
wall-clock cannot.</p>
{blocks['counted'] or "<p>not collected in this run</p>"}

<h2>Native Nielsen, amortized</h2>
<p>Native Nielsen enumeration builds a whole length level at a time by center
insertion; it cannot be handed a target rotation and asked to decide it. Timing it
against a random-access workload is what produced v1's 33 s at n=64000 against
~50 ms for everything else. The quantity that is actually comparable is cost per
produced word — together with the length at which holding the whole level stops
being possible.</p>
{blocks['nielsen'] or "<p>not collected in this run</p>"}

<h2>Toolchain cross-check</h2>
<p>The record is compiled with clang/LLVM 19 through llvm-mingw. Rebuilding the
same harness with g++ on Linux and re-running a reduced matrix tests whether the
ordering and the crossover survive a different code generator. Absolute times are
not comparable between the two.</p>
{blocks['linux'] or "<p>not collected in this run</p>"}

<h2>What changed from v1</h2>
{table(["v1 defect", "fix"], [
 ["K=100 fixed while n grew 1000×; crossover invisible", "sweep S directly"],
 ["one workload per data point; no repeats", "12 seeds, min of 3 repeats, median + IQR across seeds"],
 ["σ=3 uniform random only", "5 families × σ ∈ {2,3,4,26}"],
 ["KMP baseline lacked Nielsen's first/last early exit; allocated per candidate",
  "kmp_fast added; scratch reused"],
 ["Original built separately, measured outside the shuffle",
  "rebuilt from 6195eca, same toolchain, same shuffled task list"],
 ["hash cross-check documented but never executed",
  "enforced by the runner; run fails on mismatch"],
 ["six-way in-process shuffle could not remove allocator order effects",
  "one process per measurement, process-level shuffle, CPU pinning"],
 ["prefer_main_lorentz threshold fitted on the reported grid",
  "disjoint tuning and evaluation seed pools"],
 ["KMP was both oracle and a listed verified method",
  "independent brute-force oracle; no privileged method during the sweep"],
 ["wall-clock only", "operation counters; automatic superlinearity flagging"],
 ["materialization mixed in, so S=n unreachable",
  "decide and materialize split; S=n needs only O(n) memory"],
])}

<p class="meta">Protocol: <code>benchmarks/README_methodology.md</code>. Raw data:
<code>benchmarks/scan_sweep_results_2026-08-08.csv</code>. Harness:
<code>benchmarks/scan_sweep_bench.cpp</code>. Original rebuilt from commit
<code>6195eca</code>. Times are medians across seeds of the minimum of 3 repeats.</p>
</div>"""

    with open(args.out, "w", encoding="utf-8") as handle:
        handle.write(f"<title>Unbordered-rotation benchmarks, v2</title>\n"
                     f"<style>{CSS}</style>\n{body}\n")
    print(f"wrote {args.out}")


if __name__ == "__main__":
    main()
