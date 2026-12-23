#!/usr/bin/env python3
"""Refresh the README badges, the progress table and docs/progress.svg from data/functions.csv.

  python tools/update_readme.py
"""
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import progress_map  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
README = os.path.join(ROOT, "README.md")


def floor2(value):
    """Two decimals, rounded down, so that 100.00 means all of it."""
    return int(value * 100 + 1e-9) / 100


def badge(label, value):
    return f"https://img.shields.io/badge/{label}-{floor2(value):.2f}%25-blue"


def pct(a, b):
    return floor2(100 * a / b) if b else 0.0


def main():
    p = progress_map.payload()
    with open(os.path.join(ROOT, "docs", "progress.svg"), "w", encoding="utf-8", newline="\n") as f:
        f.write(progress_map.render_svg(p))
    o = p["overall"]
    code, funcs, named = pct(o["o"], o["bytes"]), pct(o["fo"], o["fn"]), pct(o["named"], o["fn"])

    lines = [
        "| Measure | Value |",
        "|---|---|",
        f"| **Code matching** (by code size) | **{code:.2f}%** ({o['o']:,} / {o['bytes']:,} bytes) |",
        f"| Functions matching | {o['fo']:,} / {o['fn']:,} ({funcs:.2f}%) |",
    ]
    left = o["fn"] - o["fo"]
    if left:
        lines.append(f"| Functions left to match | {left:,} |")
    lines += [
        f"| Functions named | {o['named']:,} / {o['fn']:,} ({named:.2f}%) |",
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
