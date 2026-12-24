#!/usr/bin/env python3
"""Check compiled functions against the original main, one function at a time.

  python tools/check.py                 # check every named function that exists in build/obj
  python tools/check.py --gate          # check O/m/M rows; print the one-line gate result
  python tools/check.py --promote       # mark U rows that pass as O in data/functions.csv
  python tools/check.py --promote-addr 0x7100... [...]  # the same, for these rows only
                                        # (a 1.0.0 address is translated to 1.0.1, with a warning)
  python tools/check.py -f <name|addr>  # show a side-by-side diff for one function
  python tools/check.py --similarity    # also score U functions that do not match (build/check_report.json)

A function passes when every instruction is identical and every relocation resolves
to the same place as in the original:
  * calls/branches  -> the callee's address from functions.csv, or the game's PLT import stub
  * data references -> read-only bytes identical at the original's target (strings, constants)
  * GOT accesses    -> resolved through main's dynamic relocations
References that cannot be resolved yet (unnamed callee, writable data, no data map) are
reported as "unverified"; they never hide an instruction difference.
"""
import argparse
import array
import csv
import difflib
import glob
import json
import os
import re
import struct
import sys

from elftools.elf.elffile import ELFFile
from elftools.elf.relocation import RelocationSection

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from paths import FUNCTIONS_CSV, MAIN_ELF, VERSION  # noqa: E402
CSV_PATH = FUNCTIONS_CSV
CSV_100 = os.path.join(ROOT, "data", "functions_100.csv")
OBJ_DIR = os.path.join(ROOT, "build", "obj")
# Written by configure.py: the objects of the current build (stale ones in build/obj are ignored).
OBJ_LIST = os.path.join(ROOT, "build", "check_objects.txt")
BASE = 0x7100000000

CALL = {282, 283}
PAGE = {275, 276}
GOT_PAGE = {311}
LO12_SCALE = {277: 1, 278: 1, 284: 2, 285: 4, 286: 8, 299: 16}
GOT_LO12 = {312}
PREL19 = {273}
IMM_MASK = {
    282: 0x03FFFFFF, 283: 0x03FFFFFF, 275: 0x60FFFFE0, 276: 0x60FFFFE0, 311: 0x60FFFFE0,
    277: 0x003FFC00, 278: 0x003FFC00, 284: 0x003FFC00, 285: 0x003FFC00, 286: 0x003FFC00,
    299: 0x003FFC00, 312: 0x003FFC00, 273: 0x00FFFFE0,
}


def sext(v, bits):
    return v - (1 << bits) if v & (1 << (bits - 1)) else v


# ------------------------------------------------------------------ original

class Original:
    def __init__(self):
        self.f = open(MAIN_ELF, "rb")
        # The parsed tables are kept in build/check_cache keyed by main.elf's size and mtime (elftools takes
        # 2-3 s for them; quick.py runs once per variant).
        st = os.stat(MAIN_ELF)
        key = os.path.join(_cache_dir(), f"orig_{os.path.basename(os.path.dirname(MAIN_ELF))}_{st.st_size}_"
                                         f"{st.st_mtime_ns}.v1.pkl")
        import pickle
        try:
            with open(key, "rb") as cf:
                self.loads, words, self.got, self.plt = pickle.load(cf)
            self.words = array.array("I")
            self.words.frombytes(words)
            return
        except Exception:
            pass
        self._load()
        try:
            os.makedirs(os.path.dirname(key), exist_ok=True)
            tmp = f"{key}.{os.getpid()}.tmp"
            with open(tmp, "wb") as cf:
                pickle.dump((self.loads, self.words.tobytes(), self.got, self.plt), cf,
                            protocol=pickle.HIGHEST_PROTOCOL)
            os.replace(tmp, key)
        except OSError:
            pass

    @property
    def e(self):
        if "_e" not in self.__dict__:
            self.__dict__["_e"] = ELFFile(self.f)
        return self.__dict__["_e"]

    def _load(self):
        self.loads = [{k: p[k] for k in ("p_vaddr", "p_offset", "p_filesz")}
                      for p in self.e.iter_segments() if p["p_type"] == "PT_LOAD"]
        text = self.e.get_section_by_name(".text").data()
        self.words = array.array("I", text[: len(text) // 4 * 4])
        self.got = {}       # slot -> ("addr", value) | ("sym", name)
        dynsym = self.e.get_section_by_name(".dynsym")
        for sec in self.e.iter_sections():
            if not isinstance(sec, RelocationSection):
                continue
            for r in sec.iter_relocations():
                t = r["r_info_type"]
                if t == 1027:                                   # RELATIVE
                    self.got[r["r_offset"]] = ("addr", r["r_addend"])
                elif t in (257, 1025, 1026):                    # ABS64 / GLOB_DAT / JUMP_SLOT
                    self.got[r["r_offset"]] = ("sym", dynsym.get_symbol(r["r_info_sym"]).name)
        self.plt = {}       # import name -> stub address
        w = self.words
        for i in range(len(w) - 3):
            if w[i + 3] == 0xD61F0220 and (w[i] & 0x9F00001F) == 0x90000010 and (w[i + 1] & 0xFFC003FF) == 0xF9400211:
                slot = self.adrp_page(i * 4, w[i]) + ((w[i + 1] >> 10) & 0xFFF) * 8
                kind, val = self.got.get(slot, (None, None))
                if kind == "sym":
                    self.plt[val] = i * 4

    @staticmethod
    def adrp_page(pc, w):
        imm = (((w >> 5) & 0x7FFFF) << 2) | ((w >> 29) & 3)
        return (pc & ~0xFFF) + (sext(imm, 21) << 12)

    def read(self, addr, size):
        for p in self.loads:
            if p["p_vaddr"] <= addr and addr + size <= p["p_vaddr"] + p["p_filesz"]:
                self.f.seek(p["p_offset"] + addr - p["p_vaddr"])
                return self.f.read(size)
        return None

    def read_u64(self, addr):
        b = self.read(addr, 8)
        return struct.unpack("<Q", b)[0] if b else None


# ------------------------------------------------------------------ objects

# ThinLTO renames a file-local symbol that another unit imports: name.llvm.<module hash>.
PROMOTED = re.compile(r"\.llvm\.\d+$")


def symbol_name(sym):
    return PROMOTED.sub("", sym.name)


class ObjFunc:
    __slots__ = ("name", "obj", "size", "words", "relocs", "sections")


def object_paths():
    if os.path.exists(OBJ_LIST):
        with open(OBJ_LIST) as f:
            paths = [os.path.join(ROOT, line.strip()) for line in f if line.strip()]
        return [p for p in paths if os.path.exists(p)]
    return sorted(glob.glob(os.path.join(OBJ_DIR, "**", "*.o"), recursive=True))


def _cache_dir():
    """Parsed objects, keyed by content hash, in build/ of the main checkout, so that git worktrees share
    them. An LTO unit that did not change gives the same bytes, so it is parsed only once."""
    from paths import MAIN_CHECKOUT
    return os.path.join(MAIN_CHECKOUT, "build", "check_cache")


CACHE_VERSION = 1


def _cache_store(key, parsed, pickle):
    """Best-effort write of one cache entry. Another process can write the same key at the same time, and on
    Windows os.replace fails with PermissionError while another process has the target open. The entry
    is content-addressed, so if it cannot be written (or another process already wrote it) skip it."""
    import time
    import uuid
    tmp = f"{key}.{os.getpid()}.{uuid.uuid4().hex[:8]}.tmp"
    try:
        with open(tmp, "wb") as cf:
            pickle.dump(parsed, cf, protocol=pickle.HIGHEST_PROTOCOL)
        for attempt in range(5):
            if os.path.exists(key):
                break
            try:
                os.replace(tmp, key)
                return
            except PermissionError:
                time.sleep(0.05 * (attempt + 1))
    except OSError:
        pass
    try:
        os.remove(tmp)
    except OSError:
        pass


def load_objects():
    import hashlib
    import pickle
    cache = None if os.environ.get("CHECK_NO_CACHE") else _cache_dir()
    if cache:
        os.makedirs(cache, exist_ok=True)
    funcs = {}
    for path in object_paths():
        with open(path, "rb") as f:
            blob = f.read()
        rel = os.path.relpath(path, ROOT)
        key = cache and os.path.join(cache, f"{hashlib.sha1(blob).hexdigest()}.v{CACHE_VERSION}.pkl")
        parsed = None
        if key and os.path.exists(key):
            try:
                with open(key, "rb") as cf:
                    parsed = pickle.load(cf)
            except Exception:
                parsed = None
        if parsed is None:
            parsed = _parse_object(blob)
            if key:
                _cache_store(key, parsed, pickle)
        for name, size, words, relocs in parsed:
            fn = ObjFunc()
            fn.name, fn.obj, fn.size = name, rel, size
            fn.words = array.array("I")
            fn.words.frombytes(words)
            fn.relocs = relocs
            funcs.setdefault(name, []).append(fn)
    # A function-local-linkage name defined more than once in one object gets a numeric suffix
    # (__cxx_global_var_init.1, ...): the rows carry the bare name, so these are candidates too.
    for name in [n for n in funcs if re.search(r"\.\d+$", n)]:
        base = re.sub(r"\.\d+$", "", name)
        if base in funcs:
            funcs[base].extend(funcs[name])
    return funcs


def _parse_object(blob):
    """[(name, size, word bytes, relocs)] for every sized function of one object file."""
    import io
    out = []
    with io.BytesIO(blob) as f:
        e = ELFFile(f)
        symtab = e.get_section_by_name(".symtab")
        syms = list(symtab.iter_symbols())
        sec_relocs, sections = {}, {}
        for s in e.iter_sections():
            if isinstance(s, RelocationSection):
                sec_relocs.setdefault(s["sh_info"], []).extend(
                    (r["r_offset"], r["r_info_type"], r["r_info_sym"], r["r_addend"]) for r in s.iter_relocations())
        for idx in range(e.num_sections()):
            s = e.get_section(idx)
            sections[idx] = (s.name, s["sh_type"])
        secdata = {}

        def sec_bytes(idx):
            if idx not in secdata:
                s = e.get_section(idx)
                secdata[idx] = s.data() if s["sh_type"] != "SHT_NOBITS" else None
            return secdata[idx]

        # Calls to an internal function (the LTO object has many) are relocated against its section.
        func_at = {(sym["st_shndx"], sym["st_value"]): i for i, sym in enumerate(syms)
                   if sym["st_info"]["type"] == "STT_FUNC" and isinstance(sym["st_shndx"], int)}

        for sym in syms:
            if sym["st_info"]["type"] != "STT_FUNC" or not isinstance(sym["st_shndx"], int) or not sym["st_size"]:
                continue
            shndx, start, size = sym["st_shndx"], sym["st_value"], sym["st_size"]
            body = sec_bytes(shndx)[start:start + size]
            relocs = []
            for off, typ, symi, add in sorted(sec_relocs.get(shndx, [])):
                if start <= off < start + size:
                    rs = syms[symi]
                    if rs["st_info"]["type"] == "STT_SECTION" and (rs["st_shndx"], rs["st_value"] + add) in func_at:
                        rs, add = syms[func_at[(rs["st_shndx"], rs["st_value"] + add)]], 0
                        via_section = True
                    else:
                        via_section = False
                    target = {"name": symbol_name(rs), "type": rs["st_info"]["type"], "shndx": rs["st_shndx"],
                              "value": rs["st_value"], "via_section": via_section}
                    if isinstance(rs["st_shndx"], int) and rs["st_shndx"] > 0:
                        tname, ttype = sections[rs["st_shndx"]]
                        target["section"] = tname
                        target["has_relocs"] = rs["st_shndx"] in sec_relocs
                        if tname.startswith(".rodata") and ttype != "SHT_NOBITS":
                            target["data"] = sec_bytes(rs["st_shndx"])
                    relocs.append(((off - start) // 4, typ, target, add))
            out.append((symbol_name(sym), size, bytes(body[: size // 4 * 4]), relocs))
    return out


# ------------------------------------------------------------------ compare

def compare(orig, addr, fn, name_to_addr):
    """Return (status, notes). status: 'ok' | 'unverified' | 'mismatch'."""
    notes = []
    exp_size = fn.size
    words = orig.words
    base = addr // 4
    if base + len(fn.words) > len(words):
        return "mismatch", ["runs past .text"]
    rel_at = {}
    for k, typ, tgt, add in fn.relocs:
        rel_at.setdefault(k, []).append((typ, tgt, add))
    for k, ours in enumerate(fn.words):
        theirs = words[base + k]
        mask = 0
        for typ, _, _ in rel_at.get(k, []):
            mask |= IMM_MASK.get(typ, 0xFFFFFFFF)
        if (ours ^ theirs) & ~mask & 0xFFFFFFFF:
            return "mismatch", [f"+{k * 4:#x}: instruction differs ({ours:08x} vs {theirs:08x})"]

    unverified = 0
    pages = {}
    for k, typ, tgt, add in fn.relocs:
        pc = addr + k * 4
        w = words[base + k]
        if typ in CALL:
            dest = pc + sext(w & 0x3FFFFFF, 26) * 4
            want = set(name_to_addr.get(tgt["name"], ()))
            if not want:
                # Without virtual bases the complete and base constructors (C1/C2) and destructors
                # (D1/D2) are one body, emitted once under either name: accept the one main has.
                alt = re.sub(r"([CD])([12])E", lambda m: m.group(1) + ("2" if m.group(2) == "1" else "1") + "E",
                             tgt["name"], count=1)
                want = set(name_to_addr.get(alt, ()))
            if tgt["name"] in orig.plt:
                want.add(orig.plt[tgt["name"]])
            if not want:
                unverified += 1
                notes.append(f"+{k * 4:#x}: callee {tgt['name']} not named yet (original calls {BASE + dest:#x})")
            elif dest not in want and tgt["via_section"]:
                # A file-local function found through its section: the binary may hold several
                # copies of it (libc++'s per-unit throw helpers), and only some are named.
                unverified += 1
                notes.append(f"+{k * 4:#x}: callee {tgt['name']} (file-local) not named at {BASE + dest:#x}")
            elif dest not in want:
                where = ", ".join(f"{BASE + w:#x}" for w in sorted(want))
                return "mismatch", [f"+{k * 4:#x}: calls {tgt['name']} at {where}, original calls {BASE + dest:#x}"]
        elif typ in PAGE or typ in GOT_PAGE:
            pages[(tgt["name"], tgt.get("section"), add, typ in GOT_PAGE)] = orig.adrp_page(pc, w)
        elif typ in LO12_SCALE or typ in GOT_LO12:
            got = typ in GOT_LO12
            page = pages.get((tgt["name"], tgt.get("section"), add, got))
            if page is None:
                unverified += 1
                notes.append(f"+{k * 4:#x}: lo12 without matching page")
                continue
            imm = (w >> 10) & 0xFFF
            target = page + imm * (8 if got else LO12_SCALE[typ])
            if got:
                kind, val = orig.got.get(target, (None, None))
                if kind is None:
                    return "mismatch", [f"+{k * 4:#x}: original GOT slot {BASE + target:#x} unknown"]
                if kind == "sym":
                    if val != tgt["name"]:
                        return "mismatch", [f"+{k * 4:#x}: GOT {tgt['name']} vs original import {val}"]
                    continue
                target = val
            r = check_data_ref(orig, target, tgt, add, name_to_addr)
            if r is False:
                return "mismatch", [f"+{k * 4:#x}: reference to {tgt.get('section') or tgt['name']}+{add:#x} "
                                    f"differs from original {BASE + target:#x}"]
            if r is None:
                unverified += 1
        elif typ in PREL19:
            target = pc + sext((w >> 5) & 0x7FFFF, 19) * 4
            r = check_data_ref(orig, target, tgt, add, name_to_addr)
            if r is False:
                return "mismatch", [f"+{k * 4:#x}: literal differs"]
            if r is None:
                unverified += 1
        else:
            unverified += 1
            notes.append(f"+{k * 4:#x}: relocation type {typ} not checked")
    return ("unverified" if unverified else "ok"), notes


def similarity(orig, addr, size, fn):
    """Share of the original's instructions that the compiled function reproduces (0..1).

    Relocated immediates are ignored. Equal sizes compare word by word; otherwise the longest
    matching runs are counted, so a function that is one instruction short still scores high.
    """
    mask = {}
    for k, typ, _, _ in fn.relocs:
        mask[k] = mask.get(k, 0) | IMM_MASK.get(typ, 0xFFFFFFFF)
    ours = [w & ~mask.get(k, 0) & 0xFFFFFFFF for k, w in enumerate(fn.words)]
    base, n = addr // 4, size // 4
    theirs = list(orig.words[base:base + n])
    if len(ours) == n:
        return sum(1 for k in range(n) if ours[k] == theirs[k] & ~mask.get(k, 0) & 0xFFFFFFFF) / max(n, 1)
    sm = difflib.SequenceMatcher(None, ours, theirs, autojunk=False)
    return sum(b.size for b in sm.get_matching_blocks()) / max(n, len(ours), 1)


def check_data_ref(orig, target, tgt, add, name_to_addr):
    """True = verified, False = differs, None = cannot verify yet."""
    if tgt["type"] == "STT_FUNC":
        want = name_to_addr.get(tgt["name"])
        return None if not want else (target - add) in want
    data = tgt.get("data")
    if data is None or tgt.get("has_relocs"):
        return None
    off = tgt["value"] + add
    if off >= len(data):
        return None
    sec = tgt.get("section") or ""
    if sec.startswith(".rodata.str"):
        end = data.find(b"\0", off)
        chunk = data[off:end + 1 if end >= 0 else len(data)]
    elif sec.startswith(".rodata.cst") and sec[len(".rodata.cst"):].isdigit():
        # A mergeable constant: compare only its own bytes; its neighbours depend on the link.
        chunk = data[off:off + int(sec[len(".rodata.cst"):])]
    else:
        chunk = data[off:off + 16]
    theirs = orig.read(target, len(chunk))
    return theirs == chunk


# ------------------------------------------------------------------ csv / main

def read_csv():
    with open(CSV_PATH, newline="") as f:
        rows = list(csv.reader(f))
    return rows[0], rows[1:]


def write_csv(header, rows, before=None):
    with open(CSV_PATH, "w", newline="\n") as f:
        w = csv.writer(f, lineterminator="\n")
        w.writerow(header)
        w.writerows(rows)
    # Mirror 1.0.1 promotions into the 1.0.0 file (configure.py --version 1.0.0), except for
    # the functions whose code differs between the versions.
    if VERSION != "1.0.1" or before is None or not os.path.exists(CSV_100):
        return
    import vershift
    with open(CSV_100, newline="") as f:
        h100, *rows100 = list(csv.reader(f))
    sh = vershift.Shift(starts100=[int(r[0], 16) for r in rows100])
    i100 = {int(r[0], 16): r for r in rows100}
    n = 0
    for r, old in zip(rows, before):
        if r[1] == old[1] and r[3] == old[3]:
            continue
        a = int(r[0], 16)
        o = sh.to100(a)
        if o is None or a in sh.changed_new or o not in i100:
            continue
        i100[o][1], i100[o][3] = r[1], r[3]
        n += 1
    if n:
        with open(CSV_100, "w", newline="\n") as f:
            w = csv.writer(f, lineterminator="\n")
            w.writerow(h100)
            w.writerows(rows100)


def translate_100(keys, rows):
    """Addresses given as 1.0.0 ones (old lists and notes): add their 1.0.1 address, with a warning.
    An address that is a 1.0.1 function start is kept as well (promotion still needs a pass)."""
    if VERSION != "1.0.1" or not os.path.exists(CSV_100):
        return keys
    import vershift
    with open(CSV_100, newline="") as f:
        starts100 = {int(r[0], 16) for r in list(csv.reader(f))[1:]}
    sh = vershift.Shift(starts100=starts100)
    starts101 = {int(r[0], 16) for r in rows}
    out = set()
    for a in keys:
        if a in starts100:
            t = sh.to101(a)
            if t is not None and t != a:
                both = a in starts101
                print(f"warning: {a:#x} is a 1.0.0 address -> 1.0.1 {t:#x}"
                      + (" (also a 1.0.1 function start: both tried)" if both else "")
                      + "; data/functions.csv holds 1.0.1 addresses", file=sys.stderr)
                out.add(t)
                if not both:
                    continue
        out.add(a)
    return out


def show_diff(orig, addr, fn):
    from capstone import Cs, CS_ARCH_ARM64, CS_MODE_ARM
    md = Cs(CS_ARCH_ARM64, CS_MODE_ARM)
    rel_at = {k: typ for k, typ, _, _ in fn.relocs}
    for k, ours in enumerate(fn.words):
        theirs = orig.words[addr // 4 + k]
        a = next(md.disasm(struct.pack("<I", ours), k * 4), None)
        b = next(md.disasm(struct.pack("<I", theirs), addr + k * 4), None)
        mask = IMM_MASK.get(rel_at.get(k), 0xFFFFFFFF) if k in rel_at else 0
        mark = "  " if not ((ours ^ theirs) & ~mask & 0xFFFFFFFF) else "!!"
        sa = f"{a.mnemonic} {a.op_str}" if a else f".word {ours:#x}"
        sb = f"{b.mnemonic} {b.op_str}" if b else f".word {theirs:#x}"
        print(f"{mark} {k * 4:#06x}  {sa:40s} {sb}")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--gate", action="store_true", help="check the O, m and M rows and print one result line")
    ap.add_argument("--promote", action="store_true", help="mark the U rows that pass as O in data/functions.csv")
    ap.add_argument("--promote-addr", nargs="+", metavar="ADDR",
                    help="promote only these rows (for names that several rows share)")
    ap.add_argument("-f", "--function", metavar="NAME|ADDR", help="show one function beside the original")
    ap.add_argument("-v", "--verbose", action="store_true", help="also list every function that is not fully verified")
    ap.add_argument("--similarity", action="store_true",
                    help="score U functions that do not match against the original (written to the report)")
    a = ap.parse_args()

    header, rows = read_csv()
    orig = Original()
    funcs = load_objects()
    # A name can belong to several functions: file-local functions of the same name in different
    # units, and the per-unit copies of libc++'s hidden helpers.
    name_to_addr = {}
    for r in rows:
        if r[3]:
            name_to_addr.setdefault(r[3], set()).add(int(r[0], 16) - BASE)

    def best(addr, size, cands):
        """Compare every compiled definition of a name; the best result wins. Among mismatches the
        definition closest in size to the original wins, so a file-local name defined in several
        units is reported against its own unit's copy rather than the first one built."""
        result = None
        for fn in cands:
            if fn.size != size:
                res = (fn, "mismatch", [f"size {fn.size} vs original {size}"])
            else:
                res = (fn, *compare(orig, addr, fn, name_to_addr))
            rank = ({"ok": 0, "unverified": 1, "mismatch": 2}[res[1]], abs(fn.size - size))
            if result is None or rank < result[0]:
                result = (rank, *res)
        return result[1:]

    if a.function:
        key = a.function
        row = next((r for r in rows if r[3] == key or r[0].lower() == key.lower()), None)
        if row is None and key.lower().startswith("0x"):
            t = translate_100({int(key, 16)}, rows)
            row = next((r for r in rows if int(r[0], 16) in t), None)
        if not row or row[3] not in funcs:
            sys.exit(f"{key}: not named in functions.csv or not found in the built objects")
        addr = int(row[0], 16) - BASE
        fn, status, notes = best(addr, int(row[2]), funcs[row[3]])
        print(f"{row[3]}  {row[0]}  quality={row[1]}  size ours={fn.size} original={row[2]}  -> {status}")
        for n in notes:
            print("  " + n)
        if len(funcs[row[3]]) > 1:
            print(f"  {len(funcs[row[3]])} definitions of this name are built; shown: the closest in size ({fn.obj})")
            for other in funcs[row[3]]:
                if other is not fn:
                    print(f"    also: {other.obj} size {other.size}")
        show_diff(orig, addr, fn)
        return

    counts = {}
    failures, report, shared = [], [], []
    promote_only = translate_100({int(x, 16) for x in a.promote_addr}, rows) if a.promote_addr else None
    before = [list(r) for r in rows]
    addrs = [int(r[0], 16) for r in rows]
    if a.gate and any(x >= y for x, y in zip(addrs, addrs[1:])):
        bad = next(f"{x:#x}" for x, y in zip(addrs, addrs[1:]) if x >= y)
        print(f"GATE FAIL ({os.path.basename(CSV_PATH)} rows not in strictly increasing address order at {bad}:"
              f" duplicate rows, or rows with 1.0.0 addresses?)")
        sys.exit(1)
    name_rows = {}
    for r in rows:
        if r[3]:
            name_rows[r[3]] = name_rows.get(r[3], 0) + 1
    for r in rows:
        addr_s, quality, size, name = r
        if not name or quality == "L":
            continue
        cands = funcs.get(name)
        if cands is None:
            if quality in "OmM":
                failures.append(f"{name}: marked {quality} but not found in the built objects")
            continue
        addr = int(addr_s, 16) - BASE
        fn, status, notes = best(addr, int(size), cands)
        counts[(quality, status)] = counts.get((quality, status), 0) + 1
        item = {"name": name, "address": addr_s, "quality": quality, "status": status, "notes": notes,
                "obj": fn.obj, "size": int(size)}
        if quality == "U" and status == "mismatch" and a.similarity:
            item["similarity"] = round(similarity(orig, addr, int(size), fn), 3)
        report.append(item)
        if quality == "O" and status == "mismatch":
            failures.append(f"{name}: {notes[0] if notes else status}")
        if quality == "U" and status in ("ok", "unverified"):
            if promote_only is not None:
                if int(addr_s, 16) in promote_only:
                    r[1] = "O"
            elif a.promote:
                # A file-local name can sit on several rows (the same native in several units). When
                # fewer definitions are built than rows exist, a pass may be another unit's copy, so
                # only --promote-addr promotes those.
                if len(cands) >= name_rows[name]:
                    r[1] = "O"
                else:
                    shared.append(f"{addr_s} {name}")

    os.makedirs(os.path.join(ROOT, "build"), exist_ok=True)
    with open(os.path.join(ROOT, "build", "check_report.json"), "w") as f:
        json.dump(report, f, indent=1)
    if a.promote or promote_only is not None:
        write_csv(header, rows, before)
    if shared:
        print("not promoted, name shared by several rows (use --promote-addr for the ones you wrote):")
        for x in shared:
            print("  " + x)

    q = {k: sum(1 for r in rows if r[1] == k) for k in "OmMUL"}
    unv = sum(v for (qq, s), v in counts.items() if qq == "O" and s == "unverified")
    if a.gate:
        if failures:
            print(f"GATE FAIL ({len(failures)} failing)")
            for x in failures[:50]:
                print("  " + x)
            sys.exit(1)
        print(f"O rows with unverified references: {unv}")
        print(f"GATE OK (O {q['O']}, m {q['m']}, M {q['M']})")
        return
    for (quality, status), v in sorted(counts.items()):
        print(f"  {quality} {status:11s} {v}")
    print(f"O rows with unverified references: {unv}")
    if failures:
        print(f"{len(failures)} failures:")
        for x in failures[:30]:
            print("  " + x)
    if a.verbose:
        for item in report:
            if item["status"] != "ok":
                print(f"{item['status']:10s} {item['name']}: {'; '.join(item['notes'][:2])}")


if __name__ == "__main__":
    main()
