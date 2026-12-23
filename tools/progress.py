#!/usr/bin/env python3
"""Byte-weighted progress from data/functions.csv.

  python tools/progress.py [--json]

Code bytes are the main measure: many functions are tiny, so a count of functions says less.
"""
import argparse
import csv
import json
import os

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LABELS = {"O": "matching", "m": "minor non-match", "M": "major non-match (equivalent)",
          "U": "not matching", "L": "library (not counted)"}


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--json", action="store_true", help="print the figures as JSON")
    a = ap.parse_args()
    with open(os.path.join(ROOT, "data", "functions.csv"), newline="") as f:
        rows = list(csv.reader(f))[1:]
    n, b = {}, {}
    for _, q, size, _ in rows:
        n[q] = n.get(q, 0) + 1
        b[q] = b.get(q, 0) + int(size)
    total_b = sum(v for k, v in b.items() if k != "L")
    total_n = sum(v for k, v in n.items() if k != "L")
    out = {"code_bytes": total_b, "functions": total_n,
           "by_quality": {k: {"functions": n.get(k, 0), "bytes": b.get(k, 0)} for k in LABELS}}
    if a.json:
        print(json.dumps(out, indent=1))
        return
    print(f"{'':32s} {'bytes':>10s} {'% bytes':>8s} {'functions':>10s} {'% funcs':>8s}")
    for k, label in LABELS.items():
        bb, nn = b.get(k, 0), n.get(k, 0)
        pb = f"{100 * bb / total_b:7.3f}%" if k != "L" else ""
        pn = f"{100 * nn / total_n:7.3f}%" if k != "L" else ""
        print(f"{k} {label:30s} {bb:10d} {pb:>8s} {nn:10d} {pn:>8s}")
    print(f"{'total (excluding L)':32s} {total_b:10d} {'':8s} {total_n:10d}")


if __name__ == "__main__":
    main()
