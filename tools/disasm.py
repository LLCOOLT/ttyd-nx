#!/usr/bin/env python3
"""Disassemble functions of the original main, with names from data/functions.csv.

  python tools/disasm.py <name|address> ...     disassemble the function(s)
  python tools/disasm.py --range START END      disassemble an address range

Branch and call targets are annotated with their function names; adrp/add and adrp/ldr pairs
are resolved to the address they form, with the C string found there (if any) and, for a GOT
slot, the symbol or address its dynamic relocation fills in. Lighter than tools/draft.py, which needs Ghidra.
"""
import argparse
import csv
import os
import struct
import sys

from capstone import CS_ARCH_ARM64, CS_MODE_ARM, Cs
from elftools.elf.elffile import ELFFile
from elftools.elf.relocation import RelocationSection

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from paths import MAIN_ELF, ROOT  # noqa: E402

BASE = 0x7100000000


def load_csv():
    rows = []
    with open(os.path.join(ROOT, "data", "functions.csv"), newline="") as f:
        for r in csv.DictReader(f):
            rows.append((int(r["Address"], 16) - BASE, int(r["Size"]), r["Name"], r["Quality"]))
    return rows


class Image:
    def __init__(self):
        self.f = open(MAIN_ELF, "rb")
        self.elf = ELFFile(self.f)
        self.segs = [(s["p_vaddr"], s["p_filesz"], s["p_offset"]) for s in self.elf.iter_segments()
                     if s["p_type"] == "PT_LOAD"]
        self.got = {}
        dynsym = self.elf.get_section_by_name(".dynsym")
        for sec in self.elf.iter_sections():
            if isinstance(sec, RelocationSection):
                for rel in sec.iter_relocations():
                    off = rel["r_offset"]
                    if rel["r_info_sym"] and dynsym is not None:
                        self.got[off] = dynsym.get_symbol(rel["r_info_sym"]).name
                    elif "r_addend" in rel.entry:
                        self.got[off] = rel["r_addend"]

    def read(self, addr, n):
        for va, sz, off in self.segs:
            if va <= addr < va + sz:
                self.f.seek(off + addr - va)
                return self.f.read(min(n, va + sz - addr))
        return b""

    def cstr(self, addr):
        b = self.read(addr, 200)
        end = b.find(b"\0")
        if end <= 0:
            return None
        s = b[:end]
        if all(32 <= c < 127 or c in (9, 10) for c in s):
            return s.decode()
        try:
            t = s.decode("utf-8")
            return t if t.isprintable() else None
        except UnicodeDecodeError:
            return None


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("targets", nargs="*", metavar="name|address")
    ap.add_argument("--range", nargs=2, metavar=("START", "END"), help="disassemble this address range")
    a = ap.parse_args()
    if not a.targets and not a.range:
        ap.error("give a function or --range")
    rows = load_csv()
    by_addr = {r[0]: r for r in rows}
    by_name = {}
    for r in rows:
        if r[2]:
            by_name.setdefault(r[2], []).append(r)
    img = Image()
    md = Cs(CS_ARCH_ARM64, CS_MODE_ARM)

    def label(t):
        r = by_addr.get(t)
        if r:
            return r[2] or f"FUN_{BASE + t:x}"
        return None

    jobs = []
    if a.range:
        s, e = (int(x, 16) - (BASE if int(x, 16) >= BASE else 0) for x in a.range)
        jobs.append((s, e - s, "range", ""))
    for t in a.targets:
        try:
            v = int(t, 16)
            v -= BASE if v >= BASE else 0
            r = by_addr.get(v)
            if not r:
                sys.exit(f"no function at {t}")
            jobs.append(r)
        except ValueError:
            if t not in by_name:
                sys.exit(f"no function named {t}")
            jobs.extend(by_name[t])
    for start, size, name, q in jobs:
        print(f"// {BASE + start:#x} size {size} [{q}] {name}")
        code = img.read(start, size)
        regs = {}
        for ins in md.disasm(code, start):
            note = ""
            ops = ins.op_str
            if ins.mnemonic in ("bl", "b") or ins.mnemonic.startswith("b."):
                try:
                    t = int(ops.split("#")[-1], 16)
                    lab = label(t)
                    if lab:
                        note = lab
                    elif start <= t < start + size:
                        note = f"+{t - start:#x}"
                except ValueError:
                    pass
            elif ins.mnemonic in ("cbz", "cbnz", "tbz", "tbnz"):
                t = int(ops.split("#")[-1], 16)
                note = f"+{t - start:#x}"
            elif ins.mnemonic == "adrp":
                rd = ops.split(",")[0]
                regs[rd] = int(ops.split("#")[-1], 16)
            elif ins.mnemonic in ("add", "ldr", "ldrb", "ldrh", "ldrsw", "str") and "#" in ops:
                parts = [p.strip() for p in ops.replace("[", "").replace("]", "").split(",")]
                if len(parts) >= 3 and parts[1] in regs:
                    try:
                        tgt = regs[parts[1]] + int(parts[2].lstrip("#"), 16)
                    except ValueError:
                        tgt = None
                    if tgt is not None:
                        if ins.mnemonic == "add":
                            regs[parts[0]] = tgt
                        note = f"{BASE + tgt:#x}"
                        lab = label(tgt)
                        if lab:
                            note += f" {lab}"
                        elif ins.mnemonic == "ldr" and tgt in img.got:
                            g = img.got[tgt]
                            if isinstance(g, int):
                                note += f" GOT->{BASE + g:#x}" + (f" {label(g)}" if label(g) else "")
                                s = img.cstr(g) if not label(g) else None
                                if s:
                                    note += f' "{s}"'
                            else:
                                note += f" GOT->{g}"
                        else:
                            s = img.cstr(tgt)
                            if s:
                                note += f' "{s}"'
                            elif ins.mnemonic == "ldr" and parts[0].startswith("s") and len(img.read(tgt, 4)) == 4:
                                note += f" = {struct.unpack('<f', img.read(tgt, 4))[0]!r}"
            print(f"  {ins.address - start:5x}  {ins.mnemonic:8s} {ops}" + (f"    ; {note}" if note else ""))
        print()


if __name__ == "__main__":
    main()
