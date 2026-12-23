#!/usr/bin/env python3
"""Map the functions of one main.elf version onto another (1.0.0 -> 1.0.1) and classify them.

  python tools/vermap.py [--old orig/v100/main.elf] [--new orig/v101/main.elf] [--out DIR]
  python tools/vermap.py --csv-out FILE --diff-out data/version_diff.csv
  python tools/vermap.py --remap FILE [...]   # rewrite 1.0.0 addresses in these files to 1.0.1

Function bounds come from each ELF's .eh_frame FDEs (tools/funcindex.py, as in
data/functions.csv). Each function is reduced to its instruction words with every PC-relative field masked
(b/bl, b.cond, cb(n)z, tb(n)z, adr, adrp, ldr literal, and the :lo12: immediate of an add/ldr/str
whose base register comes from an adrp); the references those fields encode are kept apart.
Functions are paired by aligning the two FDE lists on that masked shape (difflib), then inside
each unaligned gap by equal shape, by order and by similarity; what stays unpaired is REMOVED/NEW.

Classes (old row -> new row):
  IDENTICAL     same masked words; every call/branch lands on the paired function (same offset)
                and every data reference reads equal bytes (rodata) or the same slot (.data/GOT,
                whose relocations are compared through the map)
  SHIFTED-DATA  same masked words and calls, but a referenced rodata item or .data slot changed
  CHANGED       the masked words differ, or a call/branch goes to another function
  REMOVED/NEW   no partner

Writes DIR/map.tsv (one row per old function, then NEW rows; CHANGED rows carry a summary: insn
counts, new/dropped calls and strings), DIR/changed/<old address>.diff (the instructions of each
CHANGED pair, references shown by name), DIR/rodata.tsv (changed rodata regions with the strings in
them; switch tables of offsets relative to themselves that only moved are left out) and DIR/data.tsv
(.data slots whose relocation or bytes changed). --csv-out writes the new version's functions.csv:
names and qualities carried over for IDENTICAL/SHIFTED-DATA rows, CHANGED rows U (L stays L). Don't
write it over data/functions.csv: the functions that changed would no longer count as matching.
--diff-out writes data/version_diff.csv (tools/vershift.py): the shift ranges and the CHANGED rows.
--remap rewrites every 0x71xxxxxxxx token of the given text files in place (so run it only once on a
file): .text addresses through the function map (function start + offset), .rodata through the rodata
map, .data/.bss unchanged.
Only reads the two ELFs and the old functions.csv (names, qualities). 1.0.0 -> 1.0.1 takes ~15 s.
"""
import argparse
import bisect
import collections
import csv
import difflib
import hashlib
import os
import re
import struct
import sys

from elftools.elf.elffile import ELFFile
from elftools.elf.relocation import RelocationSection

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import funcindex  # noqa: E402
from paths import ROOT, shared  # noqa: E402

BASE = 0x7100000000
CSV_100 = os.path.join(ROOT, "data", "functions_100.csv")
CSV_PATH = CSV_100 if os.path.exists(CSV_100) else os.path.join(ROOT, "data", "functions.csv")


def sext(v, bits):
    return v - (1 << bits) if v & (1 << (bits - 1)) else v


class Image:
    def __init__(self, path):
        self.path = path
        f = open(path, "rb")
        e = ELFFile(f)
        self.sec = {s.name: (s["sh_addr"], s["sh_size"]) for s in e.iter_sections() if s.name}
        self.text = e.get_section_by_name(".text").data()
        self.rodata = e.get_section_by_name(".rodata").data()
        self.data = e.get_section_by_name(".data").data()
        self.ro0 = self.sec[".rodata"][0]
        self.da0 = self.sec[".data"][0]
        self.bss = self.sec[".bss"]
        self.funcs = funcindex.functions(path)          # [(addr, size)], sorted
        self.starts = [a for a, _ in self.funcs]
        self.rel = {}                                    # offset -> ("addr", addend) | ("sym", name)
        dynsym = e.get_section_by_name(".dynsym")
        for sec in e.iter_sections():
            if not isinstance(sec, RelocationSection):
                continue
            for r in sec.iter_relocations():
                t = r["r_info_type"]
                if t == 1027:
                    self.rel[r["r_offset"]] = ("addr", r["r_addend"])
                elif t in (257, 1025, 1026):
                    self.rel[r["r_offset"]] = ("sym", dynsym.get_symbol(r["r_info_sym"]).name)
        self.dynfunc = {}
        for s in dynsym.iter_symbols():
            if s["st_info"]["type"] == "STT_FUNC" and s["st_shndx"] != "SHN_UNDEF" and s["st_value"]:
                self.dynfunc[s["st_value"]] = s.name
        # PLT stubs: adrp x16; ldr x17, [x16, #slot]; add x16; br x17
        self.plt = {}
        w = struct.unpack_from(f"<{len(self.text) // 4}I", self.text)
        self.words = w
        for i in range(len(w) - 3):
            if w[i + 3] == 0xD61F0220 and (w[i] & 0x9F00001F) == 0x90000010 and (w[i + 1] & 0xFFC003FF) == 0xF9400211:
                imm = (((w[i] >> 5) & 0x7FFFF) << 2) | ((w[i] >> 29) & 3)
                slot = ((i * 4) & ~0xFFF) + (sext(imm, 21) << 12) + ((w[i + 1] >> 10) & 0xFFF) * 8
                kind, val = self.rel.get(slot, (None, None))
                if kind == "sym":
                    self.plt[i * 4] = val

    def func_at(self, addr):
        i = bisect.bisect_right(self.starts, addr) - 1
        if i >= 0 and addr < self.funcs[i][0] + self.funcs[i][1]:
            return i
        return None

    def region(self, a):
        if a < len(self.text):
            return "text"
        if self.ro0 <= a < self.ro0 + len(self.rodata):
            return "ro"
        if self.da0 <= a < self.da0 + len(self.data):
            return "data"
        if self.bss[0] <= a < self.bss[0] + self.bss[1]:
            return "bss"
        return "other"

    def ro_bytes(self, a, n):
        o = a - self.ro0
        return self.rodata[o:o + n]

    def cstring(self, a, limit=200):
        o = a - self.ro0
        end = self.rodata.find(b"\0", o, o + limit)
        if end < 0:
            return None
        s = self.rodata[o:end]
        if len(s) < 2 or any(c < 0x09 or (0x0D < c < 0x20) for c in s):
            return None
        try:
            return s.decode("utf-8")
        except UnicodeDecodeError:
            return None


def decode(img, start, size):
    """-> (masked words, refs): refs[k] = None | ('T', target) | ('A', address)."""
    w = img.words[start // 4:(start + size) // 4]
    masked, refs = [], []
    pages = {}
    end = start + size
    for k, x in enumerate(w):
        pc = start + 4 * k
        ref, m = None, x
        if (x & 0x7C000000) == 0x14000000:                       # b / bl
            t = pc + sext(x & 0x3FFFFFF, 26) * 4
            if not (start <= t < end) or (x & 0x80000000):
                m, ref = x & 0xFC000000, ("T", t)
        elif (x & 0x9F000000) == 0x90000000:                     # adrp
            imm = (((x >> 5) & 0x7FFFF) << 2) | ((x >> 29) & 3)
            pages[x & 31] = (pc & ~0xFFF) + (sext(imm, 21) << 12)
            masked.append(x & ~0x60FFFFE0)
            refs.append(None)
            continue
        elif (x & 0x9F000000) == 0x10000000:                     # adr
            imm = (((x >> 5) & 0x7FFFF) << 2) | ((x >> 29) & 3)
            t = pc + sext(imm, 21)
            if not (start <= t < end):
                m, ref = x & ~0x60FFFFE0, ("A", t)
        elif (x & 0x3B000000) == 0x18000000:                     # ldr literal
            m, ref = x & ~0x00FFFFE0, ("A", pc + sext((x >> 5) & 0x7FFFF, 19) * 4)
        elif (x & 0x7F800000) == 0x11000000 and ((x >> 5) & 31) in pages:   # add (imm, no shift)
            ref = ("A", pages[(x >> 5) & 31] + ((x >> 10) & 0xFFF))
            m = x & ~0x003FFC00
        elif (x & 0x3B000000) == 0x39000000 and ((x >> 5) & 31) in pages:   # ldr/str unsigned imm
            scale = x >> 30
            if (x >> 26) & 1 and (x >> 23) & 1 and scale == 0:
                scale = 4
            ref = ("A", pages[(x >> 5) & 31] + ((x >> 10) & 0xFFF) * (1 << scale))
            m = x & ~0x003FFC00
        # what the instruction writes
        is_branch = (x & 0x1C000000) == 0x14000000
        is_store = (x & 0x0A000000) == 0x08000000 and not (x >> 22) & 1
        if not is_branch and not is_store:
            pages.pop(x & 31, None)
            if (x & 0x3A000000) == 0x28000000:                   # ldp: second register
                pages.pop((x >> 10) & 31, None)
        masked.append(m)
        refs.append(ref)
    return masked, refs


def shape(masked):
    return hashlib.blake2b(struct.pack(f"<{len(masked)}I", *masked), digest_size=12).digest()


# ------------------------------------------------------------------ pairing

def pair_functions(old, new, oshape, nshape, omask, nmask):
    oi = [oshape[i] for i in range(len(old.funcs))]
    ni = [nshape[j] for j in range(len(new.funcs))]
    sm = difflib.SequenceMatcher(None, oi, ni, autojunk=False)
    pairs = {}
    gaps = []
    for tag, i1, i2, j1, j2 in sm.get_opcodes():
        if tag == "equal":
            for k in range(i2 - i1):
                pairs[i1 + k] = j1 + k
        else:
            gaps.append((list(range(i1, i2)), list(range(j1, j2))))
    loose_o, loose_n = [], []
    for os_, ns in gaps:
        # equal shape inside the gap (moved within it)
        byshape = collections.defaultdict(list)
        for j in ns:
            byshape[nshape[j]].append(j)
        rest_o = []
        used = set()
        for i in os_:
            c = [j for j in byshape.get(oshape[i], []) if j not in used]
            if c:
                pairs[i] = c[0]
                used.add(c[0])
            else:
                rest_o.append(i)
        rest_n = [j for j in ns if j not in used]
        if len(rest_o) == len(rest_n):
            for i, j in zip(rest_o, rest_n):
                pairs[i] = j
            continue
        # greedy by similarity
        cand = []
        for i in rest_o:
            for j in rest_n:
                r = difflib.SequenceMatcher(None, omask[i], nmask[j], autojunk=False).ratio()
                cand.append((r, i, j))
        cand.sort(reverse=True)
        uo, un = set(), set()
        for r, i, j in cand:
            if r < 0.5 or i in uo or j in un:
                continue
            pairs[i] = j
            uo.add(i)
            un.add(j)
        loose_o += [i for i in rest_o if i not in uo]
        loose_n += [j for j in rest_n if j not in un]
    # moved across gaps: unique equal shape
    nby = collections.defaultdict(list)
    for j in loose_n:
        nby[nshape[j]].append(j)
    for i in list(loose_o):
        c = nby.get(oshape[i])
        if c and len(c) == 1:
            pairs[i] = c.pop()
            loose_o.remove(i)
            loose_n.remove(pairs[i])
    return pairs, loose_o, loose_n


# ------------------------------------------------------------------ address maps

class Maps:
    def __init__(self, old, new, pairs):
        self.old, self.new = old, new
        self.fmap = {old.funcs[i][0]: new.funcs[j][0] for i, j in pairs.items()}
        self.pairs = pairs
        self.oplt_rev = {v: k for k, v in old.plt.items()}
        self.nplt_by_name = {v: k for k, v in new.plt.items()}
        self.ro_pairs = collections.defaultdict(collections.Counter)

    def text(self, a):
        o = self.old
        i = o.func_at(a)
        if i is not None and i in self.pairs:
            j = self.pairs[i]
            return self.new.funcs[j][0] + (a - o.funcs[i][0])
        if a in o.plt:
            return self.nplt_by_name.get(o.plt[a])
        # outside any FDE: use the nearest preceding paired function's delta
        k = bisect.bisect_right(o.starts, a) - 1
        while k >= 0 and k not in self.pairs:
            k -= 1
        if k < 0:
            return a
        return a + self.new.funcs[self.pairs[k]][0] - o.funcs[k][0]

    def add_ro(self, a, b):
        self.ro_pairs[a][b] += 1

    def finish_ro(self):
        self.ro_old = sorted(self.ro_pairs)
        self.ro_new = [self.ro_pairs[a].most_common(1)[0][0] for a in self.ro_old]

    def ro(self, a):
        k = bisect.bisect_left(self.ro_old, a)
        if k < len(self.ro_old) and self.ro_old[k] == a:
            return self.ro_new[k]
        cands = []
        if k > 0:
            cands.append(self.ro_new[k - 1] - self.ro_old[k - 1])
        if k < len(self.ro_old):
            cands.append(self.ro_new[k] - self.ro_old[k])
        if not cands:
            return a
        if len(set(cands)) == 1:
            return a + cands[0]
        for d in cands:
            if self.old.ro_bytes(a, 16) == self.new.ro_bytes(a + d, 16):
                return a + d
        return a + cands[0]

    def item_len(self, a):
        """Bytes up to the next rodata address any old function or relocation refers to."""
        k = bisect.bisect_right(self.ro_bounds, a)
        nxt = self.ro_bounds[k] if k < len(self.ro_bounds) else a + 16
        return max(1, min(nxt - a, 256))

    def rel_equal(self, oslot, nslot):
        """Compare the relocations at a .data slot through the map."""
        ro, rn = self.old.rel.get(oslot), self.new.rel.get(nslot)
        if ro is None or rn is None:
            return ro is None and rn is None
        if ro[0] != rn[0]:
            return False
        if ro[0] == "sym":
            return ro[1] == rn[1]
        a, b = ro[1], rn[1]
        reg = self.old.region(a)
        if reg == "text":
            return self.text(a) == b
        if reg == "ro":
            return self.same_ro(a, b)
        return a == b

    def same_ro(self, a, b):
        """Does old rodata item a hold the same thing as new item b?"""
        o, n = self.old, self.new
        s = o.cstring(a)
        if s is not None:
            return s == n.cstring(b)
        k = self.item_len(a)
        if o.ro_bytes(a, k) == n.ro_bytes(b, k):
            return True
        return self.same_reltable(a, b, k)

    def same_reltable(self, a, b, k):
        """A table of int32 offsets relative to its own start (switch lookup tables of strings,
        relative jump tables): equal when every entry lands on the same thing."""
        o, n = self.old, self.new
        if a & 3 or k < 4:
            return False
        ob, nb = o.ro_bytes(a, k // 4 * 4), n.ro_bytes(b, k // 4 * 4)
        if len(ob) != len(nb):
            return False
        for (eo,), (en,) in zip(struct.iter_unpack("<i", ob), struct.iter_unpack("<i", nb)):
            to, tn = a + eo, b + en
            r = o.region(to)
            if r == "text":
                if self.text(to) != tn:
                    return False
            elif r == "ro":
                so = o.cstring(to)
                if so is not None:
                    if so != n.cstring(tn):
                        return False
                elif o.ro_bytes(to, 8) != n.ro_bytes(tn, 8):
                    return False
            else:
                return False
        return True


# ------------------------------------------------------------------ main

def load_rows(path):
    rows = {}
    with open(path, newline="") as f:
        for r in csv.DictReader(f):
            rows[int(r["Address"], 16) - BASE] = r
    return rows


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--old", default=shared("orig", "v100", "main.elf"))
    ap.add_argument("--new", default=shared("orig", "v101", "main.elf"))
    ap.add_argument("--csv", default=CSV_PATH, help="the old version's functions.csv (names, qualities)")
    ap.add_argument("--out", default=os.path.join(ROOT, "build", "vermap"))
    ap.add_argument("--csv-out", help="also write a functions.csv for the new version (names/qualities carried over "
                                      "for IDENTICAL/SHIFTED-DATA rows; CHANGED rows become U, NEW rows unnamed U)")
    ap.add_argument("--diff-out", help="also write the shift ranges and CHANGED rows (data/version_diff.csv)")
    ap.add_argument("--remap", nargs="+", metavar="FILE", help="rewrite 1.0.0 addresses in these files to 1.0.1")
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)

    old, new = Image(a.old), Image(a.new)
    rows = load_rows(a.csv)
    print(f"old {len(old.funcs)} functions, new {len(new.funcs)}", file=sys.stderr)
    odec = [decode(old, s, n) for s, n in old.funcs]
    ndec = [decode(new, s, n) for s, n in new.funcs]
    oshape = [shape(m) for m, _ in odec]
    nshape = [shape(m) for m, _ in ndec]
    pairs, rem, add = pair_functions(old, new, oshape, nshape,
                                     [m for m, _ in odec], [m for m, _ in ndec])
    print(f"paired {len(pairs)}, removed {len(rem)}, new {len(add)}", file=sys.stderr)
    maps = Maps(old, new, pairs)

    # rodata anchors: relocations (same slot) and references of same-shape pairs
    for off, r in old.rel.items():
        rn = new.rel.get(off)
        if r[0] == "addr" and rn and rn[0] == "addr" and old.region(r[1]) == "ro" and new.region(rn[1]) == "ro":
            maps.add_ro(r[1], rn[1])
    for i, j in pairs.items():
        if oshape[i] != nshape[j]:
            continue
        for x, y in zip(odec[i][1], ndec[j][1]):
            if x and y and old.region(x[1]) == "ro" and new.region(y[1]) == "ro":
                maps.add_ro(x[1], y[1])
    maps.finish_ro()
    bounds = {r[1] for r in old.rel.values() if r[0] == "addr" and old.region(r[1]) == "ro"}
    for _, refs in odec:
        bounds.update(x[1] for x in refs if x and old.region(x[1]) == "ro")
    maps.ro_bounds = sorted(bounds)

    # classify
    out = []
    for i, (s, n) in enumerate(old.funcs):
        r = rows.get(s, {})
        q, name = r.get("Quality", "?"), r.get("Name", "")
        if i not in pairs:
            out.append((s, None, q, n, None, "REMOVED", name, ""))
            continue
        j = pairs[i]
        ns, nn = new.funcs[j]
        om, orf = odec[i]
        nm, nrf = ndec[j]
        notes = []
        cls = "IDENTICAL"
        if om != nm:
            cls = "CHANGED"
        else:
            for x, y in zip(orf, nrf):
                if (x is None) != (y is None):
                    cls = "CHANGED"
                    notes.append("ref kind")
                    break
                if x is None:
                    continue
                ra = old.region(x[1])
                if ra == "text":
                    if maps.text(x[1]) != y[1]:
                        cls = "CHANGED"
                        notes.append(f"target {x[1] + BASE:#x}->{y[1] + BASE:#x}")
                elif ra == "ro":
                    if not maps.same_ro(x[1], y[1]):
                        if cls == "IDENTICAL":
                            cls = "SHIFTED-DATA"
                        so, sn = old.cstring(x[1]), new.cstring(y[1])
                        notes.append(f"ro {x[1] + BASE:#x}" + (f" {so!r}->{sn!r}" if so or sn else ""))
                elif ra == "data":
                    slot = x[1] & ~7
                    if y[1] != x[1]:
                        if cls == "IDENTICAL":
                            cls = "SHIFTED-DATA"
                        notes.append(f"data {x[1] + BASE:#x}->{y[1] + BASE:#x}")
                    elif slot in old.rel or slot in new.rel:
                        if not maps.rel_equal(slot, slot):
                            if cls == "IDENTICAL":
                                cls = "SHIFTED-DATA"
                            notes.append(f"slot {slot + BASE:#x}")
                elif x[1] != y[1]:
                    if cls == "IDENTICAL":
                        cls = "SHIFTED-DATA"
                    notes.append(f"{ra} {x[1] + BASE:#x}->{y[1] + BASE:#x}")
        if cls == "CHANGED":
            notes.insert(0, describe(old, new, maps, rows, i, j, odec[i], ndec[j], os.path.join(a.out, "changed")))
        out.append((s, ns, q, n, nn, cls, name, "; ".join(dict.fromkeys(notes))))
    for j in add:
        ns, nn = new.funcs[j]
        out.append((None, ns, "", None, nn, "NEW", new.dynfunc.get(ns, ""), ""))

    with open(os.path.join(a.out, "map.tsv"), "w", encoding="utf-8") as f:
        f.write("old\tnew\tquality\tsize_old\tsize_new\tclass\tname\tnotes\n")
        for s, ns, q, n, nn, cls, name, notes in out:
            f.write("\t".join([f"{s + BASE:#x}" if s is not None else "", f"{ns + BASE:#x}" if ns is not None else "",
                               q, str(n or ""), str(nn or ""), cls, name, notes]) + "\n")

    rodata_diff(old, new, maps, os.path.join(a.out, "rodata.tsv"))
    data_diff(old, new, maps, os.path.join(a.out, "data.tsv"))

    if a.csv_out:
        with open(a.csv_out, "w", newline="") as f:
            w = csv.writer(f, lineterminator="\n")
            w.writerow(["Address", "Quality", "Size", "Name"])
            for s, ns, q, n, nn, cls, name, notes in sorted(out, key=lambda t: t[1] if t[1] is not None else -1):
                if ns is None:
                    continue
                qq = q if cls in ("IDENTICAL", "SHIFTED-DATA") else ("L" if q == "L" else "U")
                w.writerow([f"{ns + BASE:#012x}", qq, nn, name])

    if a.diff_out:
        with open(a.diff_out, "w", newline="") as f:
            w = csv.writer(f, lineterminator="\n")
            w.writerow(["Kind", "Old", "New", "OldEnd", "SizeOld", "SizeNew", "Quality100", "Name"])
            segs = []
            for s, ns, q, n, nn, cls, name, notes in sorted((t for t in out if t[0] is not None and t[1] is not None),
                                                           key=lambda t: t[0]):
                if segs and segs[-1][2] == ns - s:
                    segs[-1][1] = s
                else:
                    segs.append([s, s, ns - s])
            for s, e, d in segs:
                w.writerow(["shift", f"{s + BASE:#012x}", f"{s + d + BASE:#012x}", f"{e + BASE:#012x}", "", "", "", ""])
            for s, ns, q, n, nn, cls, name, notes in out:
                if cls not in ("IDENTICAL", "SHIFTED-DATA"):
                    w.writerow([cls.lower(), f"{s + BASE:#012x}" if s is not None else "",
                                f"{ns + BASE:#012x}" if ns is not None else "", "", n or "", nn or "", q, name])

    if a.remap:
        def sub(m):
            v = int(m.group(0), 16) - BASE
            reg = old.region(v)
            t = maps.text(v) if reg == "text" else maps.ro(v) if reg == "ro" else v
            if v == len(old.text):          # the end of .text (data/units.csv)
                t = len(new.text)
            if t is None:
                t = v
            return f"{t + BASE:#x}" if len(m.group(0)) == len(f"{v + BASE:#x}") else f"{t + BASE:#0{len(m.group(0))}x}"
        for path in a.remap:
            text = open(path, encoding="utf-8", newline="").read()
            new_text, k = re.subn(r"0x71[0-9a-fA-F]{8}\b", sub, text)
            changed = sum(1 for x, y in zip(re.findall(r"0x71[0-9a-fA-F]{8}\b", text),
                                            re.findall(r"0x71[0-9a-fA-F]{8}\b", new_text)) if x.lower() != y.lower())
            with open(path, "w", encoding="utf-8", newline="") as f:
                f.write(new_text)
            print(f"remap {path}: {changed} of {k} addresses changed", file=sys.stderr)

    c = collections.Counter(t[5] for t in out)
    print(" ".join(f"{k} {v}" for k, v in sorted(c.items())))


def render(img, start, size, dec, namer):
    """Instructions as text, PC-relative operands replaced by what they refer to."""
    from capstone import CS_ARCH_ARM64, CS_MODE_ARM, Cs
    md = Cs(CS_ARCH_ARM64, CS_MODE_ARM)
    masked, refs = dec
    lines = []
    for k, ins in enumerate(md.disasm(img.text[start:start + size], start)):
        ref = refs[k]
        op = ins.op_str
        if ins.mnemonic == "adrp":
            op = op.split(",")[0] + ", PAGE"
        elif ref is not None:
            what = namer(ref)
            if ins.mnemonic in ("b", "bl"):
                op = what
            else:
                op = re.sub(r"#0x[0-9a-f]+$", what, op) if ins.mnemonic != "adr" else op.split(",")[0] + ", " + what
        elif ins.mnemonic.startswith(("b.", "cb", "tb")) or ins.mnemonic in ("b", "bl", "adr"):   # local target
            op = re.sub(r"#0x[0-9a-f]+$", "L", op)
        lines.append(f"{ins.mnemonic} {op}")
    return lines


def describe(old, new, maps, rows, i, j, od, nd, outdir):
    """One-line summary of a CHANGED pair; the full diff goes to outdir/<old address>.diff."""
    inv = {v: k for k, v in maps.fmap.items()}

    def fname(oaddr):
        r = rows.get(oaddr)
        return (r and r["Name"]) or f"sub_{oaddr + BASE:x}"

    def namer_for(img, is_new):
        def namer(ref):
            t = ref[1]
            reg = img.region(t)
            if reg == "text":
                if t in img.plt:
                    return img.plt[t]
                fi = img.func_at(t)
                if fi is None:
                    return f"text_{t + BASE:x}"
                fs = img.funcs[fi][0]
                oa = inv.get(fs) if is_new else fs
                nm = fname(oa) if oa is not None else f"new_{fs + BASE:x}"
                return nm + (f"+{t - fs:#x}" if t != fs else "")
            if reg == "ro":
                st = img.cstring(t)
                return repr(st) if st is not None else "ro_const"
            if reg == "data" and t in img.rel and img.rel[t][0] == "sym":
                return "got:" + img.rel[t][1]
            return f"{reg}_{t + BASE:x}"
        return namer
    os_, on = old.funcs[i]
    ns_, nn = new.funcs[j]
    a_ = render(old, os_, on, od, namer_for(old, False))
    b_ = render(new, ns_, nn, nd, namer_for(new, True))
    sm = difflib.SequenceMatcher(None, a_, b_, autojunk=False)
    ins = dele = rep = 0
    for tag, i1, i2, j1, j2 in sm.get_opcodes():
        if tag == "insert":
            ins += j2 - j1
        elif tag == "delete":
            dele += i2 - i1
        elif tag == "replace":
            rep += max(i2 - i1, j2 - j1)
    ca = collections.Counter(x.split(" ", 1)[1] for x in a_ if x.startswith("bl "))
    cb = collections.Counter(x.split(" ", 1)[1] for x in b_ if x.startswith("bl "))
    sa = collections.Counter(m for x in a_ for m in re.findall(r"'[^']*'", x))
    sb = collections.Counter(m for x in b_ for m in re.findall(r"'[^']*'", x))
    parts = [f"{len(a_)}->{len(b_)} insns (+{ins} -{dele} ~{rep})"]
    if cb - ca:
        parts.append("new calls " + ", ".join(sorted(cb - ca)))
    if ca - cb:
        parts.append("dropped calls " + ", ".join(sorted(ca - cb)))
    if sb - sa:
        parts.append("new strings " + ", ".join(sorted(sb - sa)))
    if sa - sb:
        parts.append("dropped strings " + ", ".join(sorted(sa - sb)))
    os.makedirs(outdir, exist_ok=True)
    with open(os.path.join(outdir, f"{os_ + BASE:x}.diff"), "w", encoding="utf-8") as f:
        f.write(f"# {fname(os_)}\n# old {os_ + BASE:#x} ({on} bytes) -> new {ns_ + BASE:#x} ({nn} bytes)\n")
        f.writelines(x + "\n" for x in difflib.unified_diff(a_, b_, "1.0.0", "1.0.1", n=4, lineterm=""))
    return "; ".join(parts)


def rodata_diff(old, new, maps, path):
    """Walk rodata between anchors; report ranges whose bytes don't line up."""
    regions = []
    ao, an = maps.ro_old, maps.ro_new
    # keep a monotonic chain of anchors
    chain = []
    for x, y in zip(ao, an):
        if not chain or (y > chain[-1][1] and x > chain[-1][0]):
            chain.append((x, y))
    # the program's own rodata: after the dynamic tables, before .eh_frame_hdr/.eh_frame
    def span(img):
        lo = max(img.sec[k][0] + img.sec[k][1] for k in (".rela.dyn", ".rela.plt", ".dynsym", ".dynstr"))
        return lo, img.sec[".eh_frame_hdr"][0]
    (olo, ohi), (nlo, nhi) = span(old), span(new)
    chain = [(olo, nlo)] + [c for c in chain if olo < c[0] < ohi] + [(ohi, nhi)]
    ob, nb = old.rodata, new.rodata
    explained = 0
    for (x0, y0), (x1, y1) in zip(chain, chain[1:]):
        lo, ln = x1 - x0, y1 - y0
        a_, b_ = ob[x0 - old.ro0:x1 - old.ro0], nb[y0 - new.ro0:y1 - new.ro0]
        if a_ == b_:
            continue
        # common prefix / suffix
        p = 0
        m = min(lo, ln)
        while p < m and a_[p] == b_[p]:
            p += 1
        q = 0
        while q < m - p and a_[lo - 1 - q] == b_[ln - 1 - q]:
            q += 1
        if lo == ln and maps.same_reltable(x0, y0, lo):
            explained += 1
            continue
        regions.append((x0 + p, lo - p - q, y0 + p, ln - p - q))
    with open(path, "w", encoding="utf-8") as f:
        f.write("old\tlen_old\tnew\tlen_new\told_text\tnew_text\n")
        for xo, lo, xn, ln in regions:
            def txt(img, a, n):
                # the region widened to whole NUL-terminated strings around it
                o = a - img.ro0
                b = max(img.rodata.rfind(b"\0", max(0, o - 200), o) + 1, o - 200)
                e = img.rodata.find(b"\0", o + n, o + n + 200)
                s = img.rodata[b:e if e >= 0 else o + n]
                return s[:300].decode("utf-8", "replace").replace("\t", " ").replace("\n", "\\n").replace("\0", "|")
            f.write(f"{xo + BASE:#x}\t{lo}\t{xn + BASE:#x}\t{ln}\t{txt(old, xo, lo)}\t{txt(new, xn, ln)}\n")
    print(f"rodata: {len(regions)} changed regions ({explained} relative tables only re-based)", file=sys.stderr)


def data_diff(old, new, maps, path):
    bad = []
    for off in sorted(set(old.rel) | set(new.rel)):
        if old.region(off) != "data":
            continue
        if not maps.rel_equal(off, off):
            bad.append((off, old.rel.get(off), new.rel.get(off)))
    relslots = set()
    for off in set(old.rel) | set(new.rel):
        if old.region(off) == "data":
            relslots.update(range(off, off + 8))
    raw = []
    od, nd = old.data, new.data
    k = 0
    while k < len(od):
        if od[k] != nd[k] and old.da0 + k not in relslots:
            e = k
            while e < len(od) and od[e] != nd[e]:
                e += 1
            raw.append((old.da0 + k, e - k))
            k = e
        else:
            k += 1
    with open(path, "w", encoding="utf-8") as f:
        f.write("kind\taddr\told\tnew\n")
        for off, ro, rn in bad:
            fmt = lambda r: "" if r is None else (r[1] if r[0] == "sym" else f"{r[1] + BASE:#x}")  # noqa: E731
            f.write(f"reloc\t{off + BASE:#x}\t{fmt(ro)}\t{fmt(rn)}\n")
        for a_, n in raw:
            f.write(f"bytes\t{a_ + BASE:#x}\t{od[a_ - old.da0:a_ - old.da0 + n].hex()}\t{nd[a_ - old.da0:a_ - old.da0 + n].hex()}\n")
    print(f"data: {len(bad)} relocated slots differ, {len(raw)} raw byte runs differ", file=sys.stderr)


if __name__ == "__main__":
    main()
