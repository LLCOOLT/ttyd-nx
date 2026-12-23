#!/usr/bin/env python3
"""Recover translation-unit (source file) boundaries in main's .text and write data/units.csv.

  python tools/units.py [--out data/units.csv]

The linker placed code object by object, so each source file is one contiguous address range.
docs/TOOLCHAIN.md describes the evidence, the confidence levels and the naming rule.
"""
import argparse
import bisect
import collections
import csv
import glob
import os
import re
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import paths  # noqa: E402
from funcindex import read_ptr, uleb  # noqa: E402
from name_registrations import Image  # noqa: E402

ROOT = paths.ROOT
BASE = 0x7100000000


def sext(v, bits):
    return v - (1 << bits) if v & (1 << (bits - 1)) else v


# ------------------------------------------------------------------ inputs

def load_functions():
    with open(os.path.join(ROOT, "data", "functions.csv"), newline="") as f:
        return [(int(r["Address"], 16) - BASE, int(r["Size"]), r["Name"], r["Quality"]) for r in csv.DictReader(f)]


def fde_order(img):
    """Function start addresses in .eh_frame order (the order the compiler emitted them)."""
    ehseg = None
    with open(paths.MAIN_ELF, "rb") as f:
        from elftools.elf.elffile import ELFFile
        for s in ELFFile(f).iter_segments():
            if s["p_type"] == "PT_GNU_EH_FRAME":
                ehseg = s["p_vaddr"]
    hdr = img.read(ehseg, 16)
    eh_ptr, _ = read_ptr(hdr, 4, hdr[1], ehseg + 4)
    b, fs, d = img.seg(eh_ptr)
    data = d[eh_ptr - b:fs]
    cie_enc, out, i = {}, [], 0
    while i + 4 <= len(data):
        length = struct.unpack_from("<I", data, i)[0]
        if length == 0:
            break
        start = i + 4
        cie_id = struct.unpack_from("<I", data, start)[0]
        if cie_id == 0:
            j = start + 5
            end = data.index(b"\0", j)
            aug = data[j:end].decode()
            j = end + 1
            _, j = uleb(data, j)
            _, j = uleb(data, j)
            j += 1
            enc = 0
            if aug.startswith("z"):
                _, j = uleb(data, j)
                for c in aug[1:]:
                    if c == "R":
                        enc = data[j]
                        j += 1
                    elif c == "P":
                        penc = data[j]
                        j += 1
                        _, j = read_ptr(data, j, penc, eh_ptr + j)
                    elif c == "L":
                        j += 1
            cie_enc[i] = enc
        else:
            enc = cie_enc[start - cie_id]
            pc, _ = read_ptr(data, start + 4, enc, eh_ptr + start + 4)
            out.append(pc)
        i = start + length
    return out


class Scan:
    """Per-function direct data references and call targets, decoded from the raw instruction words."""

    def __init__(self, img, funcs):
        words = img.words
        self.refs, self.calls = [], []
        for a, s, _, _ in funcs:
            reg, rr, cc = {}, [], []
            for pc in range(a, a + s, 4):
                w = words[pc >> 2]
                if (w & 0x9F000000) == 0x90000000:  # adrp
                    reg[w & 31] = (pc & ~0xFFF) + (sext((((w >> 5) & 0x7FFFF) << 2) | ((w >> 29) & 3), 21) << 12)
                elif (w & 0xFF800000) == 0x91000000:  # add (immediate), 64-bit
                    rn, rd = (w >> 5) & 31, w & 31
                    if rn in reg:
                        rr.append((reg[rn] + (((w >> 10) & 0xFFF) << (12 if (w >> 22) & 1 else 0)), "add"))
                    reg.pop(rd, None)
                elif (w & 0x3B000000) == 0x39000000:  # ldr/str (unsigned offset)
                    rn, rt, size, v, opc = (w >> 5) & 31, w & 31, w >> 30, (w >> 26) & 1, (w >> 22) & 3
                    scale = 4 if v and opc & 2 else size
                    if rn in reg:
                        got = size == 3 and not v and opc == 1
                        rr.append((reg[rn] + (((w >> 10) & 0xFFF) << scale), "ld8" if got else ("st" if opc == 0 else "ld")))
                    if not v and opc:
                        reg.pop(rt, None)
                elif (w & 0xFC000000) == 0x94000000:  # bl
                    cc.append(pc + (sext(w & 0x3FFFFFF, 26) << 2))
                    for k in [k for k in reg if k <= 18]:
                        del reg[k]
                elif (w & 0xFC000000) == 0x14000000:  # b (tail call when it leaves the function)
                    t = pc + (sext(w & 0x3FFFFFF, 26) << 2)
                    if not a <= t < a + s:
                        cc.append(t)
                elif ((w >> 25) & 0xF) in (0b1000, 0b1001, 0b0101, 0b1101):  # data processing: kills rd
                    reg.pop(w & 31, None)
            self.refs.append(rr)
            self.calls.append(cc)


# ------------------------------------------------------------------ evidence

class Ev:
    """Everything known about the function list, indexed by function number."""

    def __init__(self):
        self.img = Image()
        self.funcs = load_functions()
        self.addrs = [f[0] for f in self.funcs]
        self.index = {a: i for i, a in enumerate(self.addrs)}
        self.n = len(self.funcs)
        self.scan = Scan(self.img, self.funcs)
        self.fde = [a for a in fde_order(self.img) if a in self.index]
        self.fde_pos = {a: i for i, a in enumerate(self.fde)}
        b, fs, _ = self.img.segs[2]
        self.bss = b + fs
        # the GOT follows .dynamic; it is the dense run of 64-bit load targets there
        with open(paths.MAIN_ELF, "rb") as f:
            from elftools.elf.elffile import ELFFile
            dyn = ELFFile(f).get_section_by_name(".dynamic")
            dyn_end = dyn["sh_addr"] + dyn["sh_size"]
        lds = sorted({t for rr in self.scan.refs for t, k in rr if k == "ld8" and dyn_end <= t < self.bss})
        end = lds[0] if lds else dyn_end
        for t in lds:
            if t - end > 0x100:
                break
            end = t + 8
        self.got = (dyn_end, end)

    def is_helper(self, i):
        """libc++'s hidden throw helpers (__throw_length_error, ...): 12 bytes, a frame and a call to abort.
        Built with internal linkage, so every file that uses one has its own copy."""
        if not hasattr(self, "_abort"):
            c = collections.Counter(cc[0] for f, cc in zip(self.funcs, self.scan.calls) if f[1] == 12 and len(cc) == 1)
            self._abort = c.most_common(1)[0][0]
        return self.funcs[i][1] == 12 and self.scan.calls[i] == [self._abort]

    def func_at(self, addr):
        """Index of the function containing addr (or the one before it)."""
        return bisect.bisect_right(self.addrs, addr) - 1

    def is_guarded(self, i):
        """A guarded initialiser (template static member, inline variable): loads a guard byte first."""
        a, s = self.funcs[i][0], self.funcs[i][1]
        for pc in range(a, min(a + s, a + 40), 4):
            w = self.img.words[pc >> 2]
            if (w & 0xFFFFFC00) == 0x08DFFC00:  # ldarb
                return True
        return False


def init_boundaries(ev):
    """Static initialisers. A file's _GLOBAL__sub_I_ function is the last one the compiler emits for it, so
    in .eh_frame (emission order) the next record starts the next file. The function itself can sit a
    little before the end of its file in .text (it shares the .text.startup section with earlier
    initialisers), so the boundary is taken from the .eh_frame order, not from its own address."""
    out = []
    for a in ev.img.init_array:
        i = ev.index[a]
        if ev.is_guarded(i):
            out.append((a, None, "guarded"))
            continue
        p = ev.fde_pos[a]
        # the file ends at the furthest address emitted up to and including the initialiser
        end = max(x for x in ev.fde[max(0, p - 512):p + 1] if x >= a)
        j = ev.index[end] + 1
        nxt = ev.fde[p + 1] if p + 1 < len(ev.fde) else None
        out.append((a, j, "init" if end == a else "init+eh_frame"))
        if nxt is not None and j < ev.n and ev.addrs[j] != nxt:
            print(f"warning: initialiser {BASE + a:#x}: next record {BASE + nxt:#x}, next function {BASE + ev.addrs[j]:#x}")
    return out


AS_OBJ = os.path.join(ROOT, "build", "obj", "lib", "angelscript")
AS_PATH = re.compile(rb"D:/NX/GogoS_New/common/inside/program/library/angelscript2_35_0/(add_on/[\w/]+)\.cpp")


def object_symbols(path):
    from elftools.elf.elffile import ELFFile
    out = {}
    with open(path, "rb") as f:
        st = ELFFile(f).get_section_by_name(".symtab")
        for s in st.iter_symbols():
            if s["st_info"]["type"] == "STT_FUNC" and s["st_shndx"] != "SHN_UNDEF":
                out[s.name] = (s["st_info"]["bind"] != "STB_WEAK", s["st_size"])
    return out


def angelscript_units(ev):
    """AngelScript files, located by the functions each compiled object defines (names in functions.csv)
    and by the __FILE__ strings the add-ons pass to __assert_fail. Returns [(unit, first, last, evidence)]
    with first/last function indices, in address order."""
    objs = sorted(glob.glob(os.path.join(AS_OBJ, "**", "*.o"), recursive=True))
    if not objs:
        sys.exit("units: build/obj/lib/angelscript is empty; run configure.py and ninja first")
    count = collections.Counter(f[2] for f in ev.funcs if f[2])
    ev.as_size = {}  # unit -> bytes of the object's own (non-inline) functions in our build
    where = collections.defaultdict(list)  # function index -> [(unit, strong)]
    byname = {f[2]: i for i, f in enumerate(ev.funcs) if f[2] and count[f[2]] == 1}
    for o in objs:
        rel = os.path.relpath(o, AS_OBJ).replace(os.sep, "/")[:-2]
        unit = "AngelScript/" + (rel.split("/")[0] + "/" + rel.split("/")[-1] if rel.startswith("add_on") else rel.split("/")[-1])
        syms = object_symbols(o)
        ev.as_size[unit] = sum(size for strong, size in syms.values() if strong)
        for name, (strong, _) in syms.items():
            if name in byname:
                where[byname[name]].append((unit, strong))
    # __FILE__ strings of the add-ons: every function that references one is in that file
    ro_b, ro_fs, ro_d = ev.img.segs[1]
    paths_at = {}
    for m in AS_PATH.finditer(ro_d[:ro_fs]):
        rel = m.group(1).decode()
        paths_at[ro_b + m.start()] = "AngelScript/" + rel.split("/")[0] + "/" + rel.split("/")[-1]
    for i, rr in enumerate(ev.scan.refs):
        for t, k in rr:
            if t in paths_at:
                where[i].append((paths_at[t], True))
    # main run of each unit: strong hits, largest cluster (stray name collisions are ignored)
    hits = collections.defaultdict(list)
    for i, us in where.items():
        for u, strong in us:
            if strong:
                hits[u].append(i)
    runs = []
    for u, ix in hits.items():
        ix.sort()
        clusters, cur = [], [ix[0]]
        for i in ix[1:]:
            if ev.addrs[i] - ev.addrs[cur[-1]] > 0x10000:
                clusters.append(cur)
                cur = []
            cur.append(i)
        clusters.append(cur)
        best = max(clusters, key=len)
        if len(best) >= 2 or len(ix) == 1:
            runs.append([best[0], best[-1], u, len(best)])
    runs.sort()
    ev.as_where = where
    return runs, where


# ------------------------------------------------------------------ joins: evidence that two functions share a file

DATA = 0xE92000  # start of .data; its first word is referenced from everywhere (shared), so it is skipped
RO_LOCAL = 0xCF0000  # .rodata below this is merged string/constant pools, shared between files
JOIN_SPAN = 0x40000  # a "file-local" target referenced over a wider range than this is treated as shared


def data_class(ev, t):
    """'bss', 'data' or 'ro' for a direct reference to file-local data, else None. Direct (adrp+add/ldr,
    not GOT) references reach only internal or hidden symbols; global objects go through the GOT."""
    if t >= ev.bss:
        return "bss"
    if DATA <= t < ev.bss:
        return None if ev.got[0] <= t < ev.got[1] or t == DATA else "data"
    if RO_LOCAL <= t < DATA:
        return "ro"
    return None


def local_name(name):
    """True for names with internal linkage: file-local functions, anonymous namespaces, lambdas."""
    return name.startswith("_ZL") or "_GLOBAL__N" in name or "$_" in name or name.startswith("_ZZL")


LAMBDA_ENCLOSING = re.compile(r"^_ZN?K?St3__110__function6__funcIZ(.+?)E\d+\$_\d+")
LOCAL_ENTITY = re.compile(r"^_ZZ(.+?)E(?:NK?)?\d+(?:\$_\d+|[A-Za-z_])")


def enclosing_of(name):
    """Mangled name of the function a lambda or local entity is defined in, if the name says so."""
    m = LAMBDA_ENCLOSING.match(name) or LOCAL_ENTITY.match(name)
    return "_Z" + m.group(1) if m else None


class Joins:
    """Intervals of functions that must be in one file, with the evidence for each."""

    def __init__(self, ev, hard):
        self.ev = ev
        self.hard = hard  # sorted cut positions (function index that starts a file)
        self.items = []   # (lo, hi, kind)
        self.rejected = collections.Counter()

    def seg(self, i):
        return bisect.bisect_right(self.hard, i)

    def add(self, ix, kind, span=JOIN_SPAN):
        lo, hi = min(ix), max(ix)
        if lo == hi:
            return
        if self.seg(lo) != self.seg(hi):
            self.rejected[kind, "crosses a fixed boundary"] += 1
            return
        if span and self.ev.addrs[hi] - self.ev.addrs[lo] > span:
            self.rejected[kind, "too wide"] += 1
            return
        self.items.append((lo, hi, kind))


def collect_joins(ev, hard, as_runs):
    J = Joins(ev, hard)
    funcs = ev.funcs
    byname = collections.defaultdict(list)
    for i, f in enumerate(funcs):
        if f[2]:
            byname[f[2]].append(i)
    # file-local data
    users = collections.defaultdict(set)
    for i, rr in enumerate(ev.scan.refs):
        for t, k in rr:
            c = data_class(ev, t)
            if c:
                users[c, t].add(i)
    ev.local_data = {}
    for (c, t), ix in users.items():
        if len({J.seg(i) for i in ix}) == 1:
            ev.local_data[c, t] = ix
        J.add(ix, "data")
    # calls to file-local functions (named ones, and libc++'s per-file hidden helpers)
    for i, cc in enumerate(ev.scan.calls):
        for t in cc:
            j = ev.index.get(t)
            if j is None or j == i:
                continue
            name = funcs[j][2]
            if (name and local_name(name)) or ev.is_helper(j):
                J.add((i, j), "call")
    # lambdas and local entities: same file as the enclosing function
    for i, f in enumerate(funcs):
        enc = f[2] and enclosing_of(f[2])
        if enc and len(byname.get(enc, ())) == 1:
            J.add((i, byname[enc][0]), "lambda")
    # script natives: same file as the static constructor that registers them
    with open(paths.table("script_api.csv"), newline="") as f:
        for r in csv.DictReader(f):
            if r["Address"] and r["CallSite"]:
                a, s = int(r["Address"], 16) - BASE, int(r["CallSite"], 16) - BASE
                if a in ev.index and BASE <= int(r["Address"], 16) and s < len(ev.img.text):
                    J.add((ev.index[a], ev.func_at(s)), "registration")
    for lo, hi, u, _ in as_runs:
        J.add((lo, hi), "as-object", span=None)
    # an inline/template function the object also defines (weak) and that follows it: the copy the linker
    # kept is the first one, so it belongs to that object
    for k, (lo, hi, u, _) in enumerate(as_runs):
        nxt = as_runs[k + 1][0] if k + 1 < len(as_runs) else hi + 1
        for i in range(hi + 1, nxt):
            if (u, False) in ev.as_where.get(i, ()):
                J.add((lo, i), "as-object", span=None)
    return J


# ------------------------------------------------------------------ owners: which class or namespace a function belongs to

CTOR_DTOR = re.compile(r"^(C[123]|D[012])")


def nested_owner(name, structors=True):
    """namespace::Class of a mangled member function (or namespace of a free function), else None.
    Library namespaces (std, nn, ...) count too; templates stop the walk."""
    m = re.match(r"^_ZN([KVR]*)(.*)$", name)
    if not m:
        return None  # free function in the global namespace
    s, parts = m.group(2), []
    if s.startswith("St"):
        parts.append("std")
        s = s[2:]
    while s:
        if s.startswith("12_GLOBAL__N_1"):
            s = s[14:]
            continue
        n = re.match(r"\d+", s)
        if n:
            k = int(n.group())
            parts.append(s[n.end():n.end() + k])
            s = s[n.end() + k:]
            continue
        if CTOR_DTOR.match(s):  # constructor/destructor: the owner is the class itself
            return ("::".join(parts) or None) if structors else None
        break
    if s.startswith("I"):  # a template instantiation: emitted wherever it is first used, so it says nothing
        return None
    return "::".join(parts[:-1]) or None


LIBRARY_NAMESPACES = ("std", "__cxxabiv1", "nn", "nw")  # inline library/SDK code is emitted in the files using it


def owner_of(name, structors=True):
    """Label used to group functions: a C++ class or namespace, else None. With structors=False,
    constructors and destructors give no label: an implicit or inline one is emitted in whichever file
    needs it (a lambda inside one still does, since the lambda is local to its file)."""
    if not name:
        return None
    enc = enclosing_of(name)
    o = nested_owner(enc, True) if enc else nested_owner(name, structors)
    if not o or o.split("::")[0] in LIBRARY_NAMESPACES:
        return None
    return o


def script_natives(ev):
    """Function index -> script namespace, for the global-function natives in build/tables/script_api.csv."""
    out = {}
    with open(paths.table("script_api.csv"), newline="") as f:
        for r in csv.DictReader(f):
            if r["Address"] and r["Kind"] == "GlobalFunction":
                i = ev.index.get(int(r["Address"], 16) - BASE)
                if i is not None:
                    out[i] = r["Namespace"] or "global"
    return out


def related(a, b):
    """Same owner, or one nested in the other."""
    return a == b or a.startswith(b + "::") or b.startswith(a + "::")


# ------------------------------------------------------------------ segmentation

RANK = {"high": 3, "medium": 2, "low": 1}
MIN_LABEL_SIZE = 16


def order_blocked(ev, lo, hi, local_data):
    """Cut positions in [lo, hi) that would put a file-local object of a later function before one of an
    earlier function. Each output section (.bss, .data, .rodata) is laid out in file order, like .text."""
    blocked = set()
    for c in ("bss", "data", "ro"):
        pts = collections.defaultdict(list)
        for (cc, t), ix in local_data.items():
            if cc == c:
                for i in ix:
                    if lo <= i < hi:
                        pts[i].append(t)
        if not pts:
            continue
        prefix, cur = {}, -1
        for j in range(lo, hi):
            prefix[j] = cur
            if j in pts:
                cur = max(cur, max(pts[j]))
        cur = 1 << 62
        for j in range(hi - 1, lo, -1):
            if j in pts:
                cur = min(cur, min(pts[j]))
            if prefix[j] > cur:
                blocked.add(j)
    return blocked


class Segmenter:
    def __init__(self, ev):
        self.ev = ev
        inits = init_boundaries(ev)
        self.as_runs, _ = angelscript_units(ev)
        self.hard = {}  # cut position -> (evidence, confidence)
        for a, j, kind in inits:
            if j is not None and j < ev.n:
                how = " (.eh_frame order)" if kind != "init" else ""
                self.hard[j] = (f"static initialiser {BASE + a:#x} ends the previous unit{how}", "high")
        self.inits = inits
        hard = sorted(self.hard)
        self.joins = collect_joins(ev, hard, self.as_runs)
        n = ev.n
        diff = [0] * (n + 2)
        for lo, hi, _ in self.joins.items:
            diff[lo + 1] += 1
            diff[hi + 1] -= 1
        self.blocked, run = [False] * (n + 1), 0
        for j in range(n + 1):
            run += diff[j]
            self.blocked[j] = run > 0
        bounds = [0] + hard + [n]
        self.segments = list(zip(bounds, bounds[1:]))
        for lo, hi in self.segments:
            for j in order_blocked(ev, lo, hi, ev.local_data):
                self.blocked[j] = True
        # labels
        self.natives = script_natives(ev)
        self.as_label = {}
        for lo, hi, u, _ in self.as_runs:
            for i in range(lo, hi + 1):
                self.as_label[i] = u
        # Tiny functions are left out: byte-identical trivial bodies can carry another function's name.
        # A constructor or destructor gives only a weak label (it may be an inline one emitted elsewhere).
        self.label, self.weak = [], set()
        for i, f in enumerate(ev.funcs):
            lab = self.as_label.get(i) or (owner_of(f[2], False) if f[1] >= MIN_LABEL_SIZE else None)
            if lab is None and f[1] >= MIN_LABEL_SIZE and owner_of(f[2]):
                lab = owner_of(f[2])
                self.weak.add(i)
            self.label.append(lab)
        self.name_label = self.label
        # call graph (undirected) for affinity
        self.adj = collections.defaultdict(collections.Counter)
        for i, cc in enumerate(ev.scan.calls):
            for t in cc:
                j = ev.index.get(t)
                if j is not None and j != i:
                    self.adj[i][j] += 1
                    self.adj[j][i] += 1

    def blocks(self, lo, hi):
        out, start = [], lo
        for j in range(lo + 1, hi):
            if not self.blocked[j]:
                out.append((start, j))
                start = j
        out.append((start, hi))
        return out

    def block_label(self, b):
        c = collections.Counter()
        for i in range(*b):
            if self.label[i]:
                c[self.label[i]] += self.ev.funcs[i][1]
        if not c:
            return None
        lab, size = c.most_common(1)[0]
        return lab if size * 2 >= sum(c.values()) else None

    def is_weak(self, b, lab):
        return all(i in self.weak for i in range(*b) if self.label[i] == lab)

    def affinity(self, b, others):
        return sum(self.adj[i][j] for i in range(*b) for j in others)

    def split(self, left, pending, right):
        """Cut position between the functions `left` (one file) and the block `right` (the next), with the
        unlabelled blocks `pending` in between: the one that keeps the most calls inside each side."""
        lf = set(left)
        rf = set(range(*right))
        aff = [(self.affinity(b, lf), self.affinity(b, rf)) for b in pending]
        scores = []
        for k in range(len(pending) + 1):
            scores.append(sum(a for a, _ in aff[:k]) + sum(r for _, r in aff[k:]))
        top = max(scores)
        best_k = max(k for k, s in enumerate(scores) if s == top)  # ties: unlabelled code stays with the left file
        decided = scores.count(top) == 1 and any(a or r for a, r in aff)
        return (pending[best_k][0] if best_k < len(pending) else right[0]), decided

    def run(self):
        cuts = dict(self.hard)
        used = set()  # owners that already had a unit: a later run of them is inline code emitted elsewhere
        for lo, hi in self.segments:
            group_label, group_funcs, pending, group_weak = None, [], [], False
            for b in self.blocks(lo, hi):
                lab = self.block_label(b)
                if lab in used and not (group_label and related(group_label, lab)):
                    lab = None
                if lab is None:
                    pending.append(b)
                    continue
                if group_label is None and pending:
                    # unlabelled code at the start of a segment joins the first owner only up to the
                    # first block that has calls with it; anything before that is a unit of its own
                    pos, decided = self.split(group_funcs, pending, b)
                    if pos != pending[0][0]:
                        cuts[pos] = (f"unlabelled code before {lab}, split by call affinity", "low")
                        pending = [p for p in pending if p[0] >= pos]
                        group_funcs = []
                if group_label is None or related(group_label, lab):
                    if group_label is None:
                        group_weak = self.is_weak(b, lab)
                    group_label = group_label or lab
                    for p in pending:
                        group_funcs.extend(range(*p))
                    group_funcs.extend(range(*b))
                    pending = []
                    continue
                pos, decided = self.split(group_funcs, pending, b)
                both_as = group_label.startswith("AngelScript/") and lab.startswith("AngelScript/")
                if both_as and pending and self.ev.as_size.get(group_label):
                    # between two AngelScript objects: the left one ends once it holds as much code as
                    # its own functions take in our build (inline code it emits only adds to that)
                    start = self.ev.addrs[min(group_funcs)]
                    cands = [p[0] for p in pending] + [b[0]]
                    pos = next((c for c in cands if self.ev.addrs[c] - start >= self.ev.as_size[group_label]),
                               b[0])
                    decided = "size"
                weak = group_weak or self.is_weak(b, lab)
                if not pending:
                    conf = "high" if both_as else ("low" if weak else "medium")
                    why = "only possible position between " + ("AngelScript objects" if both_as else
                                                               "destructor owners" if weak else "different owners")
                else:
                    conf = "medium" if both_as else "low"
                    why = ("between AngelScript objects" if both_as else
                           "owner change (destructors)" if weak else "owner change") + \
                        (", placed by the object's code size" if decided == "size" else
                         ", placed by call affinity" if decided else ", position not fixed")
                cuts[pos] = (f"{why} ({group_label} / {lab})", conf)
                used.add(group_label)
                group_label, group_weak = lab, self.is_weak(b, lab)
                group_funcs = [i for p in pending for i in range(*p) if p[0] >= pos] + list(range(*b))
                pending = []
            if group_label:
                used.add(group_label)
        self.cuts = cuts
        return cuts


# ------------------------------------------------------------------ naming and output

def snake(name):
    s = re.sub(r"([a-z0-9])([A-Z])", r"\1_\2", name)
    s = re.sub(r"([A-Z]+)([A-Z][a-z])", r"\1_\2", s)
    return s.lower()


def label_path(label):
    """Unit path for an owner label: namespaces as directories, the class in snake case."""
    if label.startswith("AngelScript/"):
        return label
    if label.startswith("script:"):
        return "script/" + label[7:].replace("::", "/")
    parts = label.split("::")
    if len(parts) == 1:
        return ("global/" + snake(parts[0])) if parts[0][:1].isupper() else parts[0]
    last = parts[-1]
    return "/".join(parts[:-1] + [snake(last) if last[:1].isupper() else last])


def unit_name(sg, lo, hi):
    c = collections.Counter()
    for i in range(lo, hi):
        size = sg.ev.funcs[i][1]
        if i in sg.natives:
            c["script:" + sg.natives[i]] += size
        elif sg.name_label[i]:
            c[sg.name_label[i]] += size
    for lab in c:
        if lab.startswith("AngelScript/"):
            return lab, lab
    if not c:
        return None, None
    return label_path(c.most_common(1)[0][0]), c.most_common(1)[0][0]


def build_units(sg):
    ev = sg.ev
    cuts = sg.run()
    # the AngelScript objects end with the last function the last one defines
    last = max(hi for lo, hi, u, k in sg.as_runs)
    for lo, hi, kind in sg.joins.items:
        if kind == "as-object" and lo <= last <= hi:
            last = max(last, hi)
    if last + 1 not in cuts:
        cuts[last + 1] = ("end of the AngelScript objects (last function an object defines)", "medium")
    pos = sorted(set(cuts) | {0})
    start_ev = dict(cuts)
    start_ev[0] = ("start of .text", "high")
    units = []
    for k, lo in enumerate(pos):
        hi = pos[k + 1] if k + 1 < len(pos) else ev.n
        end_ev = start_ev[hi] if hi in start_ev else ("end of .text", "high")
        name, label = unit_name(sg, lo, hi)
        conf = min(start_ev[lo][1], end_ev[1], key=RANK.get)
        # inside: is it provably one file (no free cut position), or one owner, or possibly several files?
        free = sum(1 for j in range(lo + 1, hi) if not sg.blocked[j])
        owners = []
        for i in range(lo, hi):
            lab = sg.label[i]
            if lab and not any(related(lab, o) for o in owners):
                owners.append(lab)
        # share of the unit's bytes in blocks of joined functions that carry an owner
        total = sum(ev.funcs[i][1] for i in range(lo, hi)) or 1
        known = sum(ev.funcs[i][1] for b in sg.blocks(lo, hi) if sg.block_label(b) for i in range(*b))
        if free == 0:
            inside = "one file (every position inside is joined)"
        elif len(owners) <= 1 and known * 2 >= total:
            inside = f"one owner over {100 * known // total}% of the bytes, {free} unproven positions"
            conf = min(conf, "medium", key=RANK.get)
        else:
            inside = (f"may hold several files ({free} unproven positions, {len(owners)} owners, "
                      f"{100 * known // total}% of the bytes with an owner)")
            conf = "low"
        units.append({"lo": lo, "hi": hi, "name": name, "label": label, "start": start_ev[lo], "end": end_ev,
                      "conf": conf, "inside": inside})
    # names: unlabelled units are numbered after their address; repeated names get a suffix
    seen = collections.Counter()
    for u in units:
        if not u["name"]:
            u["name"] = f"unknown/{BASE + ev.addrs[u['lo']]:x}"
        seen[u["name"]] += 1
        if seen[u["name"]] > 1:
            u["name"] += f"_{seen[u['name']]}"
    return units


def keep_names(ev, units, path):
    """Units whose name in the present table is a file of src/ keep it: those names were given by hand."""
    if not os.path.isfile(path):
        return
    with open(path, newline="") as f:
        given = {int(r["Start"], 16): r["Unit"] for r in csv.DictReader(f)}
    given = {start: name for start, name in given.items() if os.path.isfile(os.path.join(ROOT, "src", name + ".cpp"))}
    for u in units:
        u["name"] = given.get(BASE + ev.addrs[u["lo"]], u["name"])
    seen = collections.Counter()
    for u in units:
        seen[u["name"]] += 1
        if seen[u["name"]] > 1:
            u["name"] += f"_{seen[u['name']]}"


def end_addr(ev, i):
    """Address where function i's unit space ends: the next function's start (padding included)."""
    return ev.addrs[i + 1] if i + 1 < ev.n else len(ev.img.text)


def write_csv(ev, units, path):
    with open(path, "w", newline="") as f:
        w = csv.writer(f, lineterminator="\n")
        w.writerow(["Unit", "Start", "End", "Functions", "Evidence", "Confidence"])
        for k, u in enumerate(units):
            start = 0 if k == 0 else ev.addrs[u["lo"]]
            end = end_addr(ev, u["hi"] - 1)
            evid = f"start: {u['start'][0]}; end: {u['end'][0]}; inside: {u['inside']}"
            w.writerow([u["name"], f"{BASE + start:#x}", f"{BASE + end:#x}", u["hi"] - u["lo"], evid, u["conf"]])


def report(ev, units):
    total = len(ev.img.text)
    by = collections.Counter()
    for k, u in enumerate(units):
        start = 0 if k == 0 else ev.addrs[u["lo"]]
        by[u["conf"]] += end_addr(ev, u["hi"] - 1) - start
    print(f"{len(units)} units (unit confidence: the weaker end, lowered when the inside is unproven)")
    for c in ("high", "medium", "low"):
        print(f"  {c:6} {by[c]:>9,} bytes ({100 * by[c] / total:5.1f}% of .text), "
              f"{sum(1 for u in units if u['conf'] == c)} units")
    bounds = collections.Counter(u["start"][1] for u in units[1:])
    both = sum((end_addr(ev, u["hi"] - 1) - (0 if k == 0 else ev.addrs[u["lo"]]))
               for k, u in enumerate(units) if u["start"][1] == "high" and u["end"][1] == "high")
    print(f"boundaries: {bounds['high']} high, {bounds['medium']} medium, {bounds['low']} low; "
          f"{100 * both / total:.1f}% of .text lies between two high-confidence boundaries")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--out", default=os.path.join(ROOT, "data", "units.csv"))
    a = ap.parse_args()
    ev = Ev()
    sg = Segmenter(ev)
    units = build_units(sg)
    keep_names(ev, units, os.path.join(ROOT, "data", "units.csv"))
    write_csv(ev, units, a.out)
    report(ev, units)


if __name__ == "__main__":
    main()
