#!/usr/bin/env python3
"""Translate function addresses between main 1.0.0 and 1.0.1 (data/version_diff.csv).

  python -I tools/vershift.py to101 0x7100461150 [...]   # 1.0.0 -> 1.0.1 (function starts)
  python -I tools/vershift.py to100 0x7100461360 [...]   # 1.0.1 -> 1.0.0
  python -I tools/vershift.py needs-remap <commit>       # exit 0: the commit edits 1.0.0-keyed functions.csv rows
  python -I tools/vershift.py remap-commit <commit>      # apply its functions.csv row changes to the 1.0.1 file
  python -I tools/vershift.py replay-switch <commit>     # the switch commit itself, onto a newer 1.0.0 HEAD

data/functions.csv is keyed by 1.0.1 addresses since the switch (data/functions_100.csv keeps the 1.0.0
ones). The two versions have the same functions (tools/vermap.py: 32,717 IDENTICAL, 11 CHANGED, none
removed or new); .text moved by +0x210..+0x9f0 from 0x71002a72dc on. data/version_diff.csv holds
  shift rows:   Old..OldEnd (1.0.0 function starts) move by New - Old
  changed rows: the 11 functions whose code differs (1.0.0 quality, sizes, name)

remap-commit is for commits made on a base older than the switch (no data/functions_100.csv in the
commit's parent): their row changes (quality, name) are applied by address translation to HEAD's
data/functions.csv and, untranslated, to HEAD's data/functions_100.csv (three-way per field: a field
HEAD changed since the commit's parent wins over nothing, O beats U, HEAD's name wins a name conflict).
A CHANGED function is not promoted in 1.0.1 (its 1.0.0 body does not match 1.0.1). Used by the lander
 and; it writes both files and stages them.

replay-switch is for the switch commit itself picked onto a HEAD that moved on (still 1.0.0-keyed): the
rows HEAD changed since the commit's parent are carried to their 1.0.1 rows (not the CHANGED functions'
quality), and data/functions_100.csv becomes HEAD's data/functions.csv.
"""
import bisect
import csv
import io
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DIFF = os.path.join(ROOT, "data", "version_diff.csv")
CSV101 = "data/functions.csv"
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


def git(*args, check=True):
    p = subprocess.run(["git", *args], capture_output=True, text=True, encoding="utf-8")
    if check and p.returncode:
        raise SystemExit(f"git {' '.join(args)}: {p.stderr.strip()}")
    return p


def show(rev, path):
    p = git("show", f"{rev}:{path}", check=False)
    return p.stdout if p.returncode == 0 else None


def needs_remap(c):
    if show("HEAD", CSV100) is None:          # HEAD is still 1.0.0-keyed
        return False
    if git("cat-file", "-e", f"{c}^:{CSV100}", check=False).returncode == 0:   # commit made after the switch
        return False
    return bool(git("diff", "--name-only", f"{c}^", c, "--", CSV101).stdout.strip())


def needs_switch_replay(c):
    """c is the switch commit (adds functions_100.csv) and HEAD is still 1.0.0-keyed."""
    return (show("HEAD", CSV100) is None and show(c, CSV100) is not None
            and git("cat-file", "-e", f"{c}^:{CSV100}", check=False).returncode != 0)


def replay_switch(c, log=sys.stderr):
    _, base = _rows(show(f"{c}^", CSV101))
    _, head = _rows(show("HEAD", CSV101))
    h101, mine = _rows(show(c, CSV101))
    head_text = show("HEAD", CSV101)
    sh = Shift(show(c, "data/version_diff.csv"), starts100=load_starts100(show(c, CSV100)))
    pb = {int(r[0], 16): r for r in base}
    ph = {int(r[0], 16): r for r in head}
    n = 0
    for r in mine:
        t = int(r[0], 16)
        a = sh.to100(t)
        b, h = pb.get(a), ph.get(a)
        if b is None or h is None or b == h:
            continue
        if t not in sh.changed_new:
            r[1] = merge_field(b[1], h[1], r[1], 1)
        r[3] = merge_field(b[3], h[3], r[3], 3)
        n += 1
    with open(CSV101, "w", newline="\n", encoding="utf-8") as f:
        w = csv.writer(f, lineterminator="\n")
        w.writerow(h101)
        w.writerows(mine)
    with open(CSV100, "w", newline="", encoding="utf-8") as f:
        f.write(head_text)
    git("add", CSV101, CSV100)
    print(f"vershift: replayed the switch {c[:9]} onto HEAD: {n} row(s) HEAD changed carried to 1.0.1", file=log)
    return n


def merge_field(base, head, theirs, field):
    """Three-way merge of one field: head = main's value, theirs = the commit's."""
    if theirs == base or theirs == head:
        return head
    if head == base:
        return theirs
    if field == 1 and "O" in (head, theirs):
        return "O"
    return head


def remap_commit(c, log=sys.stderr):
    base_h, base = _rows(show(f"{c}^", CSV101))
    _, mine = _rows(show(c, CSV101))
    h101, rows101 = _rows(show("HEAD", CSV101))
    h100, rows100 = _rows(show("HEAD", CSV100))
    sh = Shift(show("HEAD", "data/version_diff.csv"))
    pb = {int(r[0], 16): r for r in base}
    pm = {int(r[0], 16): r for r in mine}
    i101 = {int(r[0], 16): r for r in rows101}
    i100 = {int(r[0], 16): r for r in rows100}
    n = skipped = 0
    for a in sorted(set(pb) | set(pm)):
        b, m = pb.get(a), pm.get(a)
        if b == m:
            continue
        if b is None or m is None:
            print(f"vershift: {c[:9]} {'adds' if b is None else 'removes'} row {a:#x}: not carried over", file=log)
            skipped += 1
            continue
        r0 = i100.get(a)
        if r0 is not None:
            for f in (1, 3):
                r0[f] = merge_field(b[f], r0[f], m[f], f)
        t = sh.to101(a)
        r1 = i101.get(t) if t is not None else None
        if r1 is None:
            print(f"vershift: {c[:9]} row {a:#x} ({m[3]}): no 1.0.1 address, skipped", file=log)
            skipped += 1
            continue
        q = m[1]
        if a in sh.changed and q in "OmM" and b[1] != q:
            print(f"vershift: {c[:9]} {a:#x} -> {t:#x} {m[3]}: changed in 1.0.1, kept {r1[1]} there "
                  f"(1.0.0 row now {q})", file=log)
            q = b[1]
        r1[1] = merge_field(b[1], r1[1], q, 1)
        r1[3] = merge_field(b[3], r1[3], m[3], 3)
        if t != a:
            print(f"vershift: {c[:9]} {a:#x} -> {t:#x} {m[3] or '(unnamed)'} {b[1]}->{r1[1]}", file=log)
        n += 1
    for path, h, rows in ((CSV101, h101, rows101), (CSV100, h100, rows100)):
        with open(path, "w", newline="\n", encoding="utf-8") as f:
            w = csv.writer(f, lineterminator="\n")
            w.writerow(h)
            w.writerows(rows)
    git("add", CSV101, CSV100)
    print(f"vershift: {c[:9]} remapped {n} row change(s) to 1.0.1, {skipped} skipped", file=log)
    return n


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    cmd, args = sys.argv[1], sys.argv[2:]
    if cmd in ("to101", "to100"):
        sh = Shift()
        for x in args:
            a = int(x, 16)
            t = sh.to101(a) if cmd == "to101" else sh.to100(a)
            print(f"{a:#x} -> {t:#x}" if t is not None else f"{a:#x} -> ?")
    elif cmd == "needs-remap":
        sys.exit(0 if needs_remap(args[0]) else 1)
    elif cmd == "remap-commit":
        remap_commit(git("rev-parse", args[0]).stdout.strip())
    elif cmd == "needs-switch-replay":
        sys.exit(0 if needs_switch_replay(args[0]) else 1)
    elif cmd == "replay-switch":
        replay_switch(git("rev-parse", args[0]).stdout.strip())
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main()
