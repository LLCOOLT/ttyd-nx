#!/usr/bin/env python3
"""Refresh the README badges, the progress table and docs/progress.svg from data/functions.csv.

  python tools/update_readme.py
"""
import csv
import json
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import progress_map  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
README = os.path.join(ROOT, "README.md")


def badge(label, value):
    return f"https://img.shields.io/badge/{label}-{value:.2f}%25-blue"


def pct(a, b):
    return 100 * a / b if b else 0.0


def main():
    p = progress_map.payload()
    with open(os.path.join(ROOT, "docs", "progress.svg"), "w", encoding="utf-8", newline="\n") as f:
        f.write(progress_map.render_svg(p))
    o = p["overall"]
    code, funcs, named = pct(o["o"], o["bytes"]), pct(o["fo"], o["fn"]), pct(o["named"], o["fn"])

    drafted = []
    # build/drafts.json: written from `tools/check.py --similarity` on a build of the current tip.
    try:
        with open(os.path.join(ROOT, "build", "drafts.json"), encoding="utf-8") as f:
            drafted = json.load(f)
    except (OSError, ValueError):
        pass

    lines = [
        "| Measure | Value |",
        "|---|---|",
        f"| **Code matching** (by code size) | **{code:.2f}%** ({o['o']:,} / {o['bytes']:,} bytes) |",
        f"| Functions matching | {o['fo']:,} / {o['fn']:,} ({funcs:.2f}%) |",
        f"| Near-matches (`m`/`M`) | {o['fnear']:,} functions, {o['n']:,} bytes |",
    ]
    if drafted:
        # Score only rows that are still U today: a snapshot older than the last promotions would
        # otherwise count functions that match now (and, across a version switch, stale addresses).
        unmatched = set()
        with open(os.path.join(ROOT, "data", "functions.csv"), encoding="utf-8") as f:
            for row in csv.DictReader(f):
                if row["Quality"] == "U":
                    unmatched.add(row["Address"])
        drafted = [d for d in drafted if d["address"] in unmatched]
        close = sum(1 for d in drafted if d["similarity"] >= 0.9)
        lines.append(f"| Written, not matching yet | {len(drafted):,} functions ({close:,} with 90%+ of "
                     f"instructions equal) |")
        missing = len(unmatched) - len(drafted)
        if missing > 0:
            lines.append(f"| Not yet built by this project | {missing:,} functions |")
    lines += [
        f"| Functions named | {o['named']:,} / {o['fn']:,} ({named:.2f}%) |",
        f"| Library code, not counted (`L`) | {o['lib']:,} bytes |",
        "",
        "| Region | Code matching | Bytes | Functions matching | Named |",
        "|---|---|---|---|---|",
    ]
    for g in p["groups"]:
        lines.append(f"| {g['g']} | {pct(g['o'], g['s']):.2f}% | {g['o']:,} / {g['s']:,} | "
                     f"{g['fo']:,} / {g['fn']:,} | {g['named']:,} |")
    block = "\n".join(lines)

    with open(README, encoding="utf-8") as f:
        text = f.read()
    text = re.sub(r"(<!-- progress-start -->\n).*?(\n<!-- progress-end -->)",
                  lambda m: m.group(1) + block + m.group(2), text, flags=re.S)
    text = re.sub(r"^\[Code Progress\]: .*$", f"[Code Progress]: {badge('Code', code)}", text, flags=re.M)
    text = re.sub(r"^\[Functions Progress\]: .*$", f"[Functions Progress]: {badge('Functions', funcs)}", text, flags=re.M)
    text = re.sub(r"^\[Named Progress\]: .*$", f"[Named Progress]: {badge('Named', named)}", text, flags=re.M)
    with open(README, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
    print(f"README: code {code:.2f}%, functions {funcs:.2f}%, named {named:.2f}%")


if __name__ == "__main__":
    main()
