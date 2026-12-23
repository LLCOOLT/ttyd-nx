#!/usr/bin/env python3
"""Recover the AngelScript API registrations in main and name their native functions.

How the game registers its script API:
- Static constructors (.init_array) fill registration records in .bss and push them onto eight
  singly linked lists, one per record kind (namespace, object type, funcdef, object property,
  object behaviour, object method, global function, global property).
- One function (WALKER) drains the lists into asIScriptEngine: SetDefaultNamespace(record.ns),
  then the Register* call for the kind, then SetDefaultNamespace("").
- The AngelScript add-ons and a typedef helper call the engine directly instead.

This tool emulates every static constructor (constant propagation over adrp/add/mov/movk/ldr/str,
with .bss starting zeroed), follows each list from its head, and separately scans for direct
engine calls through the asIScriptEngine vtable. It writes build/tables/script_api.csv (never
committed; tools/setup.py --tables makes it), one row per registration,
and with --apply puts a mangled C++ name on each native whose name can be derived without guessing (see derive_name). --verify compiles every derived name with clang and compares.

Usage:
  python tools/name_registrations.py [--apply] [--verify]
  python tools/name_registrations.py --show <call site>
"""
import array
import bisect
import csv
import os
import re
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import paths  # noqa: E402

from capstone import Cs, CS_ARCH_ARM64, CS_MODE_ARM  # noqa: E402
from capstone import arm64  # noqa: E402
from elftools.elf.elffile import ELFFile  # noqa: E402
from elftools.elf.relocation import RelocationSection  # noqa: E402

ROOT = paths.ROOT
BASE = 0x7100000000


class Image:
    def __init__(self, path=paths.MAIN_ELF_101):
        f = open(path, "rb")
        e = ELFFile(f)
        self.segs = []
        for s in e.iter_segments():
            if s["p_type"] == "PT_LOAD":
                self.segs.append((s["p_vaddr"], s["p_filesz"], s.data() + b"\0" * (s["p_memsz"] - s["p_filesz"])))
        self.text = self.segs[0][2]
        self.words = array.array("I", self.text[: len(self.text) // 4 * 4])
        self.rel = {}
        for s in e.iter_sections():
            if isinstance(s, RelocationSection):
                for r in s.iter_relocations():
                    if r["r_info_type"] == 1027:  # R_AARCH64_RELATIVE
                        self.rel[r["r_offset"]] = r["r_addend"]
        dyn = e.get_section_by_name(".dynamic")
        tags = {t.entry.d_tag: t.entry.d_val for t in dyn.iter_tags()}
        ia, n = tags["DT_INIT_ARRAY"], tags["DT_INIT_ARRAYSZ"]
        self.init_array = [self.rel[ia + i] for i in range(0, n, 8) if ia + i in self.rel]
        self.rodata = self.segs[1]
        self.md = Cs(CS_ARCH_ARM64, CS_MODE_ARM)
        self.md.detail = True

    def seg(self, a):
        for b, fs, d in self.segs:
            if b <= a < b + len(d):
                return b, fs, d
        return None

    def read(self, a, n):
        s = self.seg(a)
        if not s:
            return None
        b, fs, d = s
        if a - b + n > fs:  # zero-filled bss: not known statically
            return None
        return d[a - b:a - b + n]

    def is_bss(self, a):
        s = self.seg(a)
        return bool(s) and a - s[0] >= s[1]

    def cstr(self, a):
        s = self.seg(a)
        if not s or a - s[0] >= s[1]:
            return None
        b, fs, d = s
        end = d.find(b"\0", a - b)
        if end < 0:
            return None
        try:
            return d[a - b:end].decode("utf-8")
        except UnicodeDecodeError:
            return None

    def disasm(self, start, size):
        return self.md.disasm(self.text[start:start + size], start)


def _xreg(name):
    """Canonical 64-bit name for a general register (w5 -> x5)."""
    if name in ("wzr", "xzr"):
        return "xzr"
    if name == "wsp":
        return "sp"
    if name == "lr":
        return "x30"
    if name == "fp":
        return "x29"
    if name[0] == "w" and name[1:].isdigit():
        return "x" + name[1:]
    return name


MASK64 = (1 << 64) - 1
CALL_CLOBBER = ["x%d" % i for i in range(19)] + ["x30"]


class Emu:
    """Straight-line constant propagation over one function.

    Values are ints (constants and absolute addresses) or ("sp", off) for stack addresses.
    Stores to absolute addresses go to the shared `mem`; stack stores to a per-function frame.
    Every call is recorded with a snapshot of the argument registers and stack frame."""

    def __init__(self, img, mem=None, zero_bss=False):
        self.img = img
        self.mem = {} if mem is None else mem  # abs addr -> (value, size, store pc)
        self.zero_bss = zero_bss

    def run(self, start, size):
        img = self.img
        regs = {"sp": ("sp", 0), "xzr": 0}
        prov = {}  # reg -> (base reg value or None, offset) of the load that produced it
        frame = {}
        calls = []
        stores = []
        for ins in img.disasm(start, size):
            m = ins.mnemonic
            ops = ins.operands
            names = [_xreg(ins.reg_name(o.reg)) if o.type == arm64.ARM64_OP_REG else None for o in ops]

            def val(i):
                n = names[i]
                if n is None:
                    return None
                return regs.get(n)

            def setr(i, v, p=None):
                n = names[i]
                if n in ("xzr", None):
                    return
                if v is None:
                    regs.pop(n, None)
                else:
                    if isinstance(v, int):
                        v &= MASK64
                        if ins.reg_name(ops[i].reg).startswith("w"):
                            v &= 0xFFFFFFFF
                    regs[n] = v
                if p is None:
                    prov.pop(n, None)
                else:
                    prov[n] = p

            def addr_of(o):
                b = _xreg(ins.reg_name(o.mem.base))
                bv = regs.get(b)
                if bv is None:
                    return None, b
                if o.mem.index:
                    return None, b
                if isinstance(bv, tuple):
                    return (bv[0], bv[1] + o.mem.disp), b
                return (bv + o.mem.disp) & MASK64, b

            def writeback(o, b, a):
                # pre-index: base = addr; post-index: base += imm operand
                if ins.writeback:
                    if ops[-1].type == arm64.ARM64_OP_IMM:  # post-index
                        bv = regs.get(b)
                        if bv is not None:
                            imm = ops[-1].imm
                            regs[b] = (bv[0], bv[1] + imm) if isinstance(bv, tuple) else bv + imm
                    elif a is not None:
                        regs[b] = a

            if m == "adrp" or m == "adr":
                setr(0, ops[1].imm)
            elif m in ("add", "sub") and len(ops) == 3 and ops[2].type == arm64.ARM64_OP_IMM:
                v = val(1)
                imm = ops[2].imm << (ops[2].shift.value if ops[2].shift.type else 0)
                if m == "sub":
                    imm = -imm
                if v is None:
                    setr(0, None)
                elif isinstance(v, tuple):
                    setr(0, (v[0], v[1] + imm))
                else:
                    setr(0, v + imm)
            elif m == "mov" and len(ops) == 2:
                if ops[1].type == arm64.ARM64_OP_IMM:
                    setr(0, ops[1].imm)
                elif names[1] is not None:
                    setr(0, val(1), prov.get(names[1]))
                else:
                    setr(0, None)
            elif m == "movz" and ops[1].type == arm64.ARM64_OP_IMM:
                setr(0, ops[1].imm << (ops[1].shift.value if ops[1].shift.type else 0))
            elif m == "movk":
                v = val(0)
                if isinstance(v, int):
                    sh = ops[1].shift.value if ops[1].shift.type else 0
                    setr(0, (v & ~(0xFFFF << sh)) | (ops[1].imm << sh))
                else:
                    setr(0, None)
            elif m == "orr" and len(ops) == 3 and names[1] == "xzr" and ops[2].type == arm64.ARM64_OP_IMM:
                setr(0, ops[2].imm)
            elif m in ("ldr", "ldrb", "ldrh", "ldrsw", "ldur", "ldurb", "ldurh", "ldp", "ldpsw") and \
                    any(o.type == arm64.ARM64_OP_MEM for o in ops):
                mi = next(i for i, o in enumerate(ops) if o.type == arm64.ARM64_OP_MEM)
                a, b = addr_of(ops[mi])
                bv = regs.get(b)
                for k in range(mi):
                    if names[k] is None:  # FP register
                        continue
                    wide = not ins.reg_name(ops[k].reg).startswith("w")
                    sz = {"ldrb": 1, "ldurb": 1, "ldrh": 2, "ldurh": 2, "ldrsw": 4, "ldpsw": 4}.get(m, 8 if wide else 4)
                    ea = None if a is None else (a[0], a[1] + k * sz) if isinstance(a, tuple) else a + k * sz
                    v = None
                    if isinstance(ea, tuple):
                        e = frame.get(ea)
                        v = e[0] if e else None
                    elif ea is not None:
                        hit = mem_read(self.mem, ea, sz)
                        if hit[1] is not None:
                            v = hit[0]
                        elif sz == 8 and ea in img.rel:
                            v = img.rel[ea]
                        elif self.zero_bss and img.is_bss(ea):
                            v = 0  # static constructors run on zero-filled .bss
                        elif not img.is_bss(ea) and img.seg(ea) and img.seg(ea)[0] != 0:
                            raw = img.read(ea, sz)
                            if raw is not None and len(raw) == sz:
                                v = int.from_bytes(raw, "little")
                    disp = ops[mi].mem.disp + k * sz
                    setr(k, v, (bv, disp))
                writeback(ops[mi], b, a)
            elif m in ("str", "strb", "strh", "stur", "sturb", "sturh", "stp") and \
                    any(o.type == arm64.ARM64_OP_MEM for o in ops):
                mi = next(i for i, o in enumerate(ops) if o.type == arm64.ARM64_OP_MEM)
                a, b = addr_of(ops[mi])
                for k in range(mi):
                    rn = ins.reg_name(ops[k].reg)
                    if names[k] is None:
                        sz = {"s": 4, "d": 8, "q": 16, "h": 2, "b": 1}.get(rn[0], 8)
                        v = None
                    else:
                        sz = {"strb": 1, "sturb": 1, "strh": 2, "sturh": 2}.get(m, 4 if rn.startswith("w") else 8)
                        v = regs.get(names[k])
                    if a is None:
                        continue
                    ea = (a[0], a[1] + k * sz) if isinstance(a, tuple) else a + k * sz
                    if isinstance(ea, tuple):
                        frame[ea] = (v, sz, ins.address)
                    else:
                        self.mem[ea] = (v, sz, ins.address)
                        stores.append((ins.address, ea, v, sz))
                writeback(ops[mi], b, a)
            elif m in ("bl", "blr", "b", "br") and (m.startswith("bl") or ins.address + 4 >= start + size
                                                     or m == "br"):
                if m == "b" and ops[0].type == arm64.ARM64_OP_IMM and start <= ops[0].imm < start + size:
                    continue  # local branch
                if m in ("bl", "b"):
                    target = ops[0].imm
                    slot = None
                else:
                    target = None
                    p = prov.get(names[0])
                    slot = p[1] if p else None
                args = {r: regs.get(r) for r in ("x0", "x1", "x2", "x3", "x4", "x5", "x6", "x7")}
                calls.append({"pc": ins.address, "target": target, "slot": slot, "args": args,
                              "frame": dict(frame), "tail": m in ("b", "br")})
                for r in CALL_CLOBBER:
                    regs.pop(r, None)
                    prov.pop(r, None)
            elif m in ("ret", "b.eq", "b.ne", "cbz", "cbnz", "tbz", "tbnz", "b") or m.startswith("b."):
                pass
            elif m.startswith(("cmp", "cmn", "tst", "fcmp", "nop", "prfm", "dmb", "dsb", "isb", "hint")):
                pass
            else:
                # any other instruction writing a general register makes it unknown
                if ops and ops[0].type == arm64.ARM64_OP_REG and names[0] is not None and \
                        not m.startswith(("st", "f")) or (m.startswith("f") and names and names[0]):
                    setr(0, None)
                    if m in ("ldp", "ldpsw") and len(names) > 1:
                        setr(1, None)
        return calls, stores, frame


def mem_read(mem, a, sz):
    """Read sz bytes at a from emulated stores, also out of a wider store that covers it.
    Returns (value, store pc) or (None, None)."""
    e = mem.get(a)
    if e and e[1] == sz:
        return e[0], e[2]
    for k in range(0, 16):
        e = mem.get(a - k)
        if e and e[1] >= k + sz and (k or e[1] > sz):
            if e[0] is None:
                return None, e[2]
            return (e[0] >> (8 * k)) & ((1 << (8 * sz)) - 1), e[2]
    return None, None


def load_functions():
    rows = list(csv.reader(open(os.path.join(ROOT, "data", "functions.csv"), newline="")))
    return rows[0], rows[1:]


# Registration record lists. Static constructors push records onto these lists; one function
# walks every list and makes the engine calls. The layouts are read off that walker's loads.
#   kind: (engine vtable offset, {field: (offset, size)}, next offset)
FP = 0x28  # sizeof(asSFuncPtr) here: 25-byte union padded to 32, then the flag byte
LISTS = {
    "Namespace": (0x168, {"ns": (0x00, 8)}, 0x08),
    "ObjectType": (0x098, {"ns": (0x00, 8), "obj": (0x08, 8), "size": (0x10, 4), "flags": (0x14, 4)}, 0x18),
    "Funcdef": (0x118, {"ns": (0x00, 8), "decl": (0x08, 8)}, 0x10),
    "ObjectProperty": (0x0A0, {"ns": (0x00, 8), "obj": (0x08, 8), "decl": (0x10, 8), "offset": (0x18, 4)}, 0x20),
    "ObjectBehaviour": (0x0B0, {"ns": (0x00, 8), "obj": (0x08, 8), "fp": (0x10, FP), "decl": (0x38, 8),
                                "behaviour": (0x40, 4), "callconv": (0x44, 4)}, 0x48),
    "ObjectMethod": (0x0A8, {"ns": (0x00, 8), "obj": (0x08, 8), "fp": (0x10, FP), "decl": (0x38, 8),
                             "callconv": (0x40, 4)}, 0x48),
    "GlobalFunction": (0x050, {"ns": (0x00, 8), "fp": (0x08, FP), "decl": (0x30, 8)}, 0x38),
    "GlobalProperty": (0x070, {"ns": (0x00, 8), "decl": (0x08, 8), "ptr": (0x10, 8)}, 0x18),
}
SLOT_KIND = {v[0]: k for k, v in LISTS.items()}
# The walker passes these calling conventions itself (mov w3, wzr for global functions).
FIXED_CALLCONV = {"GlobalFunction": 0}
WALKER = "_ZN2as7Manager10initializeEv"  # the function that drains the lists into the engine

CALLCONV = ["asCALL_CDECL", "asCALL_STDCALL", "asCALL_THISCALL_ASGLOBAL", "asCALL_THISCALL",
            "asCALL_CDECL_OBJLAST", "asCALL_CDECL_OBJFIRST", "asCALL_GENERIC",
            "asCALL_THISCALL_OBJLAST", "asCALL_THISCALL_OBJFIRST"]
BEHAVIOUR = ["asBEHAVE_CONSTRUCT", "asBEHAVE_LIST_CONSTRUCT", "asBEHAVE_DESTRUCT", "asBEHAVE_FACTORY",
             "asBEHAVE_LIST_FACTORY", "asBEHAVE_ADDREF", "asBEHAVE_RELEASE", "asBEHAVE_GET_WEAKREF_FLAG",
             "asBEHAVE_TEMPLATE_CALLBACK", "asBEHAVE_GETREFCOUNT", "asBEHAVE_SETGCFLAG",
             "asBEHAVE_GETGCFLAG", "asBEHAVE_ENUMREFS", "asBEHAVE_RELEASEREFS"]

# asIScriptEngine vtable offsets (stock 2.35.0 order; checked against the game's asCScriptEngine
# vtable, where GetSizeOfPrimitiveType, GetTypeInfoById and SetTranslateAppExceptionCallback sit in
# slots 54, 55 and 88 as in the stock header). Value: (kind, argument registers).
ENGINE_SLOTS = {
    0x050: ("GlobalFunction", {"decl": "x1", "fp": "x2", "callconv": "x3"}),
    0x070: ("GlobalProperty", {"decl": "x1", "ptr": "x2"}),
    0x098: ("ObjectType", {"obj": "x1", "size": "x2", "flags": "x3"}),
    0x0A0: ("ObjectProperty", {"obj": "x1", "decl": "x2", "offset": "x3"}),
    0x0A8: ("ObjectMethod", {"obj": "x1", "decl": "x2", "fp": "x3", "callconv": "x4"}),
    0x0B0: ("ObjectBehaviour", {"obj": "x1", "behaviour": "x2", "decl": "x3", "fp": "x4", "callconv": "x5"}),
    0x0B8: ("Interface", {"obj": "x1"}),
    0x0C0: ("InterfaceMethod", {"obj": "x1", "decl": "x2"}),
    0x0D8: ("StringFactory", {"obj": "x1"}),
    0x0E8: ("DefaultArrayType", {"obj": "x1"}),
    0x0F8: ("Enum", {"obj": "x1"}),
    0x100: ("EnumValue", {"obj": "x1", "decl": "x2", "value": "x3"}),
    0x118: ("Funcdef", {"decl": "x1"}),
    0x130: ("Typedef", {"obj": "x1", "decl": "x2"}),
    0x168: ("Namespace", {"ns": "x1"}),
}
# Kinds whose string arguments must look like a declaration for a direct call to count; other
# classes have virtual methods at the same offsets (layout objects, for example).
_DECL_RE = re.compile(r"^[\w:<>@&\[\], ]*?[\w\]>@&]\s*[&@]?\s*~?\w+\s*\(.*\)[\w ]*$")
_PROP_RE = re.compile(r"^(const\s+)?[\w:<>@]+[&@]?\s+\w+$")


def find_list_heads(img, size, walker):
    """Map list head address -> kind by reading the walker: each loop loads its head through the GOT,
    then calls SetDefaultNamespace (0x168) and one engine method, which gives the kind."""
    heads = {}
    order = []
    adrp = {}
    insns = list(img.disasm(walker, size[walker]))
    for k, ins in enumerate(insns):
        if ins.mnemonic == "adrp":
            adrp[ins.operands[0].reg] = ins.operands[1].imm
        elif ins.mnemonic == "ldr" and len(ins.operands) == 2 and ins.operands[1].type == arm64.ARM64_OP_MEM:
            mo = ins.operands[1].mem
            # a list loop starts: ldr xG, [GOT]; ldr xR, [xG]; cbz xR, <after loop>
            nxt = insns[k + 1:k + 3]
            is_loop = len(nxt) == 2 and nxt[0].mnemonic == "ldr" and \
                nxt[0].operands[1].mem.base == ins.operands[0].reg and nxt[0].operands[1].mem.disp == 0 and \
                nxt[1].mnemonic == "cbz" and nxt[1].operands[0].reg == nxt[0].operands[0].reg
            if mo.base in adrp and adrp[mo.base] + mo.disp in img.rel and is_loop:
                head = img.rel[adrp[mo.base] + mo.disp]
                order.append(head)
                heads[head] = "Namespace"
            elif order and mo.disp in SLOT_KIND and mo.disp != 0x168 and heads[order[-1]] == "Namespace":
                heads[order[-1]] = SLOT_KIND[mo.disp]
            adrp.pop(ins.operands[0].reg, None)
    return heads


def walk_lists(img, size, walker):
    """Emulate every static constructor in .init_array order, then follow each list from its head."""
    mem = {}
    emu = Emu(img, mem, zero_bss=True)
    for f in img.init_array:
        emu.run(f, size.get(f, 0))
    heads = find_list_heads(img, size, walker)
    records = []
    broken = []
    for head, kind in heads.items():
        _, fields, nxt = LISTS[kind]
        rec = mem_read(mem, head, 8)[0]
        seen = set()
        while isinstance(rec, int) and rec and rec not in seen:
            seen.add(rec)
            r = {"kind": kind, "record": rec}
            for name, (off, sz) in fields.items():
                if name == "fp":
                    r["fp"] = tuple(mem_read(mem, rec + off + o, s)[0] for o, s in ((0, 8), (8, 8), (0x20, 1)))
                    r["fp_site"] = mem_read(mem, rec + off, 8)[1]
                else:
                    v, pc = mem_read(mem, rec + off, sz)
                    r[name] = v
                    if pc is not None and (name == "decl" or (name == "obj" and "site" not in r)):
                        r["site"] = pc  # the store of the declaration (type name for ObjectType)
            if "site" not in r:
                r["site"] = mem_read(mem, rec, 8)[1]
            if kind in FIXED_CALLCONV:
                r["callconv"] = FIXED_CALLCONV[kind]
            records.append(r)
            rec = mem_read(mem, rec + nxt, 8)[0]
        if rec != 0:
            broken.append((kind, head, rec))
    return heads, records, broken


def scan_direct(img, size, starts, walker):
    """Direct engine->Register*() calls (add-ons, typedefs). Candidate functions contain
    `ldr Xt, [Xn, #slot]; ... blr Xt` for a registration slot; a function counts as registering
    when at least one of its calls passes a string that reads as a script declaration."""
    w = img.words
    cand = set()
    for h, x in enumerate(w):
        if (x & 0xFFC00000) == 0xF9400000 and ((x >> 10) & 0xFFF) * 8 in ENGINE_SLOTS:
            rt = x & 31
            for k in range(1, 6):
                if h + k < len(w) and (w[h + k] & 0xFFFFFC1F) == 0xD63F0000 and ((w[h + k] >> 5) & 31) == rt:
                    cand.add(starts[bisect.bisect_right(starts, h * 4) - 1])
                    break
    cand.discard(walker)
    emu = Emu(img)
    out = []
    for f in sorted(cand):
        calls = emu.run(f, size[f])[0]
        rows = []
        strong = False
        ns = None
        for c in calls:
            if c["target"] is not None or c["slot"] not in ENGINE_SLOTS:
                continue
            kind, argmap = ENGINE_SLOTS[c["slot"]]
            a = c["args"]
            r = {"kind": kind, "site": c["pc"], "func": f}
            ok = True
            for name, reg in argmap.items():
                v = a.get(reg)
                if name in ("decl", "obj", "ns"):
                    s = img.cstr(v) if isinstance(v, int) else None
                    if s is None:
                        ok = False
                    r[name] = v
                elif name == "fp":
                    r["fp"] = read_fp(c["frame"], v, img)
                else:
                    r[name] = v & 0xFFFFFFFF if isinstance(v, int) else v
            if not ok:
                continue
            if kind == "Namespace":
                ns = r["ns"]
                rows.append(r)
                continue
            r["ns"] = ns
            d = img.cstr(r["decl"]) if "decl" in r else None
            if kind in ("GlobalFunction", "ObjectMethod", "ObjectBehaviour", "Funcdef", "InterfaceMethod") \
                    and d is not None and _DECL_RE.match(d):
                strong = True
            elif kind in ("GlobalProperty", "ObjectProperty") and d is not None and _PROP_RE.match(d):
                strong = True
            elif kind == "Typedef" and d is not None and re.match(r"^\w+$", d):
                strong = True
            rows.append(r)
        if strong:
            out.extend(rows)
    return out


def read_fp(frame, ref, img):
    """asSFuncPtr passed by reference: read ptr, adj and flag back from the caller's frame."""
    if not isinstance(ref, tuple):
        return (None, None, None)

    def at(o, sz):
        e = frame.get((ref[0], ref[1] + o))
        return e[0] if e and e[1] == sz else None
    flag = at(0x20, 1)
    if flag is None:
        e = frame.get((ref[0], ref[1] + 0x20))
        flag = e[0] & 0xFF if e and isinstance(e[0], int) else None
    return (at(0, 8), at(8, 8), flag)


# ---- declarations ---------------------------------------------------------------------------

_TOKEN = re.compile(r'\s*("(?:[^"\\]|\\.)*"|\'(?:[^\'\\]|\\.)*\'|::|[A-Za-z_]\w*|\d[\w.]*|.)')
_QUALS = {"const", "property", "explicit", "final", "override", "private", "protected", "shared",
          "external", "function"}


def tokenize(s):
    pos = 0
    toks = []
    while pos < len(s):
        m = _TOKEN.match(s, pos)
        if not m or not m.group(1):
            break
        toks.append(m.group(1))
        pos = m.end()
    return toks


def _split_top(toks, sep=","):
    parts, cur, depth = [], [], 0
    for t in toks:
        if t in "(<[":
            depth += 1
        elif t in ")>]":
            depth -= 1
        if t == sep and depth == 0:
            parts.append(cur)
            cur = []
        else:
            cur.append(t)
    if cur or parts:
        parts.append(cur)
    return parts


def parse_type(toks):
    """Script type tokens -> dict(const, name, tmpl, handle, array, ref, name_after)."""
    t = {"const": False, "name": "", "tmpl": None, "handle": 0, "array": 0, "ref": None, "pname": None,
         "extra": []}
    i = 0
    if i < len(toks) and toks[i] == "const":
        t["const"] = True
        i += 1
    name = ""
    while i < len(toks) and (toks[i] == "::" or re.match(r"^[A-Za-z_]\w*$|^\?$", toks[i])) and \
            (not name or name.endswith("::") or toks[i] == "::"):
        name += toks[i]
        i += 1
    t["name"] = name
    if i < len(toks) and toks[i] == "<":
        depth, j = 0, i
        while j < len(toks):
            depth += toks[j] == "<"
            depth -= toks[j] == ">"
            j += 1
            if depth == 0:
                break
        t["tmpl"] = " ".join(toks[i + 1:j - 1])
        i = j
    while i < len(toks):
        x = toks[i]
        if x == "[" and i + 1 < len(toks) and toks[i + 1] == "]":
            t["array"] += 1
            i += 2
        elif x == "@":
            t["handle"] += 1
            i += 1
        elif x == "&":
            t["ref"] = ""
            i += 1
            if i < len(toks) and toks[i] in ("in", "out", "inout"):
                t["ref"] = toks[i]
                i += 1
        elif x in ("const", "+"):
            t["extra"].append(x)
            i += 1
        else:
            break
    rest = toks[i:]
    if rest and re.match(r"^[A-Za-z_]\w*$", rest[0]):
        t["pname"] = rest[0]
        rest = rest[1:]
    t["rest"] = rest
    return t


def parse_decl(decl):
    """'ret name(params) quals' -> dict, or None when it is not a function declaration."""
    toks = tokenize(decl)
    if "(" not in toks:
        return None
    p = toks.index("(")
    depth, q = 0, p
    for q in range(p, len(toks)):
        depth += toks[q] == "("
        depth -= toks[q] == ")"
        if depth == 0:
            break
    if p == 0 or not re.match(r"^~?[A-Za-z_]\w*$", toks[p - 1]):
        return None
    name = toks[p - 1]
    ret = toks[:p - 1]
    if ret and ret[-1] == "~":
        ret, name = ret[:-1], "~" + name
    params = []
    inner = toks[p + 1:q]
    if inner and inner != ["void"]:
        for part in _split_top(inner):
            eq = _split_top(part, "=")
            params.append(parse_type(eq[0]))
    quals = [x for x in toks[q + 1:] if x in _QUALS]
    return {"ret": ret, "name": name, "params": params, "const": "const" in quals,
            "property": "property" in quals}


# ---- C++ names -----------------------------------------------------------------------------

# Script primitive -> Itanium builtin code (AArch64 LP64: int64 is long).
PRIMS = {"void": "v", "bool": "b", "int8": "a", "int16": "s", "int": "i", "int32": "i", "int64": "l",
         "uint8": "h", "uint16": "t", "uint": "j", "uint32": "j", "uint64": "m", "float": "f", "double": "d"}
STRINGS = {"string", "::string"}  # C++ class as::string (N2as6stringE in RTTI strings), not std::string
# Registered script value types whose C++ class is known, keyed by the qualified script name.
# Evidence: natives whose exact C++ signature is spelled out by a lambda typeinfo string
# (tools/name_lambdas.py), e.g. `void chr::SetLightVisibleAll(Handle handle, bool visible)` is
# `SetLightVisibleAll(wld::chr::ChrHandle, bool)`. See docs/NAME_PROVENANCE.md.
TYPE_MAP = {
    "chr::Handle": ("wld", "chr", "ChrHandle"),
    "as::Variable": ("as", "Variable"),
    "math::Vec3": ("math", "Vec3"),
}


class Mangler:
    """Itanium mangling for the small set of types used here, with the substitution table."""

    def __init__(self):
        self.subs = []

    def _ref(self, key):
        if key in self.subs:
            i = self.subs.index(key)
            return "S_" if i == 0 else "S%s_" % _base36(i - 1)
        return None

    def _add(self, key):
        if key not in self.subs:
            self.subs.append(key)

    def as_string(self):
        """as::string, the game's C++ class behind the script type `string`."""
        return self.qualified(("as", "string"))

    def qualified(self, parts):
        """A class in namespaces: N <prefix or substitution> <name> E, adding each prefix."""
        full = "::".join(parts)
        r = self._ref(full)
        if r:
            return r
        k = len(parts) - 1
        while k > 0 and not self._ref("::".join(parts[:k])):
            k -= 1
        s = "N" + (self._ref("::".join(parts[:k])) if k else "")
        for i in range(k, len(parts)):
            s += "%d%s" % (len(parts[i]), parts[i])
            self._add("::".join(parts[:i + 1]))
        return s + "E"

    def type(self, t):
        """t: ("prim", code) | ("string",) | ("const", t) | ("ref", t) | ("ptr", t)."""
        if t[0] == "prim":
            return t[1]
        if t[0] == "string":
            return self.as_string()
        if t[0] == "class":
            return self.qualified(t[1])
        key = repr(t)
        r = self._ref(key)
        if r:
            return r
        inner = self.type(t[1])
        s = {"const": "K", "ref": "R", "ptr": "P"}[t[0]] + inner
        self._add(key)
        return s

    def function(self, scope, name, params, const=False, local=False):
        """scope: list of namespace/class names enclosing the function.
        local: a file-local (static) function in the global namespace."""
        if local:
            s = "_ZL%d%s" % (len(name), name)
        elif not scope:
            s = "_Z%d%s" % (len(name), name)
        else:
            s = "_ZN" + ("K" if const else "")
            for i, part in enumerate(scope):
                s += "%d%s" % (len(part), part)
                self._add("::".join(scope[:i + 1]))
            s += "%d%sE" % (len(name), name)
        if not params:
            return s + "v"
        return s + "".join(self.type(p) for p in params)


def _base36(n):
    digits = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ"
    s = ""
    while True:
        s = digits[n % 36] + s
        n //= 36
        if not n:
            return s


def resolve_type(name, ns, objtypes):
    """Qualified script name of a registered object type as seen from namespace ns, or None.
    Like the script engine: the current namespace first, then each parent namespace."""
    if name.startswith("::"):
        return name[2:] if name[2:] in objtypes else None
    scope = [x for x in (ns or "").split("::") if x]
    for k in range(len(scope), -1, -1):
        q = "::".join(scope[:k] + [name])
        if q in objtypes:
            return q
    return None


def cxx_param(p, typedefs, ns=None, objtypes=()):
    """Script parameter -> C++ type tuple, or (None, reason) when the mapping is not certain."""
    if p["tmpl"] or p["handle"] or p["array"] or p["extra"]:
        return None, "template, handle or array parameter"
    q = resolve_type(p["name"], ns, objtypes)
    if q in TYPE_MAP:
        t = ("class", TYPE_MAP[q])
        if p["ref"] is None:
            return t, None
        if p["const"] and p["ref"] in ("", "in"):
            return ("ref", ("const", t)), None
        if not p["const"] and p["ref"] in ("", "out", "inout"):
            return ("ref", t), None
        return None, "reference kind of '%s' not certain" % p["name"]
    base = typedefs.get(p["name"], p["name"])
    if base in PRIMS:
        if base == "void":
            return None, "void parameter"
        t = ("prim", PRIMS[base])
        if p["ref"] is None:
            return t, None
        if p["const"] and p["ref"] in ("", "in"):
            return ("ref", ("const", t)), None
        if not p["const"] and p["ref"] in ("", "out", "inout"):
            return ("ref", t), None
        return None, "reference kind of '%s' not certain" % p["name"]
    if base in STRINGS:
        t = ("string",)
        if p["ref"] is None:
            return None, "string passed by value"
        if p["const"] and p["ref"] in ("", "in"):
            return ("ref", ("const", t)), None
        if not p["const"] and p["ref"] in ("", "out", "inout"):
            return ("ref", t), None
        return None, "reference kind of string not certain"
    return None, "parameter type '%s' has no known C++ type" % p["name"]


def derive_name(r, decl, ns, obj, typedefs, objtypes=(), local=False):
    """Mangled C++ name for a native, or (None, reason).
    local: name a global function as a file-local function in the global namespace."""
    d = parse_decl(decl)
    if d is None:
        return None, "declaration not parsed"
    cc = r.get("callconv")
    if cc == 6:
        return None, "asCALL_GENERIC wrapper"
    if r["kind"] == "GlobalFunction":
        if cc != 0:
            return None, "calling convention %s" % cc
        scope = [x for x in (ns or "").split("::") if x]
        const = False
        # A script namespace named after a registered class holds that class's static members.
        if local and (ns or "") not in objtypes:
            scope = []
        else:
            local = False
    elif r["kind"] == "ObjectMethod":
        local = False
        if cc != 3:
            return None, "%s: the native is a free function taking the object" % CALLCONV[cc] \
                if isinstance(cc, int) and cc < len(CALLCONV) else "calling convention not resolved"
        if not obj or not re.match(r"^\w+$", obj):
            return None, "object type is not a plain class name"
        scope = [x for x in (ns or "").split("::") if x] + [obj]
        const = d["const"]
        if re.match(r"^op[A-Z]", d["name"]):
            return None, "operator method; the C++ name may be an operator"
    else:
        return None, None
    if not re.match(r"^[A-Za-z_]\w*$", d["name"]):
        return None, "function name"
    params = []
    for p in d["params"]:
        t, why = cxx_param(p, typedefs, ns, objtypes)
        if t is None:
            return None, why
        params.append(t)
    return Mangler().function(scope, d["name"], params, const, local), None


# ---- output ------------------------------------------------------------------------------

# AngelScript itself and its add-ons; natives here belong to the library and are not named here.
LIBRARY_RANGE = (0xB0000, 0x190000)
# Script namespaces whose natives are named while they are decompiled in src/; unnamed rows
# there are left for that work.
HAND_NAMED_NS = ("math",)
API_CSV = os.path.join(paths.TABLES, "script_api.csv")
API_HEADER = ["Address", "Kind", "Namespace", "ObjectType", "Declaration", "CallConv", "CallSite",
              "Detail", "Name", "Notes"]


def native_of(r):
    """(address or None, note) for the native behind a registration's asSFuncPtr."""
    if "fp" not in r:
        return None, ""
    ptr, adj, flag = r["fp"]
    if ptr is None or flag is None:
        return None, "function pointer not resolved"
    if flag == 3 and adj is not None and adj & 1:
        return None, "virtual method, vtable offset %#x" % ptr
    if flag not in (1, 2, 3):
        return None, "asSFuncPtr flag %s" % flag
    if not ptr:
        return None, "null function pointer"
    return ptr, ""


def const_value(img, decl, ptr, typedefs):
    """Value of a `const <primitive> NAME` global property whose storage is in read-only data."""
    m = re.match(r"^const\s+(\w+)\s+\w+$", decl or "")
    if not m or not (img.rodata[0] <= ptr < img.rodata[0] + img.rodata[1]):
        return None
    t = typedefs.get(m.group(1), m.group(1))
    fmt = {"int": "<i", "int32": "<i", "uint": "<I", "uint32": "<I", "int8": "<b", "uint8": "<B",
           "int16": "<h", "uint16": "<H", "int64": "<q", "uint64": "<Q", "float": "<f", "double": "<d",
           "bool": "<?"}.get(t)
    if not fmt:
        return None
    raw = img.read(ptr, struct.calcsize(fmt))
    if raw is None:
        return None
    v = struct.unpack(fmt, raw)[0]
    return repr(v) if isinstance(v, float) else str(v)


def collect(img, rows):
    size = {int(r[0], 16) - BASE: int(r[2]) for r in rows}
    starts = sorted(size)
    walker = next((int(r[0], 16) - BASE for r in rows if r[3] == WALKER), None)
    if walker is None:
        sys.exit(f"{WALKER} is not in data/functions.csv; set WALKER to the function that registers the script API")
    heads, recs, broken = walk_lists(img, size, walker)
    for r in recs:
        r["source"] = "list"
    direct = scan_direct(img, size, starts, walker)
    for r in direct:
        r["source"] = "call"
    return recs + direct, broken, size


def object_types(regs, s):
    """Qualified script names of the registered object types."""
    out = set()
    for r in regs:
        if r["kind"] == "ObjectType" and s(r.get("obj")):
            ns = s(r.get("ns")) or ""
            out.add((ns + "::" if ns else "") + s(r["obj"]))
    return out


def typemap_types(decl, ns, objtypes):
    """Script types of a declaration's parameters that were mapped through TYPE_MAP."""
    d = parse_decl(decl)
    return sorted({q for q in (resolve_type(p["name"], ns, objtypes) for p in d["params"]) if q in TYPE_MAP})


def build(img, header, rows):
    regs, broken, size = collect(img, rows)
    s = lambda v: img.cstr(v) if isinstance(v, int) else None  # noqa: E731
    typedefs = {s(r["obj"]): s(r["decl"]) for r in regs if r["kind"] == "Typedef"}
    objtypes = object_types(regs, s)
    by_addr = {int(r[0], 16) - BASE: r for r in rows}
    out = []
    for r in regs:
        kind = r["kind"]
        ns, obj, decl = s(r.get("ns")), s(r.get("obj")), s(r.get("decl"))
        if kind == "Namespace":
            decl = None
        cc = r.get("callconv")
        detail = []
        notes = []
        if kind == "ObjectType":
            detail.append("size=%#x flags=%#x" % (r.get("size") or 0, r.get("flags") or 0))
        elif kind == "ObjectProperty":
            detail.append("offset=%#x" % (r.get("offset") or 0))
        elif kind == "GlobalProperty":
            if isinstance(r.get("ptr"), int):
                detail.append("ptr=%#x" % (BASE + r["ptr"]))
                v = const_value(img, decl, r["ptr"], typedefs)
                if v is not None:
                    detail.append("value=%s" % v)
            else:
                notes.append("property pointer not resolved")
        elif kind == "ObjectBehaviour":
            b = r.get("behaviour")
            detail.append(BEHAVIOUR[b] if isinstance(b, int) and b < len(BEHAVIOUR) else "behaviour=%s" % b)
        elif kind == "Typedef":
            detail.append("= %s" % decl)
            decl = None
        elif kind == "EnumValue":
            detail.append("value=%s" % r.get("value"))
        if r["source"] == "call":
            detail.append("direct call in %#x" % (BASE + r["func"]))
        addr, why = native_of(r)
        if why:
            notes.append(why)
        if "fp" in r and r["fp"][2] == 1 and cc != 6:
            notes.append("asSFuncPtr flag 1")
        if addr is not None and addr not in by_addr:
            notes.append("native is not a function start")
        if kind in ("GlobalFunction", "ObjectMethod", "ObjectBehaviour") and cc is None:
            notes.append("calling convention not resolved")
        out.append({"r": r, "addr": addr, "kind": kind, "ns": ns or "", "obj": obj or "", "decl": decl or "",
                    "cc": CALLCONV[cc] if isinstance(cc, int) and cc < len(CALLCONV) else ("" if cc is None else str(cc)),
                    "site": r.get("site"), "detail": detail, "notes": notes, "name": ""})

    # names: derive, then drop anything ambiguous
    regs_at = {}
    for o in out:
        if o["addr"] is not None:
            regs_at.setdefault(o["addr"], []).append(o)
    cand = {}
    for o in out:
        if o["addr"] is None or o["kind"] not in ("GlobalFunction", "ObjectMethod"):
            continue
        name, why = derive_name(o["r"], o["decl"], o["ns"], o["obj"], typedefs, objtypes, local=True)
        if name is None:
            if why:
                o["notes"].append("not named: " + why)
            continue
        o["cand"] = name
        o["local"] = name.startswith("_ZL")
        # The namespaced form used before; rows still carrying it are renamed.
        o["old"] = derive_name(o["r"], o["decl"], o["ns"], o["obj"], typedefs, objtypes)[0]
        cand.setdefault(name, set()).add(o["addr"])
    existing = {r[3]: int(r[0], 16) - BASE for r in rows if r[3]}
    names = {}
    for o in out:
        name = o.get("cand")
        if not name:
            continue
        a = o["addr"]
        row = by_addr.get(a)
        why = None
        if len({(x["kind"], x["ns"], x["obj"], x["decl"]) for x in regs_at[a]}) > 1:
            why = "native shared by %d registrations" % len(regs_at[a])
        elif len(cand[name]) > 1 and not o["local"]:
            why = "derived name shared by %d natives" % len(cand[name])
        elif LIBRARY_RANGE[0] <= a < LIBRARY_RANGE[1]:
            why = "native in the AngelScript library range"
        elif row is None:
            why = "native is not a function start"
        elif row[1] == "L":
            why = "library row"
        elif o["ns"].split("::")[0] in HAND_NAMED_NS and row[3] != name:
            why = "namespace %s is named by hand with the decompiled code" % o["ns"]
        elif row[3] and row[3] != name and (row[3] != o["old"] or row[1] in "OmM"):
            why = "row already named %s" % row[3]
        elif name in existing and existing[name] != a and not o["local"]:
            why = "name already used at %#x" % (BASE + existing[name])
        if why:
            o["notes"].append("candidate %s not applied: %s" % (name, why))
            continue
        o["name"] = name
        names[a] = name
        via = typemap_types(o["decl"], o["ns"], objtypes)
        if via:
            o["notes"].append("parameter types via TYPE_MAP: %s" % ", ".join(via))
    out.sort(key=lambda o: (o["site"] or 0, o["kind"]))
    return out, names, broken


def write_api(out):
    os.makedirs(paths.TABLES, exist_ok=True)
    with open(API_CSV, "w", newline="\n", encoding="utf-8") as f:
        w = csv.writer(f, lineterminator="\n")
        w.writerow(API_HEADER)
        for o in out:
            w.writerow(["%#x" % (BASE + o["addr"]) if o["addr"] is not None else "", o["kind"], o["ns"], o["obj"],
                        o["decl"], o["cc"], "%#x" % (BASE + o["site"]) if o["site"] is not None else "",
                        "; ".join(o["detail"]), o["name"], "; ".join(o["notes"])])


def apply_names(header, rows, names):
    n = 0
    for r in rows:
        a = int(r[0], 16) - BASE
        if a in names and r[3] != names[a]:
            r[3] = names[a]
            n += 1
    with open(os.path.join(ROOT, "data", "functions.csv"), "w", newline="\n") as f:
        w = csv.writer(f, lineterminator="\n")
        w.writerow(header)
        w.writerows(rows)
    return n


_CXX_PRIM = {"v": "void", "b": "bool", "a": "signed char", "s": "short", "i": "int", "l": "long",
             "h": "unsigned char", "t": "unsigned short", "j": "unsigned int", "m": "unsigned long",
             "f": "float", "d": "double"}


def _cxx_type(t):
    if t[0] == "prim":
        return _CXX_PRIM[t[1]]
    if t[0] == "string":
        return "::as::string"
    if t[0] == "class":
        return "::" + "::".join(t[1])
    if t[0] == "const":
        return _cxx_type(t[1]) + " const"
    return _cxx_type(t[1]) + {"ref": "&", "ptr": "*"}[t[0]]


def verify_mangling(img, out, typedefs):
    """Compile every applied name as a C++ definition with clang and compare the symbols."""
    import subprocess
    import tempfile
    src = ["namespace as { class string; }"]
    objtypes = {(o["ns"] + "::" if o["ns"] else "") + o["obj"] for o in out if o["kind"] == "ObjectType"}
    classes = {}
    frees = []
    want = set()
    class_keys = {(tuple(x for x in o["ns"].split("::") if x), o["obj"]) for o in out
                  if o["name"] and o["kind"] == "ObjectMethod"}
    for o in out:
        if not o["name"]:
            continue
        d = parse_decl(o["decl"])
        params = ", ".join(_cxx_type(cxx_param(p, typedefs, o["ns"], objtypes)[0]) for p in d["params"])
        nss = [x for x in o["ns"].split("::") if x]
        want.add(o["name"])
        if o["kind"] != "ObjectMethod" and nss and (tuple(nss[:-1]), nss[-1]) in class_keys:
            # a script namespace named after a class: same mangling as a static member
            classes.setdefault((tuple(nss[:-1]), nss[-1]), set()).add("static void %s(%s);" % (d["name"], params))
            frees.append((nss[:-1], None, "void %s::%s(%s) {}" % (nss[-1], d["name"], params)))
        elif o["kind"] == "ObjectMethod":
            classes.setdefault((tuple(nss), o["obj"]), set()).add(
                "void %s(%s)%s;" % (d["name"], params, " const" if d["const"] else ""))
            frees.append((nss, None, "void %s::%s(%s)%s {}" % (o["obj"], d["name"], params,
                                                              " const" if d["const"] else "")))
        elif o["name"].startswith("_ZL"):
            frees.append(([], None, "__attribute__((used)) static void %s(%s) {}" % (d["name"], params)))
        else:
            frees.append((nss, None, "void %s(%s) {}" % (d["name"], params)))
    wrap = lambda nss, body: "".join("namespace %s { " % n for n in nss) + body + " }" * len(nss)  # noqa: E731
    for parts in TYPE_MAP.values():  # declared first; complete here unless script methods define it
        src.insert(1, wrap(list(parts[:-1]), "struct %s%s;" % (
            parts[-1], "" if (tuple(parts[:-1]), parts[-1]) in classes else " {}")))
    for (nss, cls), methods in sorted(classes.items()):
        src.append(wrap(list(nss), "struct %s { %s };" % (cls, " ".join(sorted(methods)))))
    for nss, body in dict.fromkeys((tuple(n), b) for n, _, b in frees):
        src.append(wrap(list(nss), body))
    zig = os.path.join(paths.COMPILERS, "zig-windows-x86_64-0.9.1", "zig.exe")
    with tempfile.TemporaryDirectory() as tmp:
        cpp = os.path.join(tmp, "m.cpp")
        obj = os.path.join(tmp, "m.o")
        open(cpp, "w").write("\n".join(src) + "\n")
        p = subprocess.run([zig, "clang", "--target=aarch64-linux-gnu", "-c", "-o", obj, cpp],
                           capture_output=True, text=True)
        if p.returncode:
            print(p.stderr[:3000])
            return False
        import io
        with open(obj, "rb") as f:
            e = ELFFile(io.BytesIO(f.read()))
        got = {s.name for s in e.get_section_by_name(".symtab").iter_symbols()
               if s["st_info"]["type"] == "STT_FUNC" and s["st_shndx"] != "SHN_UNDEF"}
    missing, extra = want - got, got - want
    print("mangling check: %d names, %d differ from clang" % (len(want), len(missing)))
    for n in sorted(missing)[:20]:
        print("  ours only:", n)
    for n in sorted(extra)[:20]:
        print("  clang only:", n)
    return not missing and not extra


def show_site(img, site, before=12, after=4):
    """Raw disassembly around a site; adrp+add pairs are annotated with what they point at."""
    start = max(0, site - before * 4)
    page = {}
    for ins in img.disasm(start, (before + after + 1) * 4):
        mark = "=>" if ins.address == site else "  "
        extra = ""
        if ins.mnemonic == "adrp":
            page[ins.operands[0].reg] = ins.operands[1].imm
        elif ins.mnemonic == "add" and len(ins.operands) == 3 and ins.operands[2].type == arm64.ARM64_OP_IMM \
                and ins.operands[1].reg in page:
            v = page[ins.operands[1].reg] + ins.operands[2].imm
            s = img.cstr(v) if v >= img.rodata[0] else None
            extra = "    ; %s" % (repr(s) if s is not None else "%#x" % (BASE + v))
        print("%s %#x: %s %s%s" % (mark, BASE + ins.address, ins.mnemonic, ins.op_str, extra))


def main():
    import argparse
    from collections import Counter
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--apply", action="store_true", help="write the derived names into data/functions.csv")
    ap.add_argument("--show", metavar="CALLSITE", help="disassemble around one call site")
    ap.add_argument("--verify", action="store_true", help="check the mangled names against clang")
    a = ap.parse_args()
    img = Image()
    if a.show:
        show_site(img, int(a.show, 16) - (BASE if int(a.show, 16) >= BASE else 0))
        return
    header, rows = load_functions()
    out, names, broken = build(img, header, rows)
    write_api(out)
    for kind, head, rec in broken:
        print("list %s at %#x ends on an unresolved link %s" % (kind, BASE + head, rec))
    kinds = Counter(o["kind"] for o in out)
    resolved = sum(1 for o in out if o["addr"] is not None)
    with_fp = sum(1 for o in out if "fp" in o["r"])
    print("registrations: %d (%s)" % (len(out), ", ".join("%s %d" % kv for kv in kinds.most_common())))
    print("with a function pointer: %d, resolved: %d, named: %d" % (with_fp, resolved, len(names)))
    if a.verify:
        s = lambda v: img.cstr(v) if isinstance(v, int) else None  # noqa: E731
        typedefs = {s(o["r"]["obj"]): s(o["r"]["decl"]) for o in out if o["kind"] == "Typedef"}
        if not verify_mangling(img, out, typedefs):
            sys.exit(1)
    if a.apply:
        print("names written: %d" % apply_names(header, rows, names))


if __name__ == "__main__":
    main()


