#!/usr/bin/env python3
"""Progress map for the decomp: a treemap of main's code, sized by bytes, coloured by match.

  python tools/progress_map.py [--svg docs/progress.svg] [--html build/progress.html] [--json build/progress.json]

When data/units.csv exists (written by tools/units.py), each cell is one unit (a recovered
source file), and cells are grouped by the unit's top-level area (AngelScript, script, wld,
gfx, ...). Without it, each cell is a 64 KiB slice of .text, grouped by region.
Regions from data/regions.csv (AngelScript, ...) are always summarised separately; everything
else is "Game code". Library rows (Quality L) are drawn but not counted.
"""
import argparse
import bisect
import colorsys
import csv
import datetime
import html
import json
import math
import os
import re
import subprocess

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BASE = 0x7100000000
BLOCK = 0x10000
DONE = ("O",)
NEAR = ("m", "M")


def git_head():
    try:
        return subprocess.run(["git", "rev-parse", "--short", "HEAD"], cwd=ROOT, capture_output=True,
                              text=True, check=True).stdout.strip()
    except (OSError, subprocess.CalledProcessError):
        return ""


def load():
    with open(os.path.join(ROOT, "data", "functions.csv"), newline="") as f:
        rows = [(int(r[0], 16) - BASE, r[1], int(r[2]), r[3]) for r in list(csv.reader(f))[1:]]
    regions = []
    path = os.path.join(ROOT, "data", "regions.csv")
    if os.path.exists(path):
        with open(path, newline="") as f:
            for r in csv.DictReader(f):
                regions.append((r["Name"], int(r["Start"], 16) - BASE, int(r["End"], 16) - BASE, r["Kind"]))
    return rows, regions


def load_units():
    """Units from data/units.csv, or None when the file does not exist."""
    path = os.path.join(ROOT, "data", "units.csv")
    if not os.path.exists(path):
        return None
    with open(path, newline="") as f:
        return [{"name": r["Unit"], "a": int(r["Start"], 16) - BASE, "e": int(r["End"], 16) - BASE,
                 "ev": r["Evidence"], "cf": r["Confidence"]} for r in csv.DictReader(f)]


AREAS = 10  # largest top-level areas drawn as their own group; the rest are "other"


def area_of(unit):
    return unit.split("/")[0]


def label_of(name):
    """Short owner label from a mangled name: namespace::Class or Class."""
    m = re.match(r"_ZN?K?((?:\d+[A-Za-z_]\w*)+)", name)
    if not m:
        return None
    parts, s = [], m.group(1)
    while s:
        n = re.match(r"\d+", s)
        if not n:
            break
        k = int(n.group())
        parts.append(s[len(n.group()):len(n.group()) + k])
        s = s[len(n.group()) + k:]
    if len(parts) > 1:
        parts = parts[:-1]  # drop the function name
    return "::".join(parts[:3])


def build(rows, regions):
    def region_of(addr):
        for name, a, b, kind in regions:
            if a <= addr < b:
                return name, kind
        return "Game code", "game"

    cells = {}
    for addr, q, size, name in rows:
        reg, kind = region_of(addr)
        key = (reg, addr // BLOCK)
        c = cells.setdefault(key, {"g": reg, "k": kind, "a": addr, "e": addr + size, "s": 0, "o": 0, "n": 0,
                                   "lib": 0, "fn": 0, "fo": 0, "named": 0, "owners": {}})
        c["a"] = min(c["a"], addr)
        c["e"] = max(c["e"], addr + size)
        if q == "L":
            c["lib"] += size
            continue
        c["s"] += size
        c["fn"] += 1
        if q in DONE:
            c["o"] += size
            c["fo"] += 1
        elif q in NEAR:
            c["n"] += size
        if name:
            c["named"] += 1
            lab = label_of(name)
            if lab:
                c["owners"][lab] = c["owners"].get(lab, 0) + size
    out = []
    for c in cells.values():
        if c["s"] == 0:
            continue
        owners = sorted(c["owners"].items(), key=lambda kv: -kv[1])[:3]
        out.append({"g": c["g"], "k": c["k"], "a": f"{BASE + c['a']:#x}", "e": f"{BASE + c['e']:#x}", "s": c["s"],
                    "o": c["o"], "n": c["n"], "fn": c["fn"], "fo": c["fo"], "named": c["named"],
                    "own": [o for o, _ in owners], "p": round(100 * c["o"] / c["s"], 2)})
    out.sort(key=lambda c: c["a"])
    return out


def summary(rows):
    s = {"bytes": 0, "o": 0, "n": 0, "fn": 0, "fo": 0, "fnear": 0, "named": 0, "lib": 0}
    for _, q, size, name in rows:
        if q == "L":
            s["lib"] += size
            continue
        s["bytes"] += size
        s["fn"] += 1
        if name:
            s["named"] += 1
        if q in DONE:
            s["o"] += size
            s["fo"] += 1
        elif q in NEAR:
            s["n"] += size
            s["fnear"] += 1
    return s


def group_summary(cells):
    groups = {}
    for c in cells:
        g = groups.setdefault(c["g"], {"g": c["g"], "k": c["k"], "s": 0, "o": 0, "n": 0, "fn": 0, "fo": 0, "named": 0})
        for k in ("s", "o", "n", "fn", "fo", "named"):
            g[k] += c[k]
    return sorted(groups.values(), key=lambda g: -g["s"])


def region_summary(rows, regions):
    """Per-region totals (AngelScript, Game code, ...) straight from the function list."""
    groups = {}
    for addr, q, size, name in rows:
        if q == "L":
            continue
        reg, kind = next(((n, k) for n, a, b, k in regions if a <= addr < b), ("Game code", "game"))
        g = groups.setdefault(reg, {"g": reg, "k": kind, "s": 0, "o": 0, "n": 0, "fn": 0, "fo": 0, "named": 0})
        g["s"] += size
        g["fn"] += 1
        g["named"] += bool(name)
        if q in DONE:
            g["o"] += size
            g["fo"] += 1
        elif q in NEAR:
            g["n"] += size
    return sorted(groups.values(), key=lambda g: -g["s"])


def build_units(rows, regions, units):
    """One cell per unit of data/units.csv, grouped by top-level area."""
    starts = [u["a"] for u in units]
    size_of = {}
    for u in units:
        a = area_of(u["name"])
        size_of[a] = size_of.get(a, 0) + u["e"] - u["a"]
    big = {a for a, _ in sorted(size_of.items(), key=lambda kv: -kv[1])[:AREAS]} | {"unknown"}
    cells = [{"g": area_of(u["name"]) if area_of(u["name"]) in big else "other", "u": u["name"], "ev": u["ev"],
              "cf": u["cf"], "a": u["a"], "e": u["e"], "s": 0, "o": 0, "n": 0, "lib": 0, "fn": 0, "fo": 0,
              "named": 0, "owners": {}} for u in units]
    for addr, q, size, name in rows:
        c = cells[max(0, bisect.bisect_right(starts, addr) - 1)]
        if q == "L":
            c["lib"] += size
            continue
        c["s"] += size
        c["fn"] += 1
        if q in DONE:
            c["o"] += size
            c["fo"] += 1
        elif q in NEAR:
            c["n"] += size
        if name:
            c["named"] += 1
            lab = label_of(name)
            if lab:
                c["owners"][lab] = c["owners"].get(lab, 0) + size
    out = []
    for c in cells:
        if c["s"] == 0:
            continue
        reg = next(((n, k) for n, a, b, k in regions if a <= c["a"] < b), ("Game code", "game"))
        owners = sorted(c["owners"].items(), key=lambda kv: -kv[1])[:3]
        out.append({"g": c["g"], "k": reg[1], "r": reg[0], "u": c["u"], "ev": c["ev"], "cf": c["cf"],
                    "a": f"{BASE + c['a']:#x}", "e": f"{BASE + c['e']:#x}", "s": c["s"], "o": c["o"], "n": c["n"],
                    "fn": c["fn"], "fo": c["fo"], "named": c["named"], "own": [o for o, _ in owners],
                    "p": round(100 * c["o"] / c["s"], 2)})
    return out


def payload():
    rows, regions = load()
    units = load_units()
    if units:
        cells = build_units(rows, regions, units)
        areas = group_summary(cells)
    else:
        cells = build(rows, regions)
        areas = group_summary(cells)
    return {"generated": datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%d %H:%M UTC"),
            "commit": git_head(), "mode": "units" if units else "slices", "overall": summary(rows),
            "groups": region_summary(rows, regions), "areas": areas, "cells": cells}


# ------------------------------------------------------------------ rendering

def squarify(values, x, y, w, h):
    out = []
    total = sum(values)
    if total <= 0 or w <= 0 or h <= 0:
        return [(x, y, 0, 0)] * len(values)
    scale = w * h / total
    rest = [v * scale for v in values]
    row = []

    def worst(r, length):
        s = sum(r)
        return max(length * length * max(r) / (s * s), s * s / (length * length * min(r)))

    def lay():
        nonlocal x, y, w, h
        s = sum(row)
        if w >= h:
            cw = s / h if h else 0
            cy = y
            for a in row:
                ch = a / cw if cw else 0
                out.append((x, cy, cw, ch))
                cy += ch
            x += cw
            w -= cw
        else:
            ch = s / w if w else 0
            cx = x
            for a in row:
                cw = a / ch if ch else 0
                out.append((cx, y, cw, ch))
                cx += cw
            y += ch
            h -= ch

    i = 0
    while i < len(rest):
        length = min(w, h)
        if not row or worst(row + [rest[i]], length) <= worst(row, length):
            row.append(rest[i])
            i += 1
        else:
            lay()
            row = []
    if row:
        lay()
    return out


def cell_color(p):
    if p >= 100:
        return "#30a454"
    if p <= 0:
        return "#3a4140"
    t = max(0.0, min(99.99, p)) / 100
    hue = t * 85 / 360
    sat = (62 + 13 * math.sin(t * math.pi)) / 100
    light = (52 + 3 * math.sin(t * math.pi)) / 100
    r, g, b = colorsys.hls_to_rgb(hue, light, sat)
    return "#%02x%02x%02x" % (round(r * 255), round(g * 255), round(b * 255))


def render_svg(p, width=960, height=540):
    """Static treemap for the README (no scripts, renders on GitHub). Cells keep address order."""
    o = p["overall"]
    head = 28
    parts = [
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{width}" height="{height + head}" '
        f'viewBox="0 0 {width} {height + head}" font-family="Helvetica,Arial,sans-serif">',
        f'<rect width="{width}" height="{height + head}" fill="#14181a"/>',
        f'<text x="8" y="19" font-size="14" fill="#e8ece8">Code {100 * o["o"] / o["bytes"]:.2f}% matching · '
        f'functions {o["fo"]}/{o["fn"]} · named {o["named"]}/{o["fn"]}</text>',
        f'<text x="{width - 8}" y="19" font-size="11" fill="#9aa49c" text-anchor="end">'
        f'{html.escape(p.get("commit") or "")} · {p["generated"]}</text>',
    ]
    labels = []
    groups = p.get("areas") or p["groups"]
    for (gx, gy, gw, gh), g in zip(squarify([g["s"] for g in groups], 0, head, width, height), groups):
        cs = sorted((c for c in p["cells"] if c["g"] == g["g"]), key=lambda c: -c["s"])
        for (x, y, w, h), c in zip(squarify([c["s"] for c in cs], gx + 1, gy + 1, gw - 2, gh - 2), cs):
            if w < 0.3 or h < 0.3:
                continue
            parts.append(f'<rect x="{x:.1f}" y="{y:.1f}" width="{w:.1f}" height="{h:.1f}" fill="{cell_color(c["p"])}" '
                         f'stroke="#14181a" stroke-width="0.5"/>')
        parts.append(f'<rect x="{gx:.1f}" y="{gy:.1f}" width="{gw:.1f}" height="{gh:.1f}" fill="none" '
                     f'stroke="#14181a" stroke-width="2"/>')
        if gw > 60 and gh > 18:
            text = f'{g["g"]} {100 * g["o"] / g["s"]:.1f}%'
            tw = min(gw - 6, 6.2 * len(text) + 8)
            labels.append(f'<rect x="{gx + 3:.1f}" y="{gy + 3:.1f}" width="{tw:.1f}" height="14" rx="2" '
                          f'fill="#ffffff" fill-opacity="0.8"/><text x="{gx + 7:.1f}" y="{gy + 14:.1f}" '
                          f'font-size="10.5" font-weight="bold" fill="#111">{html.escape(text)}</text>')
    parts += labels
    parts.append("</svg>")
    return "\n".join(parts)


def short_name(name):
    """Class::function from a mangled name, without the argument types."""
    m = re.match(r"_ZN?K?", name)
    parts, s = [], name[m.end():] if m else ""
    while n := re.match(r"\d+", s):
        k = len(n.group()) + int(n.group())
        parts.append(s[len(n.group()):k])
        s = s[k:]
        if not name.startswith("_ZN"):
            break
    return "::".join(parts) or name


def render_html(p):
    with open(os.path.join(ROOT, "tools", "progress_map.html"), encoding="utf-8") as f:
        tpl = f.read()
    rows, _ = load()
    cells = [{k: v for k, v in c.items() if k not in ("ev", "cf")} for c in p["cells"]]
    p = dict(p, cells=cells, todo=[[short_name(name), size] for _, q, size, name in rows if q not in DONE + ("L",)])
    data = json.dumps(p, separators=(",", ":")).replace("</", "<\\/")
    return tpl.replace("__DATA__", data)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--svg", default=os.path.join(ROOT, "docs", "progress.svg"))
    ap.add_argument("--html", default=os.path.join(ROOT, "build", "progress.html"))
    ap.add_argument("--json", default=os.path.join(ROOT, "build", "progress.json"))
    a = ap.parse_args()
    p = payload()
    for path, text in ((a.svg, render_svg(p)), (a.html, render_html(p)), (a.json, json.dumps(p, indent=1))):
        os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
    o = p["overall"]
    print(f"code {100 * o['o'] / o['bytes']:.3f}% matching, {len(p['cells'])} cells -> {a.svg}, {a.html}")


if __name__ == "__main__":
    main()
