#!/usr/bin/env python3
"""Translate function addresses between main 1.0.0 and 1.0.1 (data/version_diff.csv).

  python tools/vershift.py to101 0x7100461150 [...]   # 1.0.0 -> 1.0.1 (function starts)
  python tools/vershift.py to100 0x7100461360 [...]   # 1.0.1 -> 1.0.0

data/functions.csv holds the 1.0.1 addresses, data/functions_100.csv the 1.0.0 ones. Both versions have the
same functions (tools/vermap.py), but from 0x71002a72dc on nearly all lie 0x20c to 0x9f8 bytes later in 1.0.1.
data/version_diff.csv holds
  shift rows:   Old..OldEnd (1.0.0 function starts) move by New - Old
  changed rows: the 11 functions whose code differs (1.0.0 quality, sizes, name)
"""
import argparse
import bisect
import csv
import io
import os

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DIFF = os.path.join(ROOT, "data", "version_diff.csv")
CSV100 = "data/functions_100.csv"


def _rows(text):
    rows = list(csv.reader(io.StringIO(text)))
    return rows[0], rows[1:]


class Shift:
    def __init__(self, diff_text=None, starts100=None):
        if diff_text is None:
            diff_text = open(DIFF, encoding="utf-8").read()
        self.segs, self.changed = [], {}
        for r in csv.DictReader(io.StringIO(diff_text)):
            o, n = int(r["Old"], 16), int(r["New"], 16)
            if r["Kind"] == "shift":
                self.segs.append((o, int(r["OldEnd"], 16), n - o))
            elif r["Kind"] == "changed":
                self.changed[o] = r
        self.segs.sort()
        self.seg_starts = [s[0] for s in self.segs]
        self.changed_new = {int(r["New"], 16) for r in self.changed.values()}
        self.starts100 = starts100
        self._rev = None

    def to101(self, a):
        """1.0.0 address (a function start) -> 1.0.1, or None outside every shift range."""
        k = bisect.bisect_right(self.seg_starts, a) - 1
        if k < 0 or a > self.segs[k][1]:
            return None
        return a + self.segs[k][2]

    def to100(self, a):
        if self._rev is None:
            starts = self.starts100 if self.starts100 is not None else load_starts100()
            self._rev = {}
            for o in starts:
                n = self.to101(o)
                if n is not None:
                    self._rev[n] = o
        return self._rev.get(a)


def load_starts100(text=None):
    if text is None:
        text = open(os.path.join(ROOT, CSV100), encoding="utf-8").read()
    return [int(r[0], 16) for r in _rows(text)[1]]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("direction", choices=("to101", "to100"))
    ap.add_argument("addresses", nargs="+", metavar="ADDRESS", type=lambda x: int(x, 16))
    args = ap.parse_args()
    sh = Shift()
    for a in args.addresses:
        t = sh.to101(a) if args.direction == "to101" else sh.to100(a)
        print(f"{a:#x} -> {t:#x}" if t is not None else f"{a:#x} -> ?")


if __name__ == "__main__":
    main()
