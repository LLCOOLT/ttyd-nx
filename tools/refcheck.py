#!/usr/bin/env python3
"""Check what the matched functions refer to, not only what their instructions are.

  python tools/refcheck.py                  # summary line, then everything that disagrees
  python tools/refcheck.py -f <name|addr>   # every reference of one function, with main's address
  python tools/refcheck.py --json           # the same report as JSON (with -f: that function's)
  python tools/refcheck.py --all            # do not shorten the lists
  python tools/refcheck.py --gate           # compare the report with data/known_reference_issues.csv (tools/gate.sh)

tools/check.py passes a function as "unverified" when it cannot prove a reference: a variable in .bss,
a table with pointers, a callee whose name no row of data/functions.csv has. The instructions are then the
original's, but the function may still name another object than main uses. This tool reads the objects of the
last build and, for every O row, takes from main's instructions the address each relocation stands for.
Main is the only source of addresses. It reports:

  symbols      one symbol of ours that main has at two or more addresses, with the functions on each side.
               At least one side names the wrong object. The larger side is NOT always the right one.
  addresses    a symbol whose main address holds something else by main's own data: a vtable, typeinfo or
               type name of another class, or another exported symbol.
  callees      calls to a name no row has: main calls an import of another name ("import"), or a function
               that has a row under another name ("other name").
  jump tables  a switch whose table differs from main's.
  no body      O rows that pass only with the body of another row of the same name: our build has fewer
               functions of that name than main, or one of ours does not match its row and check.py took the
               other for it. Their references are not looked at.
  data         symbols whose contents differ from main's at the address the references give.

Not counted as errors, but listed: constants main holds twice with equal contents, lambdas whose number differs,
and calls to library functions whose row has no name, which nothing here can prove.

Summary line:
  REFCHECK (rows <n>/<O rows>, no body <n>, symbols <n> in <n> rows, addresses <n>, callees <n> in <n> rows,
            jump tables <n>, data <n>, type names <n>)
The exit status is 0 whatever is found; it is 2 when the build or the original is missing.

--gate allows only what data/known_reference_issues.csv lists. It prints what is new and what is listed but no
longer found, then one line, and the exit status is 1 unless that line starts with REFERENCES OK:
  REFERENCES OK (compared <n> of <O rows> functions, open issues <n>)
The columns of that file are Address (the function with the reference, or the table), Kind, Symbol (our name),
Main (what main has there: an address, or the name of an import) and Reason. Lines are only taken out.
"""
import argparse
import bisect
import collections
import csv
import json
import os
import re
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import check  # noqa: E402

BASE = check.BASE
ABS64, PREL32 = 257, 261
SHT_SYMTAB, SHT_RELA, SHT_NOBITS, SHT_SYMTAB_SHNDX = 2, 4, 8, 18
OBJECT, FUNC, SECTION, TLS = 1, 2, 3, 6
PROMOTED = re.compile(r"\.llvm\.\d+$")
NUMBERED = re.compile(r"\.\d+$")
RTTI = ("_ZTV", "_ZTI", "_ZTS")
KNOWN = os.path.join(check.ROOT, "data", "known_reference_issues.csv")
KNOWN_HEADER = ["Address", "Kind", "Symbol", "Main", "Reason"]


def plain(name):
    """The name without the .llvm.<module hash> suffix ThinLTO gives a promoted file-local symbol."""
    return PROMOTED.sub("", name)


def hexa(addr):
    return f"{BASE + addr:#x}"


# ------------------------------------------------------------------ main

class Main(check.Original):
    """The original, with .bss readable as zeros and main's own type names."""

    def __init__(self):
        super().__init__()
        s = self.e.get_section_by_name(".bss")
        self.bss = s["sh_addr"], s["sh_addr"] + s["sh_size"]
        self.exports = collections.defaultdict(set)         # address -> names in the dynamic symbol table
        for sym in self.e.get_section_by_name(".dynsym").iter_symbols():
            if sym.name and sym["st_shndx"] != "SHN_UNDEF":
                self.exports[sym["st_value"]].add(sym.name)
        with open(check.MAIN_ELF, "rb") as f:
            self.image = f.read()

    def read(self, addr, size):
        for p in self.loads:
            if p["p_vaddr"] <= addr and addr + size <= p["p_vaddr"] + p["p_filesz"]:
                at = p["p_offset"] + addr - p["p_vaddr"]
                return self.image[at:at + size]
        return bytes(size) if self.bss[0] <= addr and addr + size <= self.bss[1] else None

    def in_bss(self, addr):
        return self.bss[0] <= addr < self.bss[1]

    def cstring(self, addr):
        out = b""
        while len(out) < 4096:
            part = self.read(addr + len(out), 1)
            if not part or part == b"\0":
                break
            out += part
        return out.decode("latin-1")

    def pointer(self, addr):
        kind, val = self.got.get(addr, (None, None))
        return val if kind == "addr" else None

    def type_name(self, typeinfo):
        """The mangled type name of the typeinfo object at an address, or None."""
        at = self.pointer(typeinfo + 8)
        return self.cstring(at).lstrip("*") if at is not None else None

    def rtti_name(self, symbol, addr):
        """What main itself says the vtable/typeinfo/type name at addr belongs to (None: it does not say)."""
        if symbol.startswith("_ZTS"):
            return self.cstring(addr).lstrip("*")
        if symbol.startswith("_ZTI"):
            return self.type_name(addr)
        typeinfo = self.pointer(addr + 8)
        return self.type_name(typeinfo) if typeinfo is not None else None


# ------------------------------------------------------------------ our objects

Sym = collections.namedtuple("Sym", "name_at type bind shndx value size")
# A symbol's definition. pointers: [(offset, kind, value, addend)]
Definition = collections.namedtuple("Definition", "size section body pointers")


class Obj:
    """One ELF object: only what the comparison needs (elftools takes minutes for all of them)."""

    def __init__(self, rel, blob):
        self.rel, self.blob = rel, blob
        shoff, = struct.unpack_from("<Q", blob, 0x28)
        n, names = struct.unpack_from("<HH", blob, 0x3C)
        if n == 0:                                          # more than 0xFF00 sections: kept in section 0
            n = struct.unpack_from("<Q", blob, shoff + 32)[0]
        if names == 0xFFFF:
            names = struct.unpack_from("<I", blob, shoff + 40)[0]
        # name, type, flags, addr, offset, size, link, info, align, entsize
        self.sections = [struct.unpack_from("<IIQQQQIIQQ", blob, shoff + 64 * i) for i in range(n)]
        self.names_at = self.sections[names][4]
        tab = next(s for s in self.sections if s[1] == SHT_SYMTAB)
        wide = next((s for s in self.sections if s[1] == SHT_SYMTAB_SHNDX), None)
        self.str_at = self.sections[tab[6]][4]
        self.syms = []
        for k, (nm, info, _, shn, val, size) in enumerate(
                struct.iter_unpack("<IBBHQQ", blob[tab[4]:tab[4] + tab[5]])):
            if shn == 0xFFFF and wide:
                shn, = struct.unpack_from("<I", blob, wide[4] + 4 * k)
            elif shn >= 0xFF00:
                shn = 0
            self.syms.append(Sym(nm, info & 15, info >> 4, shn, val, size))
        self.relas = collections.defaultdict(list)          # section -> [(offset, type, symbol, addend)]
        for s in self.sections:
            if s[1] == SHT_RELA and self.sections[s[7]][2] & 2:         # not those of the debug information
                self.relas[s[7]].extend((o, i & 0xFFFFFFFF, i >> 32, a) for o, i, a in
                                        struct.iter_unpack("<QQq", blob[s[4]:s[4] + s[5]]))
        for v in self.relas.values():
            v.sort()
        self.func_at, self.data_in = {}, collections.defaultdict(list)
        for k, s in enumerate(self.syms):
            if s.type == FUNC and s.shndx:
                self.func_at[s.shndx, s.value] = k
            elif s.type in (OBJECT, TLS) and s.shndx:
                self.data_in[s.shndx].append(k)
        for v in self.data_in.values():
            v.sort(key=lambda k: self.syms[k].value)
        self._names = {}

    def _string(self, at):
        return self.blob[at:self.blob.index(b"\0", at)].decode()

    def name(self, k):
        if k not in self._names:
            self._names[k] = self._string(self.str_at + self.syms[k].name_at)
        return self._names[k]

    def section_name(self, i):
        return self._string(self.names_at + self.sections[i][0])

    def section_bytes(self, i):
        s = self.sections[i]
        return None if s[1] == SHT_NOBITS else self.blob[s[4]:s[4] + s[5]]

    def relocs(self, shndx, start, size):
        rel = self.relas.get(shndx, [])
        lo = bisect.bisect_left(rel, (start,))
        hi = bisect.bisect_left(rel, (start + size,))
        return rel[lo:hi]

    def key(self, k, add):
        """((identity of the symbol), offset into it).

        Global names, and the hashed names of promoted locals, mean the same object in every unit: ("G", name).
        Any other local means something in its own object file only: ("L", file, name, section, value).
        A reference through a section symbol is turned into the data symbol that covers the place."""
        s = self.syms[k]
        if s.type != SECTION and (s.bind or not s.shndx or ".llvm." in self.name(k)):
            return ("G", self.name(k)), add
        off = s.value + add
        for j in self.data_in.get(s.shndx, ()):
            d = self.syms[j]
            if d.value <= off < d.value + max(d.size, 1):
                return self.key_of(j), off - d.value
        return ("L", self.rel, self.section_name(s.shndx), s.shndx, 0), off

    def key_of(self, j):
        d = self.syms[j]
        if d.bind or ".llvm." in self.name(j):
            return "G", self.name(j)
        return "L", self.rel, self.name(j), d.shndx, d.value

    def before(self, k, add):
        """The data symbol that ends exactly where a section reference points, as (key, offset), or None."""
        s = self.syms[k]
        if s.type != SECTION:
            return None
        for j in self.data_in.get(s.shndx, ()):
            d = self.syms[j]
            if d.size and d.value + d.size == s.value + add:
                return self.key_of(j), d.size
        return None


def show_key(key):
    return plain(key[1]) if key[0] == "G" else key[2]


def definition(obj, shndx, start, size):
    """Contents and pointers of a piece of a data section."""
    data = obj.section_bytes(shndx)
    pointers = []
    for off, typ, k, add in obj.relocs(shndx, start, size):
        s, at = obj.syms[k], off - start
        if typ == PREL32:                                   # an entry of a table of offsets from the table
            add -= at
        elif typ != ABS64:
            pointers.append((at, "unknown", None, 0))
            continue
        fk = k if s.type == FUNC else obj.func_at.get((s.shndx, s.value + add)) if s.type == SECTION else None
        kind = "rel" if typ == PREL32 else "abs"
        if fk is not None:
            pointers.append((at, kind, ("func", plain(obj.name(fk))), 0))
        elif s.shndx and obj.section_name(s.shndx).startswith(".rodata.str"):
            text = obj.section_bytes(s.shndx)[s.value + add:]
            pointers.append((at, kind, ("text", text[:text.index(b"\0") + 1]), 0))
        else:
            key, inner = obj.key(k, add)
            pointers.append((at, kind, ("data", key), inner))
    return Definition(size, obj.section_name(shndx), data and data[start:start + size], pointers)


# ------------------------------------------------------------------ references

class Ref:
    """One reference of a matched function: the symbol we name and the address main has there."""
    __slots__ = ("at", "kind", "key", "offset", "target", "other", "literal")

    def __init__(self, at, kind, key, offset, target, other=None, literal=None):
        self.at, self.kind, self.key, self.offset, self.target = at, kind, key, offset, target
        self.other = other          # the second reading of a section reference (Obj.before)
        self.literal = literal      # the bytes, for a constant that has no identity of its own

    @property
    def base(self):
        return self.target - self.offset


def references(orig, obj, sym, addr):
    """Every relocation of one compiled function as a Ref, with the addresses from main's instructions."""
    pages, out = {}, []
    for off, typ, k, add in obj.relocs(sym.shndx, sym.value, sym.size):
        at = off - sym.value
        pc, w = addr + at, orig.words[(addr + at) // 4]
        s = obj.syms[k]
        if typ in check.CALL:
            target = pc + check.sext(w & 0x3FFFFFF, 26) * 4
            fk = obj.func_at.get((s.shndx, s.value + add)) if s.type == SECTION else k
            if fk is not None:
                out.append(Ref(at, "call", ("G", plain(obj.name(fk))), 0, target))
            continue
        got = typ in check.GOT_PAGE or typ in check.GOT_LO12
        if typ in check.PAGE or typ in check.GOT_PAGE:
            pages[k, add, got] = orig.adrp_page(pc, w)
            continue
        if typ in check.LO12_SCALE or typ in check.GOT_LO12:
            page = pages.get((k, add, got))
            if page is None:
                out.append(Ref(at, "unresolved", ("G", plain(obj.name(k))), add, 0))
                continue
            target = page + ((w >> 10) & 0xFFF) * (8 if got else check.LO12_SCALE[typ])
            if got:
                kind, val = orig.got.get(target, (None, None))
                if kind == "sym":                           # an import: the loader binds it by name
                    out.append(Ref(at, "import", ("G", obj.name(k)), 0, val))
                    continue
                target = val
        elif typ in check.PREL19:
            target = pc + check.sext((w >> 5) & 0x7FFFF, 19) * 4
        else:
            target = None
        if target is None:
            out.append(Ref(at, "unresolved", ("G", plain(obj.name(k))), add, 0))
            continue
        out.append(data_ref(obj, sym, addr, at, k, add, target))
    return out


def data_ref(obj, func, addr, at, k, add, target):
    s = obj.syms[k]
    if s.type == SECTION and (s.shndx, s.value + add) in obj.func_at:
        k, add = obj.func_at[s.shndx, s.value + add], 0
        s = obj.syms[k]
    if s.type == FUNC:
        return Ref(at, "function", ("G", plain(obj.name(k))), add, target)
    if s.shndx == func.shndx and s.type in (SECTION, 0):
        # A label inside the function (the base a jump table's offsets are added to).
        return Ref(at, "label", ("G", "label"), s.value + add - func.value, target - addr)
    name = obj.section_name(s.shndx) if s.shndx else ""
    if name.startswith((".rodata.str", ".rodata.cst")):
        # Strings and the constant pool are merged by the linker: they have contents, not an identity.
        data, off = obj.section_bytes(s.shndx), s.value + add
        size = name[len(".rodata.cst"):]
        end = off + int(size) if name.startswith(".rodata.cst") and size.isdigit() else data.index(b"\0", off) + 1
        return Ref(at, "constant", ("G", name), 0, target, literal=data[off:end])
    if name.startswith(".rodata.") and s.type == SECTION and s.shndx not in obj.data_in \
            and s.shndx not in obj.relas and ".Lswitch.table." not in name:
        # The jump tables of one function share the section .rodata.<function> and have no symbols. Their order
        # in it is the compiler's business: each is compared by its bytes, up to the next one that is used.
        off = s.value + add
        return Ref(at, "jump table", ("L", obj.rel, name, s.shndx, 0), off, target,
                   literal=obj.section_bytes(s.shndx)[off:])
    key, inner = obj.key(k, add)
    return Ref(at, "data", key, inner, target, other=obj.before(k, add))


def cut_jump_tables(refs):
    starts = sorted({(r.key, r.offset) for r in refs if r.kind == "jump table"})
    for r in refs:
        if r.kind == "jump table":
            after = [o for key, o in starts if key == r.key and o > r.offset]
            if after:
                r.literal = r.literal[:after[0] - r.offset]


# ------------------------------------------------------------------ the check

class RefCheck:
    def __init__(self):
        self.orig = Main()
        _, rows = check.read_csv()
        self.rows = {int(a, 16) - BASE: (q, int(s), n) for a, q, s, n in rows}
        self.by_name = collections.defaultdict(set)
        for a, (_, _, n) in self.rows.items():
            if n:
                self.by_name[n].add(a)
        self.defs = {}                                      # key -> Definition
        self.others = collections.defaultdict(list)         # key -> definitions in other files that differ from it
        self.built = collections.Counter()                  # function name -> definitions in our objects
        self.objects = {}
        self.found = collections.defaultdict(list)          # O row -> [(object, symbol)] with its instructions
        self.refs = {}                                      # O row -> [Ref]
        self.unclear = set()                                # O rows that several bodies fit equally well
        self.lent = set()                                   # O rows without a body of their own
        self.read_objects()
        self.choose_copies()

    # ---- reading

    def read_objects(self):
        for path in check.object_paths():
            with open(path, "rb") as f:
                obj = Obj(os.path.relpath(path, check.ROOT).replace("\\", "/"), f.read())
            for k, s in enumerate(obj.syms):
                if not s.shndx or not s.size:
                    continue
                if s.type == FUNC:
                    self.read_function(obj, k, s)
                elif s.type == OBJECT:
                    key = obj.key_of(k)
                    d = definition(obj, s.shndx, s.value, s.size)
                    if key not in self.defs or not s.bind:
                        self.defs[key] = d
                    elif d != self.defs[key] and d not in self.others[key]:
                        self.others[key].append(d)
            for i, s in enumerate(obj.sections):            # tables without a symbol (.Lswitch.table.*)
                if s[1] == 1 and s[2] & 2 and not s[2] & 4 and s[5] and i not in obj.data_in:
                    name = obj.section_name(i)
                    if not name.startswith((".rodata.str", ".rodata.cst", ".eh_frame")):
                        self.defs["L", obj.rel, name, i, 0] = definition(obj, i, 0, s[5])

    def read_function(self, obj, k, s):
        name = plain(obj.name(k))
        base = name if name in self.by_name else NUMBERED.sub("", name)
        self.built[base] += 1
        words = None
        for addr in self.by_name.get(base, ()):
            quality, size, _ = self.rows[addr]
            if quality != "O" or size != s.size:
                continue
            if words is None:
                at = obj.sections[s.shndx][4] + s.value
                words = struct.unpack_from(f"<{size // 4}I", obj.blob, at)
                masks = {}
                for off, typ, _, _ in obj.relocs(s.shndx, s.value, s.size):
                    i = (off - s.value) // 4
                    masks[i] = masks.get(i, 0) | check.IMM_MASK.get(typ, 0xFFFFFFFF)
            main = self.orig.words[addr // 4:addr // 4 + size // 4]
            if all(not (a ^ b) & ~masks.get(i, 0) & 0xFFFFFFFF
                   for i, (a, b) in enumerate(zip(words, main)) if a != b):
                self.objects[obj.rel] = obj
                self.found[addr].append((obj.rel, k))

    # ---- which copy

    def tally(self):
        """key -> address in main -> set of O rows."""
        out = collections.defaultdict(lambda: collections.defaultdict(set))
        for row, refs in self.refs.items():
            for r in refs:
                if r.kind == "data":
                    out[r.key][r.base].add(row)
        return out

    def choose_copies(self):
        """Give every row a body of its own.

        A file-local name (a native registered in several scripts, __cxx_global_var_init) can have several rows
        and several bodies with the same instructions. Which body belongs to which row is only visible in the
        references, so those rows take no part in the first count and then get the body that fits them best;
        between equal ones, the body from the file that main has nearest (main keeps each file in one piece).
        A row that is left without a body passes check.py only because another row's function has the same
        instructions: our build lacks it, or the row carries the wrong name. Its references prove nothing."""
        shared, files = collections.defaultdict(list), collections.defaultdict(list)
        users = collections.Counter(body for bodies in self.found.values() for body in bodies)
        for row, bodies in self.found.items():
            if len(bodies) == 1 and users[bodies[0]] == 1:
                self.refs[row] = self.read_refs(row, bodies[0])
                files[bodies[0][0]].append(row)
            else:
                shared[self.rows[row][2]].append(row)
        places = {k: set(v) for k, v in self.tally().items()}
        for v in files.values():
            v.sort()

        def distance(row, body):
            near = files.get(body[0], [])
            i = bisect.bisect_left(near, row)
            return min((abs(a - row) for a in near[max(i - 1, 0):i + 1]), default=1 << 40)

        for rows in shared.values():
            fits = sorted((*self.misfit(self.read_refs(row, body), places), distance(row, body), row, body)
                          for row in rows for body in self.found[row])
            best = collections.defaultdict(list)
            for bad, good, _, row, body in fits:
                best[row].append((bad, good))
            taken = set()
            for bad, good, _, row, body in fits:
                if row not in self.refs and body not in taken:
                    self.refs[row] = self.read_refs(row, body)
                    taken.add(body)
                    if best[row].count((bad, good)) > 1:
                        self.unclear.add(row)
            self.lent.update(row for row in rows if row not in self.refs)

    def read_refs(self, row, body):
        obj, k = body
        refs = references(self.orig, self.objects[obj], self.objects[obj].syms[k], row)
        cut_jump_tables(refs)
        return refs

    def misfit(self, refs, places):
        """(references that cannot be right, minus those that agree with other rows)"""
        bad = good = 0
        for r in refs:
            name = r.key[1]
            if r.kind == "data" and r.key in places:
                hit = r.base in places[r.key]
                good, bad = good + hit, bad + (not hit)
            elif r.kind == "data" and name.startswith(RTTI):
                bad += not self.rtti_agrees(name, r.base)
            elif r.literal is not None:
                bad += self.orig.read(r.target, len(r.literal)) != r.literal
            elif r.kind in ("call", "function") and self.by_name.get(name):
                bad += r.base not in self.by_name[name]
        return bad, -good

    def rtti_agrees(self, name, addr):
        says = self.orig.rtti_name(name, addr)
        return says is None or lambda_free(says) == lambda_free(plain(name)[4:])

    # ---- comparing contents

    def same(self, key, addr, places):
        """Compare our definition of a symbol with main at an address: (True | False | None, reason).
        None: equal as far as it can be told, but a pointer in it leads to something without a known place.
        A shared inline symbol can differ between files (the library is built without type information): the
        linker keeps one definition, so one that agrees is enough."""
        first = self.same_as(self.defs[key], addr, places)
        for d in self.others.get(key, ()) if first[0] is False else ():
            res = self.same_as(d, addr, places)
            if res[0] is not False:
                return res
        return first

    def same_as(self, d, addr, places):
        theirs = self.orig.read(addr, d.size)
        if theirs is None:
            return False, "runs outside main's sections"
        if d.body is None:
            if any(theirs) or any(addr + o in self.orig.got for o in range(0, d.size, 8)):
                return False, "zero in ours, not in main"
            return True, ""
        ours, theirs, unknown = bytearray(d.body), bytearray(theirs), False
        for off, kind, what, inner in d.pointers:
            if kind == "unknown":
                unknown = True
                continue
            width = 8 if kind == "abs" else 4
            if kind == "abs":
                slot, val = self.orig.got.get(addr + off, (None, None))
                if slot is None:
                    return False, f"+{off:#x}: a pointer in ours, none in main"
            else:
                slot, val = "addr", addr + struct.unpack_from("<i", theirs, off)[0]
            ours[off:off + width] = theirs[off:off + width] = bytes(width)
            r = self.same_pointer(slot, val, what, inner, places)
            if r is False:
                name = what[1].decode("utf-8", "replace") if what[0] == "text" else \
                    what[1] if what[0] == "func" else show_key(what[1])
                return False, f"+{off:#x}: {name!r} in ours, {self.describe(slot, val)} in main"
            unknown |= r is None
        have = {off for off, *_ in d.pointers}
        for off in range(-addr % 8, d.size - 7, 8):
            if addr + off in self.orig.got and off not in have:
                return False, f"+{off:#x}: a pointer in main, none in ours"
        if ours != theirs:
            off = next(i for i in range(d.size) if ours[i] != theirs[i])
            return False, f"+{off:#x}: the bytes differ"
        return (None if unknown else True), ""

    def same_pointer(self, slot, val, what, inner, places):
        kind, x = what
        if kind == "text":
            return slot == "addr" and self.orig.read(val, len(x)) == x
        name = x if kind == "func" else x[1] if x[0] == "G" else None
        if slot == "sym":
            return val == name
        if name in self.by_name:
            return val - inner in self.by_name[name]
        if kind == "func":
            alias = structor_alias(name)
            return val in self.by_name[alias] if alias in self.by_name else None
        return val - inner in places[x] if x in places else None

    def describe(self, slot, val):
        if slot == "sym":
            return val
        row = self.rows.get(val)
        if row:
            return f"{hexa(val)} ({row[2] or 'unnamed row'})"
        text = self.orig.read(val, 1) and self.orig.cstring(val)
        return f"{hexa(val)}" + (f" {text[:40]!r}" if text and text.isprintable() else "")

    # ---- the report

    def run(self):
        orig, tally = self.orig, self.tally()
        placed = {k: set(v) for k, v in tally.items()}
        rep = {"rows": len(self.refs), "o_rows": sum(1 for q, _, _ in self.rows.values() if q == "O"),
               "missing": [hexa(a) for a, (q, _, _) in sorted(self.rows.items()) if q == "O" and a not in self.found],
               "no_body": [self.no_body(a) for a in sorted(self.lent)],
               "names": {hexa(a): n for a, (q, _, n) in self.rows.items() if q == "O" and a not in self.found},
               "same_name": {self.rows[a][2]: [hexa(b) for b in sorted(self.by_name[self.rows[a][2]])]
                             for a in self.lent},
               "symbols": [], "copies": [], "addresses": [], "lambda_numbers": [],
               "callees": [], "unproven_callees": [], "jump_tables": [], "constants": [], "data": [], "type_names": []}
        reached = collections.defaultdict(set)              # address -> keys, to name the other side
        for key, at in tally.items():
            for a in at:
                reached[a].add(key)

        def side(addr, rows, key):
            others = sorted({show_key(k) for k in reached[addr] if show_key(k) != show_key(key)})
            res = {"address": hexa(addr), "rows": [self.row(r) for r in sorted(rows)], "also_reached_as": others}
            if key in self.defs:
                res["contents"] = {True: "equal", None: "equal", False: "differ"}[self.same(key, addr, placed)[0]]
            if show_key(key).startswith(RTTI):
                res["main_type"] = orig.rtti_name(show_key(key), addr)
            return res

        for key, at in sorted(tally.items(), key=lambda kv: (show_key(kv[0]), kv[0])):
            at = self.drop_edges(key, at, placed)
            if len(at) < 2:
                continue
            item = {"symbol": show_key(key), "object": "" if key[0] == "G" else key[1],
                    "places": sorted((side(a, rows, key) for a, rows in at.items()),
                                     key=lambda s: (-len(s["rows"]), s["address"]))}
            # A constant can stand in main twice: the original had it in a header or a template of two units,
            # or the compiler built the same switch table twice and did not merge it. When the section is
            # read-only and every place holds our contents, both sides read the same values.
            d = self.defs.get(key)
            const = d and d.section.startswith((".rodata", ".data.rel.ro")) and not key[1].startswith("_ZGV")
            twice = const and all(s["contents"] == "equal" for s in item["places"])
            rep["copies" if twice else "symbols"].append(item)

        for key, at in sorted(tally.items(), key=lambda kv: (show_key(kv[0]), kv[0])):
            name = show_key(key)
            for a, rows in sorted(at.items()):
                says, group = None, "addresses"
                if name.startswith(RTTI):
                    says = orig.rtti_name(name, a)
                    if says == name[4:]:
                        says = None
                    elif self.rtti_agrees(name, a):
                        # The compiler numbers the lambdas of a function (or file) by their order in the source,
                        # and names one in an inline function in another way. The place is right as far as can
                        # be told, the number is not: listed apart.
                        group = "lambda_numbers"
                elif key[0] == "G" and orig.exports.get(a) and name not in orig.exports[a]:
                    says = " ".join(sorted(orig.exports[a]))
                if says:
                    rep[group].append({"symbol": name, "address": hexa(a), "main_says": says,
                                       "rows": [self.row(r) for r in sorted(rows)]})
        self.check_calls(rep)
        self.check_constants(rep)
        self.check_contents(rep, tally)
        return rep

    def drop_edges(self, key, at, placed):
        """A pointer to the end of an array is a section reference to the next object's first byte. Read it as
        "end of the object before" when that is where main has it."""
        out = collections.defaultdict(set)
        for a, rows in at.items():
            for row in rows:
                for r in self.refs[row]:
                    if r.kind == "data" and r.key == key and r.base == a and not (
                            len(at) > 1 and r.other and r.target - r.other[1] in placed.get(r.other[0], ())):
                        out[a].add(row)
        return out

    def row(self, addr):
        return {"address": hexa(addr), "name": self.rows[addr][2]}

    def no_body(self, addr):
        """A body of that name that fits no row is a function that does not match and is not reported."""
        name = self.rows[addr][2]
        fitting = {b for a in self.by_name[name] for b in self.found.get(a, ())}
        return {**self.row(addr), "bodies_that_match_no_row": self.built[name] - len(fitting)}

    def check_calls(self, rep):
        found, unproven = collections.defaultdict(set), collections.defaultdict(set)
        stubs = {a: n for n, a in self.orig.plt.items()}
        for row, refs in self.refs.items():
            for r in refs:
                if r.kind not in ("call", "function", "import"):
                    continue
                name = r.key[1]
                if name not in self.by_name:                # the second __cxx_global_array_dtor of a file is .1
                    name = NUMBERED.sub("", name)
                if r.kind == "import":
                    if r.target != name:
                        found[name, "import", None, r.target].add(row)
                    continue
                dest = r.base
                if dest in self.by_name.get(name, ()) or self.orig.plt.get(name) == dest:
                    continue
                if structor_alias(name) is not None and dest in self.by_name.get(structor_alias(name), ()):
                    continue
                if dest in stubs:
                    found[name, "import", dest, stubs[dest]].add(row)
                elif self.rows.get(dest, ("", 0, ""))[2]:
                    found[name, "other name", dest, self.rows[dest][2]].add(row)
                else:                                       # an unnamed library row, or assembly without a row
                    unproven[name, "row without a name" if dest in self.rows else "no row", dest, ""].add(row)
        for (name, kind, dest, main), rows in sorted(found.items(), key=lambda kv: (kv[0][1], kv[0][0], str(kv[0]))):
            rep["callees"].append({
                "callee": name, "kind": kind, "main": main, "main_address": None if dest is None else hexa(dest),
                "defined_in_our_build": bool(self.built[name]), "rows": [self.row(r) for r in sorted(rows)]})
        places = collections.Counter(k[0] for k in unproven)
        for (name, kind, dest, _), rows in sorted(unproven.items()):
            rep["unproven_callees"].append({"callee": name, "kind": kind, "main_address": hexa(dest),
                                            "places": places[name], "rows": [self.row(r) for r in sorted(rows)]})

    def check_constants(self, rep):
        for row, refs in sorted(self.refs.items()):
            for r in refs:
                if r.literal is None and r.kind != "label":
                    continue
                if r.kind == "label":
                    ok = r.offset == r.target
                else:
                    ok = self.orig.read(r.target, len(r.literal)) == r.literal
                if not ok:
                    rep["constants" if r.kind == "constant" else "jump_tables"].append(
                        {**self.row(row), "at": f"+{r.at:#x}", "kind": r.kind,
                         "main_address": hexa(r.target if r.kind != "label" else row + r.target)})

    def check_contents(self, rep, tally):
        # A symbol with several places is judged at the one most rows use; the others are in "symbols".
        place = {k: max(at.items(), key=lambda kv: (len(kv[1]), -kv[0]))[0] for k, at in tally.items()}
        by = {k: "a reference" for k in place}
        for _ in range(4):                                  # pointers in known tables give further places
            for key in list(place):
                if key not in self.defs:
                    continue
                for off, kind, what, inner in self.defs[key].pointers:
                    if kind == "abs" and what[0] == "data" and what[1] not in place:
                        val = self.orig.pointer(place[key] + off)
                        if val is not None:
                            place[what[1]] = val - inner
                            by[what[1]] = show_key(key)
        places = collections.defaultdict(set, {k: {a} for k, a in place.items()})
        for k, at in tally.items():
            places[k] |= set(at)
        rep["compared_data"] = 0
        for key, addr in sorted(place.items(), key=lambda kv: kv[1]):
            if key not in self.defs:
                continue
            rep["compared_data"] += 1
            same, why = self.same(key, addr, places)
            if same is False:
                name = show_key(key)
                if name.startswith("_ZTS") and self.rtti_agrees(name, addr):    # only a lambda's number differs
                    rep["lambda_numbers"].append({"symbol": name, "address": hexa(addr), "rows": [],
                                                  "main_says": self.orig.rtti_name(name, addr)})
                    continue
                rep["type_names" if name.startswith(("_ZTI", "_ZTS")) else "data"].append(
                    {"symbol": name, "object": "" if key[0] == "G" else key[1], "address": hexa(addr),
                     "size": self.defs[key].size, "difference": why, "placed_by": by[key]})


def structor_alias(name):
    """The other name of a constructor or destructor: without virtual bases the complete and the base variant
    (C1/C2, D1/D2) are one body and the object file may give it either name."""
    alias = re.sub(r"([CD])([12])E", lambda m: f"{m[1]}{3 - int(m[2])}E", name, count=1)
    alias = re.sub(r"([CD])([12])(I.*)$", lambda m: f"{m[1]}{3 - int(m[2])}{m[3]}", name, count=1) \
        if alias == name else alias
    return alias if alias != name else None


def lambda_free(name):
    """A type name without lambda numbers ("4$_10", or "UlvE0_" for a lambda in an inline function)."""
    return re.sub(r"\d+\$_\d+|Ul\w*?E\d*_", "lambda", name)


# ------------------------------------------------------------------ output

def summary(rep):
    sym_rows = {r["address"] for s in rep["symbols"] for p in s["places"][1:] for r in p["rows"]}
    call_rows = {r["address"] for c in rep["callees"] for r in c["rows"]}
    return (f"REFCHECK (rows {rep['rows']}/{rep['o_rows']}, no body {len(rep['no_body'])}, "
            f"symbols {len(rep['symbols'])} in {len(sym_rows)} rows, "
            f"addresses {len(rep['addresses'])}, callees {len(rep['callees'])} in {len(call_rows)} rows, "
            f"jump tables {len(rep['jump_tables'])}, data {len(rep['data'])}, type names {len(rep['type_names'])})")


def open_issues(rep):
    """Everything the report counts as an error, one entry per wrong place: {(address, kind, symbol, main): note}.

    An entry must not change with the rest of the build, so it names no object file and no row that was
    chosen among equal ones. For a symbol with several addresses these are the rows of all but the largest side."""
    out = {}

    def add(address, kind, symbol, main, note=""):
        out.setdefault((address, kind, symbol, main), note)

    for s in rep["symbols"]:
        most = s["places"][0]
        for p in s["places"][1:]:
            for r in p["rows"]:
                add(r["address"], "symbol", s["symbol"], p["address"],
                    f"{r['name']}; {most['address']} in {len(most['rows'])} other rows")
    for a in rep["addresses"]:
        for r in a["rows"]:
            add(r["address"], "address", a["symbol"], a["address"], f"{r['name']}; main says {a['main_says']}")
    for c in rep["callees"]:
        for r in c["rows"]:
            add(r["address"], "callee", c["callee"], c["main_address"] or c["main"], f"{r['name']}; main calls {c['main']}")
    for j in rep["jump_tables"] + rep["constants"]:
        add(j["address"], j["kind"], j["name"], j["main_address"], f"at {j['at']}")
    for kind, group in (("data", "data"), ("type", "type_names")):
        for d in rep[group]:
            # The address main has in place of our pointer, else the first place that differs.
            at = re.match(r"\+(0x[0-9a-f]+): ", d["difference"])
            theirs = re.search(r" in ours, (0x71[0-9a-f]{8})\b.* in main$", d["difference"])
            first = int(d["address"], 16) + (int(at[1], 16) if at else 0)
            add(d["address"], kind, d["symbol"], theirs[1] if theirs else hexa(first - BASE), d["difference"])
    for a in rep["missing"]:
        add(a, "no body", rep["names"][a], "", "no function of our build has these instructions")
    for r in rep["no_body"]:                                # which of the rows it is can change: name the first
        rows = rep["same_name"][r["name"]]
        add(rows[0], "no body", r["name"], "", f"{len(rows)} rows have this name, our build has fewer that match")
    return out


def read_known():
    """The listed issues: ({(address, kind, symbol, main): reason}, what is wrong with the file)."""
    with open(KNOWN, encoding="utf-8", newline="") as f:
        rows = list(csv.reader(f))
    if not rows or rows[0] != KNOWN_HEADER:
        return {}, [f"line 1 is not {','.join(KNOWN_HEADER)}"]
    known, bad = {}, []
    for i, r in enumerate(rows[1:], 2):
        if len(r) != len(KNOWN_HEADER) or not r[4].strip():
            bad.append(f"line {i} does not have five filled columns")
        elif tuple(r[:4]) in known:
            bad.append(f"line {i} repeats an entry")
        else:
            known[tuple(r[:4])] = r[4]
    return known, bad


def gate(rep):
    """Compare the report with the list of known issues; True when they are the same."""
    found, (known, bad) = open_issues(rep), read_known()
    new, gone = sorted(set(found) - set(known)), sorted(set(known) - set(found))
    for x in bad:
        print(f"  data/known_reference_issues.csv: {x}")
    for title, items, notes in (("not on the list", new, found), ("listed but no longer found, delete the line", gone, known)):
        for x in items[:50]:
            print(f"  {title}: {' '.join(filter(None, x))} ({notes[x]})")
        if len(items) > 50:
            print(f"  ... and {len(items) - 50} more")
    counts = f"compared {rep['rows']} of {rep['o_rows']} functions, open issues {len(found)}"
    if new or gone or bad:
        print(f"REFERENCES FAIL ({counts}: {len(new)} not in data/known_reference_issues.csv, "
              f"{len(gone)} listed there but gone{', the file is malformed' if bad else ''})")
        return False
    print(f"REFERENCES OK ({counts})")
    return True


def print_report(rep, limit):
    def rows(items, pad):
        for r in items[:limit]:
            print(f"{pad}{r['address']} {r['name']}")
        if len(items) > limit:
            print(f"{pad}... and {len(items) - limit} more")

    def head(title, items):
        if items:
            print(f"\n{title}: {len(items)}")
        return items

    def places(items):
        for s in items:
            print(f"  {s['symbol']}" + (f"  [{s['object']}]" if s["object"] else ""))
            for p in s["places"]:
                extra = [f"contents {p['contents']}"] if "contents" in p else []
                extra += [f"main's type {p['main_type']}"] if p.get("main_type") else []
                extra += ["also reached as " + ", ".join(p["also_reached_as"][:3])] if p["also_reached_as"] else []
                print(f"    main {p['address']}: {len(p['rows'])} rows" + "".join("; " + x for x in extra))
                rows(p["rows"], "      ")

    print(summary(rep))
    if rep["missing"]:
        print(f"O rows without a matching body in the build: {' '.join(rep['missing'][:limit])}")
    lent = sorted(rep["no_body"], key=lambda r: not r["bodies_that_match_no_row"])
    rows(head("O rows without a body of their own", lent), "  ")
    for r in lent:
        if r["bodies_that_match_no_row"]:
            print(f"  NOT MATCHED: {r['address']}: {r['bodies_that_match_no_row']} function(s) of this name in our "
                  "build match no row")
    places(head("Symbols main has at more than one address", rep["symbols"]))
    for a in head("Symbols at an address that main gives another name", rep["addresses"]):
        print(f"  {a['symbol']}\n    main {a['address']} is {a['main_says']}")
        rows(a["rows"], "      ")
    for c in head("Wrong callees", rep["callees"]):
        print(f"  {c['callee']}\n    {c['kind']}: main calls {c['main']} {c['main_address'] or ''}"
              + ("" if c["defined_in_our_build"] else "; no definition under our name"))
        rows(c["rows"], "      ")
    for j in head("Jump tables that differ", rep["jump_tables"]) + head("Constants that differ", rep["constants"]):
        print(f"  {j['address']} {j['name']} {j['at']} ({j['kind']}, main {j['main_address']})")
    for title, items in (("Data that differs", rep["data"]),
                         ("Type names and typeinfo that differ", rep["type_names"])):
        for d in head(title, items)[:None if title[0] == "D" else limit]:
            print(f"  {d['address']} {d['symbol']}" + (f"  [{d['object']}]" if d["object"] else "")
                  + f" ({d['size']} bytes) {d['difference']}")
    for a in head("Not errors: lambdas main numbers differently", rep["lambda_numbers"])[:limit]:
        print(f"  {a['symbol']}\n    main {a['address']} is {a['main_says']}")
    places(head("Not errors: constants main holds more than once, equal to ours at every place", rep["copies"]))
    multi = [c for c in rep["unproven_callees"] if c["places"] > 1]
    n = len({r["address"] for c in rep["unproven_callees"] for r in c["rows"]})
    print(f"\nNot provable: {len(rep['unproven_callees'])} callees in {n} rows whose code in main has no name; "
          f"{len(multi)} of these entries belong to a name that main has at several addresses")
    for c in multi:
        print(f"  {c['callee']} main {c['main_address']}: {len(c['rows'])} rows")


def one_function(rc, rep, want):
    """Every reference of one function with what the report says about it."""
    addrs = rc.by_name.get(want) or ({int(want, 16) - BASE} if re.fullmatch(r"0x[0-9a-fA-F]+", want) else set())
    addrs = [a for a in sorted(addrs) if a in rc.refs]
    if not addrs:
        sys.exit(f"{want}: not an O row with a body of its own in the build")
    bad = {(s["symbol"], s["object"]): s for s in rep["symbols"]}
    twice = {(s["symbol"], s["object"]) for s in rep["copies"]}
    says = {(a["symbol"], a["address"]): a["main_says"] for a in rep["addresses"]}
    calls = {(c["callee"], r["address"]): c for c in rep["callees"] for r in c["rows"]}
    nope = {(c["callee"], r["address"]) for c in rep["unproven_callees"] for r in c["rows"]}
    differ = {(d["symbol"], d["object"]): d["difference"] for d in rep["data"] + rep["type_names"]}
    wrong = {(j["address"], j["at"]) for j in rep["jump_tables"] + rep["constants"]}
    users = rc.tally()
    out = []
    for a in addrs:
        lines = []
        for r in rc.refs[a]:
            name = show_key(r.key)
            ident = name, "" if r.key[0] == "G" else r.key[1]
            main = r.target if r.kind == "import" else hexa(r.base if r.kind in ("data", "call", "function")
                                                            else a + r.target if r.kind == "label" else r.target)
            if r.kind == "data":
                others = {hexa(b): len(v - {a}) for b, v in users[r.key].items() if v - {a}}
                if ident in bad:
                    verdict = "DISAGREES: " + ", ".join(f"{b} in {n} other rows" for b, n in sorted(others.items()))
                elif (name, main) in says:
                    verdict = "WRONG: main says " + says[name, main]
                elif ident in differ:
                    verdict = "contents differ: " + differ[ident]
                elif ident in twice:
                    verdict = "a constant main holds more than once"
                else:
                    n = others.get(main, 0)
                    verdict = f"agrees with {n} other rows" if n else "not provable: the only user"
            elif r.kind in ("call", "function", "import"):
                c = calls.get((name, hexa(a)))
                verdict = f"WRONG: main has {c['main']}" if c else \
                    "not provable: main's function has no name" if (name, hexa(a)) in nope else "ok"
            elif r.kind == "unresolved":
                verdict = "not resolved"
            else:
                verdict = "DIFFERS" if (hexa(a), f"+{r.at:#x}") in wrong else "ok"
            lines.append({"at": f"+{r.at:#x}", "kind": r.kind, "symbol": name, "offset": r.offset,
                          "main_address": main, "verdict": verdict})
        out.append({**rc.row(a), "several_equal_copies": a in rc.unclear, "references": lines})
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("-f", "--function", help="mangled name or 0x71... address of one O row")
    ap.add_argument("--json", action="store_true")
    ap.add_argument("--all", action="store_true", help="print every row of a list")
    ap.add_argument("--gate", action="store_true", help="fail unless data/known_reference_issues.csv lists all that is found")
    a = ap.parse_args()
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    if not os.path.exists(check.MAIN_ELF) or not check.object_paths():
        print("REFCHECK: main.elf or the built objects are missing (run tools/gate.sh first)")
        sys.exit(2)
    rc = RefCheck()
    rep = rc.run()
    if a.gate:
        sys.exit(0 if gate(rep) else 1)
    if a.function:
        res = one_function(rc, rep, a.function)
        if a.json:
            print(json.dumps(res, indent=1))
            return
        for f in res:
            print(f"{f['address']} {f['name']}"
                  + (" (several bodies in the build fit this row)" if f["several_equal_copies"] else ""))
            for r in f["references"]:
                plus = f"+{r['offset']:#x}" if r["kind"] == "data" and r["offset"] else ""
                print(f"  {r['at']:8} {r['kind']:10} {r['main_address']} {r['symbol']}{plus}: {r['verdict']}")
    elif a.json:
        print(json.dumps({"summary": summary(rep), **rep}, indent=1))
    else:
        print_report(rep, 10 ** 9 if a.all else 6)


if __name__ == "__main__":
    main()
