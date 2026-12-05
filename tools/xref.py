#!/usr/bin/env python3
"""Find what refers to a function (or any address) in the original main.

  python tools/xref.py <name|address> ...       callers and other references
  python tools/xref.py --unnamed <name|address>  only referrers that functions.csv has no name for

For each target it lists:
  call   a bl to it              tail  a b to it (a tail call)
  addr   an adrp+add (or adrp+ldr) pair that forms its address: a function pointer taken in code
  data   a pointer to it in data (a dynamic relocation): a vtable slot, a table of callbacks...
with the function that holds the reference (its address, Quality and name in data/functions.csv)
or, for data, the pointer's address and the vtable or object around it when functions.csv or the
dynamic symbols name it. A way to check a name: who calls it, and with what, usually says what
it is.
"""
import argparse
import bisect
import csv
import os
import sys

import numpy as np
from elftools.elf.elffile import ELFFile
from elftools.elf.relocation import RelocationSection

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from paths import MAIN_ELF, ROOT  # noqa: E402

BASE = 0x7100000000
R_AARCH64_RELATIVE = 1027
R_AARCH64_ABS64 = 257


class Index:
    def __init__(self):
        self.rows = []
        with open(os.path.join(ROOT, "data", "functions.csv"), newline="") as f:
            for r in csv.DictReader(f):
                self.rows.append((int(r["Address"], 16) - BASE, int(r["Size"]), r["Quality"], r["Name"]))
        self.rows.sort()
        self.starts = [r[0] for r in self.rows]
        self.by_name = {}
        for r in self.rows:
            if r[3]:
                self.by_name.setdefault(r[3], []).append(r)

        with open(MAIN_ELF, "rb") as f:
            elf = ELFFile(f)
            text = elf.get_section_by_name(".text")
            self.text_addr = text["sh_addr"]
            self.words = np.frombuffer(text.data(), dtype="<u4")
            self.relocs = []  # (place, target)
            self.symbols = {}  # address -> dynamic symbol name
            dynsym = elf.get_section_by_name(".dynsym")
            if dynsym is not None:
                for s in dynsym.iter_symbols():
                    if s["st_value"] and s.name:
                        self.symbols.setdefault(s["st_value"], s.name)
            for sec in elf.iter_sections():
                if isinstance(sec, RelocationSection):
                    for rel in sec.iter_relocations():
                        t = rel["r_info_type"]
                        if t == R_AARCH64_RELATIVE:
                            self.relocs.append((rel["r_offset"], rel["r_addend"]))
                        elif t == R_AARCH64_ABS64 and dynsym is not None and rel["r_info_sym"]:
                            v = dynsym.get_symbol(rel["r_info_sym"])["st_value"]
                            if v:
                                self.relocs.append((rel["r_offset"], v + rel["r_addend"]))
            self.segs = [(g["p_vaddr"], g.data()) for g in elf.iter_segments() if g["p_type"] == "PT_LOAD"]
        self.sym_starts = sorted(self.symbols)
        self.reloc_at = dict(self.relocs)
        self.text_end = self.text_addr + 4 * len(self.words)
        self.pc = self.text_addr + 4 * np.arange(len(self.words), dtype=np.int64)

    def function_at(self, addr):
        i = bisect.bisect_right(self.starts, addr) - 1
        if i >= 0 and self.rows[i][0] <= addr < self.rows[i][0] + max(self.rows[i][1], 4):
            return self.rows[i]
        return None

    def symbol_around(self, addr):
        """The dynamic symbol (a vtable, an object) that covers or precedes addr, with the offset."""
        i = bisect.bisect_right(self.sym_starts, addr) - 1
        if i < 0:
            return None
        s = self.sym_starts[i]
        return f"{self.symbols[s]}+{addr - s:#x}" if addr - s < 0x1000 else None

    def cstr(self, addr):
        for va, b in self.segs:
            if va <= addr < va + len(b):
                end = b.find(bytes(1), addr - va)
                return b[addr - va:end].decode("latin-1")
        return None

    def vtable_slot(self, place):
        """'vtable for T, slot N' for a pointer inside an Itanium vtable, found through its RTTI."""
        p = place
        while self.text_addr <= self.reloc_at.get(p - 8, -1) < self.text_end:
            p -= 8  # back over the function pointers to the typeinfo pointer
        ti = self.reloc_at.get(p - 8)
        name = self.reloc_at.get(ti + 8) if ti is not None else None
        mangled = self.cstr(name) if name is not None else None
        if not mangled or not mangled[:1].isalnum():
            return None
        return f"vtable for {mangled} slot {(place - p) // 8}"

    def resolve(self, t):
        try:
            v = int(t, 16)
            return [(v - BASE if v >= BASE else v, t)]
        except ValueError:
            if t not in self.by_name:
                sys.exit(f"no function named {t}")
            return [(r[0], t) for r in self.by_name[t]]

    def refs(self, target):
        w = self.words.astype(np.int64)
        out = []
        # bl (100101) and b (000101): imm26 words from the instruction.
        op = w >> 26
        imm = w & 0x3FFFFFF
        imm = np.where(imm & 0x2000000, imm - 0x4000000, imm)
        dest = self.pc + 4 * imm
        for kind, code in (("call", 0b100101), ("tail", 0b000101)):
            for i in np.nonzero((op == code) & (dest == target))[0]:
                out.append((kind, int(self.pc[i])))
        # adrp Xd, page; then an add Xd', Xd, #lo12 or ldr ..., [Xd, #lo12] within a few instructions.
        adrp = (w & 0x9F000000) == 0x90000000
        immlo = (w >> 29) & 3
        immhi = (w >> 5) & 0x7FFFF
        pimm = (immhi << 2) | immlo
        pimm = np.where(pimm & 0x100000, pimm - 0x200000, pimm)
        page = (self.pc & ~0xFFF) + (pimm << 12)
        lo = target & 0xFFF
        for i in np.nonzero(adrp & (page == (target & ~0xFFF)))[0]:
            rd = int(w[i]) & 31
            for j in range(i + 1, min(i + 9, len(w))):
                ins = int(w[j])
                if (ins & 0xFFC00000) == 0x91000000 and (ins >> 5) & 31 == rd and (ins >> 10) & 0xFFF == lo:
                    out.append(("addr", int(self.pc[i])))  # add Xd, Xn, #imm12
                    break
                if (ins & 0xFFC00000) == 0xF9400000 and (ins >> 5) & 31 == rd and ((ins >> 10) & 0xFFF) * 8 == lo:
                    out.append(("addr", int(self.pc[i])))  # ldr Xt, [Xn, #imm12*8] (a GOT slot)
                    break
        for place, t in self.relocs:
            if t == target:
                out.append(("data", place))
        return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("targets", nargs="+")
    ap.add_argument("--unnamed", action="store_true", help="only referrers functions.csv has no name for")
    a = ap.parse_args()
    ix = Index()
    for t in a.targets:
        for addr, label in ix.resolve(t):
            r = ix.function_at(addr)
            head = f"{BASE + addr:#x}"
            if r:
                head += f" [{r[2]}] {r[3]}" + ("" if r[0] == addr else f" +{addr - r[0]:#x}")
            print(head)
            refs = ix.refs(addr)
            if not refs:
                print("  (no references found)")
            seen = set()
            for kind, at in sorted(refs, key=lambda x: (x[0] == "data", x[1])):
                if kind == "data":
                    where = ix.symbol_around(at) or ix.vtable_slot(at) or ""
                    if a.unnamed:
                        continue
                    print(f"  data  at {BASE + at:#x}  {where}")
                    continue
                f = ix.function_at(at)
                if f is None:
                    print(f"  {kind:<5} from {BASE + at:#x}  (no function in functions.csv)")
                    continue
                if a.unnamed and f[3]:
                    continue
                k = (kind, f[0])
                n = sum(1 for kk, aa in refs if kk == kind and ix.function_at(aa) == f)
                if k in seen:
                    continue
                seen.add(k)
                times = f" x{n}" if n > 1 else ""
                print(f"  {kind:<5} from {BASE + f[0]:#x} [{f[2]}] {f[3] or '(unnamed)'}{times}")


if __name__ == "__main__":
    main()
