#!/usr/bin/env python3
"""Recover classes, base classes and vtables from the Itanium RTTI in main.

  python tools/rtti.py [--elf main.elf] [--check] [--vtables-only]

Writes data/classes.csv and build/tables/vtables.csv (never committed; tools/setup.py --tables makes it with
--vtables-only). Addresses use the 0x7100000000 base of data/functions.csv. Reads the relocation
table, since typeinfo objects and vtables in the file are zeros that the loader fills in.

classes.csv
  Class          demangled name
  TypeinfoName   mangled name (the string the typeinfo points to)
  Typeinfo       address of the typeinfo object
  Kind           class (no bases), si (one public non-virtual base at 0), vmi (anything else)
  Bases          si: the base. vmi: Base@offset[:virtual][:public|:private], joined with '|'
  Vtables        Vtable@offset-to-top for each vtable that points to this typeinfo,
                 primary first. The vtable address is its offset-to-top word; the object
                 pointer (address point) is that address + 16.
  Slots          slot count for each vtable, same order
  Constructors   functions that store this class's address point into the object they were
                 called with (x0 at entry) at the vtable's offset. Inlined `new` sites are left out.
  Destructors    primary slots 0 and 1 (complete, deleting) when slot 1 calls operator delete
                 or is a trap (abstract class), spread along primary-base chains
  VptrStores     other functions that store one of this class's address points: inlined
                 construction (`new`, locals, members, std::function) and resets in other destructors

vtables.csv
  Vtable, Class, OffsetToTop, Slot, Function, Name, Note, IntroducedBy
  Note: pure (__cxa_pure_virtual), import (SDK function), dtor-complete, dtor-deleting,
  inherited (same function as the base's slot), override (base has the slot, different function),
  new (the base's vtable is shorter, or there is no base)
  IntroducedBy: the topmost base whose vtable already has this slot, i.e. where the
  virtual function is declared. Slots are only compared along bases at the same offset.
"""
import argparse
import bisect
import csv
import os
import struct
import sys
from collections import defaultdict

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import paths  # noqa: E402

from elftools.elf.elffile import ELFFile  # noqa: E402

BASE = 0x7100000000
# Traps that stand for a deleting destructor that can never run (abstract class): brk #1, and
# the word 0xe7ffdefe, which the game's compiler writes instead.
TRAPS = (struct.pack("<I", 0xD4200020), struct.pack("<I", 0xE7FFDEFE))
R_ABS64, R_GLOB_DAT, R_JUMP_SLOT, R_RELATIVE = 257, 1025, 1026, 1027
TI_VTABLES = {
    "_ZTVN10__cxxabiv117__class_type_infoE": "class",
    "_ZTVN10__cxxabiv120__si_class_type_infoE": "si",
    "_ZTVN10__cxxabiv121__vmi_class_type_infoE": "vmi",
}


# ---------------------------------------------------------------- demangler (types only)

class DemangleError(Exception):
    pass


OPERATORS = {
    "nw": "new", "na": "new[]", "dl": "delete", "da": "delete[]", "ps": "+", "ng": "-",
    "ad": "&", "de": "*", "co": "~", "pl": "+", "mi": "-", "ml": "*", "dv": "/", "rm": "%",
    "an": "&", "or": "|", "eo": "^", "aS": "=", "pL": "+=", "mI": "-=", "mL": "*=",
    "dV": "/=", "rM": "%=", "aN": "&=", "oR": "|=", "eO": "^=", "ls": "<<", "rs": ">>",
    "lS": "<<=", "rS": ">>=", "eq": "==", "ne": "!=", "lt": "<", "gt": ">", "le": "<=",
    "ge": ">=", "ss": "<=>", "nt": "!", "aa": "&&", "oo": "||", "pp": "++", "mm": "--",
    "cm": ",", "pm": "->*", "pt": "->", "cl": "()", "ix": "[]", "qu": "?",
}
BUILTINS = {
    "v": "void", "w": "wchar_t", "b": "bool", "c": "char", "a": "signed char",
    "h": "unsigned char", "s": "short", "t": "unsigned short", "i": "int", "j": "unsigned int",
    "l": "long", "m": "unsigned long", "x": "long long", "y": "unsigned long long",
    "n": "__int128", "o": "unsigned __int128", "f": "float", "d": "double", "e": "long double",
    "g": "__float128", "z": "...",
}
D_BUILTINS = {"n": "decltype(nullptr)", "s": "char16_t", "i": "char32_t", "u": "char8_t",
              "h": "half", "a": "auto", "c": "decltype(auto)"}
STD_SUBS = {"t": "std", "a": "std::allocator", "b": "std::basic_string",
            "s": "std::string", "i": "std::istream", "o": "std::ostream", "d": "std::iostream"}
LITERAL_SUFFIX = {"i": "", "j": "u", "l": "l", "m": "ul", "x": "ll", "y": "ull"}


class FuncType:
    def __init__(self, ret, params, quals=""):
        self.ret, self.params, self.quals = ret, params, quals

    def render(self, inner=""):
        return f"{self.ret} ({inner})({self.params}){self.quals}" if inner else \
            f"{self.ret} ({self.params}){self.quals}"

    def __str__(self):
        return self.render()


class Demangler:
    def __init__(self, s):
        self.s, self.i = s, 0
        self.subs, self.tmpl = [], []

    def peek(self, n=1):
        return self.s[self.i:self.i + n]

    def eat(self, t):
        if self.s.startswith(t, self.i):
            self.i += len(t)
            return True
        return False

    def need(self, t):
        if not self.eat(t):
            raise DemangleError(f"expected {t!r} at {self.i} in {self.s}")

    def number(self):
        neg = self.eat("n")
        j = self.i
        while self.i < len(self.s) and self.s[self.i].isdigit():
            self.i += 1
        if j == self.i:
            raise DemangleError(f"number at {j} in {self.s}")
        v = int(self.s[j:self.i])
        return -v if neg else v

    def seq_id(self):
        # S_ = 0, S0_ = 1, ...; base 36 with digits and upper-case letters
        if self.eat("_"):
            return 0
        v = 0
        while self.peek() != "_":
            c = self.peek()
            if not c:
                raise DemangleError("seq-id")
            v = v * 36 + int(c, 36)
            self.i += 1
        self.i += 1
        return v + 1

    def source_name(self):
        n = self.number()
        name = self.s[self.i:self.i + n]
        self.i += n
        if name.startswith("_GLOBAL__N"):
            return "(anonymous namespace)"
        return name

    def discriminator(self):
        if self.eat("__"):
            self.number()
            self.need("_")
        elif self.peek() == "_" and self.s[self.i + 1:self.i + 2].isdigit():
            self.i += 2

    # <unqualified-name>; `last` is the enclosing class name for constructors
    def unqualified(self, last=""):
        self.eat("L")  # internal linkage
        c = self.peek()
        if c.isdigit():
            name = self.source_name()
        elif c == "C" and self.s[self.i + 1:self.i + 2] in ("1", "2", "3", "4", "5", "I"):
            self.i += 1
            if self.eat("I"):
                self.i += 1
                self.type()
            else:
                self.i += 1
            name = self.basename(last)
        elif c == "D" and self.s[self.i + 1:self.i + 2] in ("0", "1", "2", "4", "5"):
            self.i += 2
            name = "~" + self.basename(last)
        elif self.eat("Ut"):
            n = 0 if self.peek() == "_" else self.number() + 1
            self.need("_")
            name = f"{{unnamed type#{n + 1}}}"
        elif self.eat("Ul"):
            params = self.params_until_E()
            n = 0 if self.peek() == "_" else self.number() + 1
            self.need("_")
            name = f"{{lambda({params})#{n + 1}}}"
        elif self.eat("cv"):
            name = "operator " + str(self.type())
        elif self.eat("li"):
            name = 'operator"" ' + self.source_name()
        elif self.peek(2) in OPERATORS:
            op = OPERATORS[self.peek(2)]
            self.i += 2
            name = "operator" + (" " if op[0].isalpha() else "") + op
        else:
            raise DemangleError(f"unqualified name at {self.i} in {self.s}")
        while self.eat("B"):
            name += f"[abi:{self.source_name()}]"
        return name

    @staticmethod
    def basename(full):
        depth, j = 0, len(full)
        # strip template args
        if full.endswith(">"):
            for k in range(len(full) - 1, -1, -1):
                if full[k] == ">":
                    depth += 1
                elif full[k] == "<":
                    depth -= 1
                    if depth == 0:
                        j = k
                        break
        head = full[:j]
        return head.rsplit("::", 1)[-1]

    def template_args(self):
        self.need("I")
        args = []
        while not self.eat("E"):
            args.append(self.template_arg())
        self.tmpl = args
        return args

    @staticmethod
    def join_args(args):
        s = ", ".join(str(a) for a in args if str(a) != "")
        return f"<{s}{' ' if s.endswith('>') else ''}>"

    def template_arg(self):
        if self.eat("L"):
            return self.literal()
        if self.eat("J"):
            pack = []
            while not self.eat("E"):
                pack.append(self.template_arg())
            return ", ".join(str(a) for a in pack)
        if self.eat("X"):
            raise DemangleError("expression template argument")
        return self.type()

    def literal(self):
        if self.eat("_Z"):
            name = self.encoding()
            self.need("E")
            return "&" + name
        t = self.peek()
        if t == "b":
            self.i += 1
            v = self.number()
            self.need("E")
            return "true" if v else "false"
        if t in LITERAL_SUFFIX:
            self.i += 1
            v = self.number()
            self.need("E")
            return f"{v}{LITERAL_SUFFIX[t]}"
        ty = self.type()
        j = self.s.index("E", self.i)
        v = self.s[self.i:j]
        self.i = j + 1
        return f"({ty}){v}"

    def params_until_E(self):
        ps = []
        while not self.eat("E"):
            ps.append(self.type())
        return self.render_params(ps)

    @staticmethod
    def render_params(ps):
        if len(ps) == 1 and str(ps[0]) == "void":
            return ""
        return ", ".join(str(p) for p in ps if str(p) != "")

    def nested_name(self):
        quals = ""
        while self.peek() in ("r", "V", "K"):
            quals += {"r": " restrict", "V": " volatile", "K": " const"}[self.peek()]
            self.i += 1
        if self.peek() in ("R", "O"):
            quals += " &" if self.peek() == "R" else " &&"
            self.i += 1
        cur = ""
        fresh = False  # cur came straight from a substitution, so it is not added again
        while not self.eat("E"):
            c = self.peek()
            if c == "S" and not cur:
                if self.peek(2) == "St":
                    self.i += 2
                    cur, fresh = "std", False
                    if self.peek() not in ("I", "E"):
                        cur = "std::" + self.unqualified()
                else:
                    cur, fresh = self.substitution(), True
                continue
            if c == "T" and not cur:
                cur, fresh = self.template_param(), False
                continue
            if c == "I":
                if cur and not fresh:
                    self.subs.append(cur)
                cur, fresh = cur + self.join_args(self.template_args()), False
                if self.peek() != "E":
                    self.subs.append(cur)
                    fresh = True
                continue
            if self.eat("M"):  # closure prefix (data-member initializer)
                continue
            if cur and not fresh:
                self.subs.append(cur)
            part = self.unqualified(cur)
            cur, fresh = (cur + "::" + part) if cur else part, False
        return cur, quals

    def substitution(self):
        self.need("S")
        c = self.peek()
        if c in STD_SUBS and c != "_" and not c.isdigit() and not c.isupper():
            self.i += 1
            return STD_SUBS[c]
        n = self.seq_id()
        if n >= len(self.subs):
            raise DemangleError(f"substitution {n} out of range in {self.s}")
        return self.subs[n]

    def template_param(self):
        self.need("T")
        n = self.seq_id()
        return self.tmpl[n] if n < len(self.tmpl) else f"T{n}"

    def local_name(self):
        self.need("Z")
        func = self.encoding()
        self.need("E")
        if self.eat("s"):
            self.discriminator()
            return func + "::string literal"
        if self.eat("d"):
            if self.peek() != "_":
                self.number()
            self.need("_")
            ent = self.name()
            return f"{func}::{ent}"
        ent = self.name()
        self.discriminator()
        return f"{func}::{ent}"

    # <name>; returns (string, is_template_with_args)
    def name(self):
        c = self.peek()
        if c == "N":
            self.i += 1
            n, quals = self.nested_name()
            self._quals = quals
            return n
        if c == "Z":
            return self.local_name()
        if self.peek(2) == "St":
            self.i += 2
            n = "std::" + self.unqualified()
        elif c == "S":
            n = self.substitution()
            if self.peek() != "I":
                return n
        else:
            n = self.unqualified()
        if self.peek() == "I":
            self.subs.append(n)
            n += self.join_args(self.template_args())
        return n

    def encoding(self):
        self._quals = ""
        start = self.i
        n = self.name()
        quals = self._quals
        if self.i >= len(self.s) or self.peek() in ("E", "."):
            return n
        templ = n.endswith(">") and not self.s[start:self.i].endswith(("C1E", "C2E", "D1E", "D2E"))
        own = self.tmpl   # T_ in the signature refers to the function's own template arguments
        ps = []
        while self.i < len(self.s) and self.peek() not in ("E", "."):
            self.tmpl = own
            ps.append(self.type())
        if templ and ps:
            ret = ps.pop(0)
            return f"{ret} {n}({self.render_params(ps)}){quals}"
        return f"{n}({self.render_params(ps)}){quals}"

    def type(self):
        c = self.peek()
        if c in BUILTINS:
            self.i += 1
            return BUILTINS[c]
        if c == "u":
            self.i += 1
            t = self.source_name()
            self.subs.append(t)
            return t
        if c in ("r", "V", "K"):
            q = []
            while self.peek() in ("r", "V", "K"):
                q.append({"r": "restrict", "V": "volatile", "K": "const"}[self.peek()])
                self.i += 1
            inner = self.type()
            t = f"{inner} {' '.join(reversed(q))}" if not isinstance(inner, FuncType) else \
                FuncType(inner.ret, inner.params, inner.quals + " " + " ".join(q))
            self.subs.append(t)
            return t
        if c in ("P", "R", "O"):
            self.i += 1
            inner = self.type()
            sym = {"P": "*", "R": "&", "O": "&&"}[c]
            t = inner.render(sym) if isinstance(inner, FuncType) else f"{inner}{sym}"
            self.subs.append(t)
            return t
        if c == "F":
            self.i += 1
            self.eat("Y")
            ret = self.type()
            ps = []
            quals = ""
            while not self.eat("E"):
                if self.peek(2) in ("RE", "OE"):
                    quals = " &" if self.peek() == "R" else " &&"
                    self.i += 1
                    continue
                ps.append(self.type())
            t = FuncType(ret, self.render_params(ps), quals)
            self.subs.append(t)
            return t
        if c == "A":
            self.i += 1
            n = "" if self.peek() == "_" else self.number()
            self.need("_")
            t = f"{self.type()} [{n}]"
            self.subs.append(t)
            return t
        if c == "M":
            self.i += 1
            cls = self.type()
            mem = self.type()
            t = mem.render(f"{cls}::*") if isinstance(mem, FuncType) else f"{mem} {cls}::*"
            self.subs.append(t)
            return t
        if c == "T":
            t = self.template_param()
            self.subs.append(t)
            if self.peek() == "I":
                t = f"{t}{self.join_args(self.template_args())}"
                self.subs.append(t)
            return t
        if c == "D":
            d = self.s[self.i + 1:self.i + 2]
            if d in D_BUILTINS:
                self.i += 2
                return D_BUILTINS[d]
            if d == "p":
                self.i += 2
                inner = str(self.type())
                t = inner   # an expanded pack prints as its elements
                self.subs.append(t)
                return t
            if d == "v":
                self.i += 2
                n = self.number()
                self.need("_")
                t = f"{self.type()} __attribute__((vector_size({n})))"
                self.subs.append(t)
                return t
            if d == "F":
                self.i += 2
                n = self.number()
                self.need("_")
                return f"_Float{n}"
            raise DemangleError(f"type D{d} in {self.s}")
        if c == "S" and self.peek(2) != "St":
            sub_like = self.s[self.i + 1:self.i + 2]
            if sub_like in STD_SUBS and sub_like != "t":
                t = self.substitution()
                if self.peek() == "I":
                    self.subs.append(t)
                    t += self.join_args(self.template_args())
                    self.subs.append(t)
                return t
            t = self.substitution()
            if self.peek() == "I":
                t += self.join_args(self.template_args())
                self.subs.append(t)
            return t
        t = self.name()
        self.subs.append(t)
        return t


def demangle_type(mangled):
    """Demangle the string a typeinfo name points to (a <type>, without _ZTS)."""
    d = Demangler(mangled)
    t = d.type()
    if d.i != len(mangled):
        raise DemangleError(f"trailing {mangled[d.i:]!r} in {mangled}")
    return str(t)


def demangle_symbol(sym):
    if not sym.startswith("_Z"):
        return sym
    try:
        d = Demangler(sym[2:])
        return d.encoding()
    except (DemangleError, IndexError, ValueError):
        return sym


def try_demangle(mangled):
    try:
        return demangle_type(mangled), True
    except (DemangleError, IndexError, ValueError):
        return mangled, False


# ---------------------------------------------------------------- binary access

class Image:
    def __init__(self, path):
        self.f = open(path, "rb")
        e = ELFFile(self.f)
        self.segs = []
        for p in e.iter_segments():
            if p["p_type"] == "PT_LOAD":
                self.f.seek(p["p_offset"])
                self.segs.append((p["p_vaddr"], p["p_vaddr"] + p["p_filesz"], self.f.read(p["p_filesz"])))
        text = e.get_section_by_name(".text")
        self.text_lo, self.text_hi = text["sh_addr"], text["sh_addr"] + text["sh_size"]
        self.text = self.read(self.text_lo, self.text_hi - self.text_lo)
        self.syms = list(e.get_section_by_name(".dynsym").iter_symbols())
        self.rel = {}       # address -> ("R", target) | ("S", symbol name, addend)
        for r in e.get_section_by_name(".rela.dyn").iter_relocations():
            t = r["r_info_type"]
            if t == R_RELATIVE:
                self.rel[r["r_offset"]] = ("R", r["r_addend"])
            elif t in (R_ABS64, R_GLOB_DAT):
                sym = self.syms[r["r_info_sym"]]
                if sym["st_shndx"] != "SHN_UNDEF":
                    self.rel[r["r_offset"]] = ("R", sym["st_value"] + r["r_addend"])
                else:
                    self.rel[r["r_offset"]] = ("S", sym.name, r["r_addend"])
        self.got_sym = {}   # GOT slot -> imported symbol (PLT targets)
        for r in e.get_section_by_name(".rela.plt").iter_relocations():
            self.got_sym[r["r_offset"]] = self.syms[r["r_info_sym"]].name

    def read(self, addr, n):
        for lo, hi, data in self.segs:
            if lo <= addr < hi:
                return data[addr - lo:addr - lo + n]
        raise KeyError(hex(addr))

    def u64(self, addr):
        return struct.unpack("<Q", self.read(addr, 8))[0]

    def s64(self, addr):
        return struct.unpack("<q", self.read(addr, 8))[0]

    def cstr(self, addr):
        b = self.read(addr, 1024)
        return b[:b.index(b"\0")].decode("latin1")

    def ptr(self, addr):
        """Resolved pointer stored at addr: ("R", target) or ("S", name, addend) or None."""
        return self.rel.get(addr)

    def is_code(self, target):
        return self.text_lo <= target < self.text_hi

    def plt_stubs(self):
        """Map PLT stub address -> imported symbol (adrp x16; ldr x17,[x16,#o]; add; br x17)."""
        out = {}
        t = self.text
        for off in range(0, len(t) - 16, 4):
            a, b, _, d = struct.unpack_from("<4I", t, off)
            if (a & 0x9F00001F) == 0x90000010 and (b & 0xFFC003FF) == 0xF9400211 and d == 0xD61F0220:
                pc = self.text_lo + off
                page = adrp_value(a, pc)
                slot = page + ((b >> 10) & 0xFFF) * 8
                if slot in self.got_sym:
                    out[pc] = self.got_sym[slot]
        return out


def sext(v, bits):
    return v - (1 << bits) if v & (1 << (bits - 1)) else v


def adrp_value(ins, pc):
    imm = ((ins >> 5) & 0x7FFFF) << 2 | ((ins >> 29) & 3)
    return (pc & ~0xFFF) + (sext(imm, 21) << 12)


# ---------------------------------------------------------------- RTTI

class TypeInfo:
    def __init__(self, addr, kind, mangled):
        self.addr, self.kind, self.mangled = addr, kind, mangled
        self.name, self.ok = try_demangle(mangled)
        self.bases = []       # (base TypeInfo or name str, offset, flags)
        self.vmi_flags = 0
        self.vtables = []     # Vtable, sorted: primary first
        self.ctors, self.dtors, self.sites = set(), [], set()


class Vtable:
    def __init__(self, addr, ti, top):
        self.addr, self.ti, self.top = addr, ti, top   # addr = offset-to-top word
        self.slots = []       # (target address or None, symbol name or None)

    @property
    def point(self):
        return self.addr + 16


def parse_rtti(img):
    tis = {}
    imported = {}
    for a, r in img.rel.items():
        if r[0] == "S" and r[1] in TI_VTABLES and r[2] == 16:
            name_ptr = img.ptr(a + 8)
            if not name_ptr or name_ptr[0] != "R":
                continue
            tis[a] = TypeInfo(a, TI_VTABLES[r[1]], img.cstr(name_ptr[1]))

    def ref(addr):
        p = img.ptr(addr)
        if p is None:
            return None
        if p[0] == "R":
            return tis.get(p[1], f"?{p[1]:#x}")
        n = p[1][4:] if p[1].startswith("_ZTI") else p[1]
        if n not in imported:
            imported[n] = try_demangle(n)[0]
        return imported[n]

    for ti in tis.values():
        if ti.kind == "si":
            ti.bases.append((ref(ti.addr + 16), 0, 2))
        elif ti.kind == "vmi":
            ti.vmi_flags, count = struct.unpack("<II", img.read(ti.addr + 16, 8))
            for k in range(count):
                b = ti.addr + 24 + 16 * k
                of = img.s64(b + 8)
                ti.bases.append((ref(b), of >> 8, of & 0xFF))
    return tis


def find_vtables(img, tis):
    inside_ti = set()
    for ti in tis.values():
        size = {"class": 16, "si": 24, "vmi": 24 + 16 * len(ti.bases)}[ti.kind]
        inside_ti.update(range(ti.addr, ti.addr + size, 8))
    vts = []
    for a, r in img.rel.items():
        if r[0] == "R" and r[1] in tis and a not in inside_ti and a - 8 not in img.rel:
            vts.append(Vtable(a - 8, tis[r[1]], img.s64(a - 8)))
    vts.sort(key=lambda v: v.addr)
    starts = [v.addr for v in vts]
    for k, vt in enumerate(vts):
        limit = starts[k + 1] if k + 1 < len(vts) else None
        a = vt.point
        while limit is None or a < limit:
            p = img.ptr(a)
            if p is None:
                break
            if p[0] == "R":
                if not img.is_code(p[1]):
                    break
                vt.slots.append((p[1], None))
            else:
                if p[1] in TI_VTABLES or p[1].startswith(("_ZTI", "_ZTV")):
                    break
                vt.slots.append((None, p[1]))
            a += 8
    for vt in vts:
        vt.ti.vtables.append(vt)
    for ti in tis.values():
        ti.vtables.sort(key=lambda v: (v.top != 0, -v.top, v.addr))
    return vts


# ---------------------------------------------------------------- constructor scan

def scan_vptr_stores(img, funcs, points):
    """Find functions that store an address point into [this + k], `this` being x0 at entry.

    Returns {function: [(address point, offset, this_relative)]}. A light register tracker over
    a straight-line pass of each function: adrp/add/ldr/mov produce values, other writes and
    calls clear them.
    """
    try:
        from capstone import Cs, CS_ARCH_ARM64, CS_MODE_ARM
        from capstone import arm64_const as A
    except ImportError:
        A = None
    pages = {p & ~0xFFF for p in points}
    t = img.text
    cand = set()
    # quick pre-filter: an adrp to a page holding an address point
    for off in range(0, len(t), 4):
        ins = struct.unpack_from("<I", t, off)[0]
        if (ins & 0x9F000000) == 0x90000000 and adrp_value(ins, img.text_lo + off) in pages:
            k = bisect.bisect_right(funcs, (img.text_lo + off, 1 << 62)) - 1
            if k >= 0:
                cand.add(k)
    md = Cs(CS_ARCH_ARM64, CS_MODE_ARM)
    md.detail = True
    out = defaultdict(list)
    xreg = {}
    for n in range(31):
        xreg[getattr(A, f"ARM64_REG_X{n}")] = n
        xreg[getattr(A, f"ARM64_REG_W{n}")] = n
    xreg[A.ARM64_REG_X29] = 29
    xreg[A.ARM64_REG_X30] = 30
    xreg[A.ARM64_REG_SP] = 31
    for k in sorted(cand):
        start, size = funcs[k]
        code = img.read(start, size)
        val = {}            # reg -> constant
        this = {0}          # registers holding the incoming x0
        for ins in md.disasm(code, start):
            mn = ins.mnemonic
            ops = ins.operands
            if mn == "adrp":
                d = xreg.get(ops[0].reg)
                val[d] = ops[1].imm
                this.discard(d)
                continue
            if mn == "add" and len(ops) == 3 and ops[2].type == A.ARM64_OP_IMM \
                    and ops[1].type == A.ARM64_OP_REG:
                d, s = xreg.get(ops[0].reg), xreg.get(ops[1].reg)
                sh = ops[2].shift.value if ops[2].shift.type else 0
                if s in val:
                    val[d] = val[s] + (ops[2].imm << sh)
                else:
                    val.pop(d, None)
                this.discard(d)
                continue
            if mn == "ldr" and len(ops) == 2 and ops[1].type == A.ARM64_OP_MEM \
                    and ins.reg_name(ops[0].reg).startswith("x"):
                d, b = xreg.get(ops[0].reg), xreg.get(ops[1].mem.base)
                if b in val and not ops[1].mem.index:
                    p = img.ptr(val[b] + ops[1].mem.disp)
                    if p and p[0] == "R":
                        val[d] = p[1]
                    else:
                        val.pop(d, None)
                else:
                    val.pop(d, None)
                this.discard(d)
                continue
            if mn == "mov" and len(ops) == 2 and ops[1].type == A.ARM64_OP_REG \
                    and ins.reg_name(ops[0].reg).startswith("x"):
                d, s = xreg.get(ops[0].reg), xreg.get(ops[1].reg)
                if s in val:
                    val[d] = val[s]
                else:
                    val.pop(d, None)
                if s in this:
                    this.add(d)
                else:
                    this.discard(d)
                continue
            if mn in ("str", "stur", "stp"):
                mem = ops[-1]
                b = xreg.get(mem.mem.base)
                regs = [o.reg for o in ops[:-1]]
                for j, r in enumerate(regs):
                    if not ins.reg_name(r).startswith("x"):
                        continue
                    v = val.get(xreg.get(r))
                    if v in points:
                        disp = mem.mem.disp + 8 * j
                        out[start].append((v, disp, b in this, ins.address))
                if ins.writeback:
                    val.pop(b, None)
                continue
            if mn in ("bl", "blr"):
                for r in list(range(19)) + [30]:
                    val.pop(r, None)
                    this.discard(r)
                continue
            try:
                _, written = ins.regs_access()
            except Exception:
                written = []
            for r in written:
                d = xreg.get(r)
                if d is not None:
                    val.pop(d, None)
                    this.discard(d)
    return out


# ---------------------------------------------------------------- output

def hx(a):
    return f"{a + BASE:#x}"


def load_names(path):
    names = {}
    funcs = []
    with open(path, newline="") as fh:
        for row in csv.DictReader(fh):
            a = int(row["Address"], 16) - BASE
            funcs.append((a, int(row["Size"])))
            if row["Name"]:
                names[a] = row["Name"]
    funcs.sort()
    return funcs, names


def base_name(b):
    return b.name if isinstance(b, TypeInfo) else str(b)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--elf", default=paths.MAIN_ELF_101, help="the executable to read (default: 1.0.1)")
    ap.add_argument("--out", default=os.path.join(paths.ROOT, "data"), help="folder for classes.csv")
    ap.add_argument("--tables", default=paths.TABLES, help="folder for vtables.csv")
    ap.add_argument("--vtables-only", action="store_true", help="leave classes.csv alone")
    ap.add_argument("--check", action="store_true", help="print consistency checks")
    args = ap.parse_args()

    img = Image(args.elf)
    funcs, names = load_names(os.path.join(paths.ROOT, "data", "functions.csv"))
    tis = parse_rtti(img)
    vts = find_vtables(img, tis)
    plt = img.plt_stubs()
    delete_names = ("_ZdlPv", "_ZdlPvm", "_ZdaPv", "_ZdaPvm", "_ZN2nn3mem17StandardAllocator4FreeEPv")
    delete_funcs = {a for a, n in plt.items() if n in delete_names}
    delete_funcs |= {a for a, n in names.items() if n in delete_names}

    # destructors: primary slots 0 (complete) and 1 (deleting). A class is confirmed when its
    # slot 1 calls operator delete or is a trap (abstract class), then the result is spread
    # along primary-base chains: a base and a derived class share the meaning of slots 0/1.
    func_starts = [f[0] for f in funcs]

    def body(addr):
        k = bisect.bisect_left(func_starts, addr)
        if k < len(funcs) and funcs[k][0] == addr:
            return img.read(addr, funcs[k][1])
        return b""

    def calls(addr):
        out = set()
        code = body(addr)
        for off in range(0, len(code), 4):
            ins = struct.unpack_from("<I", code, off)[0]
            if (ins & 0x7C000000) == 0x14000000:   # b / bl
                out.add(addr + off + (sext(ins & 0x3FFFFFF, 26) << 2))
        return out

    def primary_base(ti):
        if ti.kind == "si" and isinstance(ti.bases[0][0], TypeInfo):
            return ti.bases[0][0]
        if ti.kind == "vmi":
            for b, off, fl in ti.bases:
                if off == 0 and not fl & 1 and isinstance(b, TypeInfo):
                    return b
        return None

    def dtor_pair(ti):
        if not ti.vtables or ti.vtables[0].top != 0 or len(ti.vtables[0].slots) < 2:
            return None
        (d1, s1), d0 = ti.vtables[0].slots[0], ti.vtables[0].slots[1][0]
        if d1 is None and s1 and s1.endswith(("D1Ev", "D2Ev")):
            d1 = s1   # an SDK base destructor
        if d1 is None or d0 is None or d1 == d0:
            return None
        return d1, d0

    confirmed = set()
    for ti in tis.values():
        pair = dtor_pair(ti)
        if pair and (calls(pair[1]) & delete_funcs or body(pair[1])[:4] in TRAPS):
            confirmed.add(ti.addr)
    has_dtor = set(confirmed)
    for ti in tis.values():   # upward
        if ti.addr in confirmed:
            b = primary_base(ti)
            while b is not None and b.addr not in has_dtor and dtor_pair(b):
                has_dtor.add(b.addr)
                b = primary_base(b)

    def down(ti, seen=()):
        b = primary_base(ti)
        return ti.addr in has_dtor or (b is not None and b not in seen and down(b, seen + (ti,)))
    for ti in tis.values():
        if dtor_pair(ti) and down(ti):
            ti.dtors = list(dtor_pair(ti))
            ti.dtor_confirmed = ti.addr in confirmed

    points = {vt.point: vt for vt in vts}
    stores = scan_vptr_stores(img, funcs, set(points))
    # destructors (and their this-adjusting thunks in secondary vtables) store vptrs too
    dtor_funcs = {s[0] for ti in tis.values() if ti.dtors for v in ti.vtables for s in v.slots[:2]}
    slot_funcs = {s[0] for v in vts for s in v.slots}   # a virtual function is never a constructor
    inline_sites = 0
    for fn, st in stores.items():
        mine = [s for s in st if s[2]]
        inline_sites += len(st) - len(mine)
        if not mine or fn in slot_funcs:
            continue
        # the last store at offset 0 names the class being built
        prim = [s for s in mine if s[1] == 0]
        if not prim:
            continue
        vt = points[max(prim, key=lambda s: s[3])[0]]
        if vt.top == 0:
            vt.ti.ctors.add(fn)
    for fn, st in stores.items():
        if fn in dtor_funcs:
            continue
        for p, off, this_rel, _ in st:
            ti = points[p].ti
            if fn not in ti.ctors:
                ti.sites.add(fn)

    def base_at(ti, top):
        """The base whose primary vtable lines up with ti's vtable at offset-to-top `top`."""
        if top == 0:
            return primary_base(ti)
        todo = [(ti, 0)]   # breadth first, so the most derived base at that offset wins
        while todo:
            cur, at = todo.pop(0)
            for b, off, fl in cur.bases:
                if fl & 1 or not isinstance(b, TypeInfo):
                    continue
                if at + off == -top:
                    return b
                todo.append((b, at + off))
        return None

    def fname(a):
        return names.get(a, "")

    os.makedirs(args.out, exist_ok=True)
    os.makedirs(args.tables, exist_ok=True)
    rows = sorted(tis.values(), key=lambda t: (t.name, t.addr))
    with open(os.devnull if args.vtables_only else os.path.join(args.out, "classes.csv"), "w", newline="") as fh:
        w = csv.writer(fh, lineterminator="\n")
        w.writerow(["Class", "TypeinfoName", "Typeinfo", "Kind", "Bases", "Vtables", "Slots",
                    "Constructors", "Destructors", "VptrStores"])
        for ti in rows:
            if ti.kind == "vmi":
                bases = "|".join(
                    f"{base_name(b)}@{off:#x}" + (":virtual" if fl & 1 else "")
                    + (":public" if fl & 2 else ":private") for b, off, fl in ti.bases)
            else:
                bases = "|".join(base_name(b) for b, _, _ in ti.bases)
            w.writerow([ti.name, ti.mangled, hx(ti.addr), ti.kind, bases,
                        "|".join(f"{hx(v.addr)}@{v.top}" for v in ti.vtables),
                        "|".join(str(len(v.slots)) for v in ti.vtables),
                        "|".join(hx(a) for a in sorted(ti.ctors)),
                        "|".join(hx(a) if isinstance(a, int) else a for a in ti.dtors),
                        "|".join(hx(a) for a in sorted(ti.sites))])

    nslots = 0
    distinct = set()
    with open(os.path.join(args.tables, "vtables.csv"), "w", newline="") as fh:
        w = csv.writer(fh, lineterminator="\n")
        w.writerow(["Vtable", "Class", "OffsetToTop", "Slot", "Function", "Name", "Note", "IntroducedBy"])

        def introduced_by(ti, top, k):
            # Bases whose vtable was not kept (all uses inlined) are passed through; the
            # answer is the topmost class with a vtable that still has slot k.
            best = ti
            while True:
                b = base_at(ti, top)
                if b is None or (b.vtables and k >= len(b.vtables[0].slots)):
                    return best.name
                if b.vtables:
                    best = b
                ti, top = b, 0

        for vt in vts:
            ti = vt.ti
            pb = base_at(ti, vt.top)
            pslots = pb.vtables[0].slots if pb and pb.vtables else []
            for k, (tgt, sym) in enumerate(vt.slots):
                nslots += 1
                intro = introduced_by(ti, vt.top, k)
                if tgt is None:
                    note = "pure" if sym == "__cxa_pure_virtual" else "import"
                    if vt.top == 0 and ti.dtors and k == 0 and ti.dtors[0] == sym:
                        note += " dtor-complete"
                    w.writerow([hx(vt.addr), ti.name, vt.top, k, "", sym, note, intro])
                    continue
                distinct.add(tgt)
                notes = []
                if vt.top == 0 and ti.dtors and k < 2:
                    notes.append("dtor-complete" if k == 0 else "dtor-deleting")
                if k < len(pslots):
                    notes.append("inherited" if pslots[k][0] == tgt else "override")
                else:
                    notes.append("new")
                w.writerow([hx(vt.addr), ti.name, vt.top, k, hx(tgt), fname(tgt), " ".join(notes), intro])

    with_vt = [t for t in tis.values() if t.vtables]
    print(f"typeinfos {len(tis)} (class {sum(t.kind == 'class' for t in tis.values())}, "
          f"si {sum(t.kind == 'si' for t in tis.values())}, vmi {sum(t.kind == 'vmi' for t in tis.values())}); "
          f"not demangled {sum(not t.ok for t in tis.values())}")
    print(f"vtables {len(vts)} for {len(with_vt)} classes; slots {nslots}; distinct functions {len(distinct)}")
    print(f"constructors {sum(len(t.ctors) for t in tis.values())} for "
          f"{sum(bool(t.ctors) for t in tis.values())} classes; other vptr stores {inline_sites}; "
          f"destructor pairs {sum(bool(t.dtors) for t in tis.values())} ({len(confirmed)} with slot 1 calling delete or trapping)")

    if args.check:
        for t in tis.values():
            if not t.ok:
                print("undemangled", t.mangled)
        for t in with_vt:
            for vt in t.vtables:
                pb = base_at(t, vt.top)
                if pb and pb.vtables and len(vt.slots) < len(pb.vtables[0].slots):
                    print("short vtable", t.name, vt.top, len(vt.slots), "<", pb.name, len(pb.vtables[0].slots))
                if vt.top and not pb:
                    print("secondary vtable without a matching base", t.name, vt.top)


if __name__ == "__main__":
    main()
