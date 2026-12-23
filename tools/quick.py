#!/usr/bin/env python3
"""Fast check of one function: rebuild only its unit and run the real ThinLTO back end for it.

  python tools/quick.py <name|0xaddress> [--src FILE] [--unit src/x.cpp] [--no-diff]

Steps (all output goes to build/quick/; the real build products are never written):
  1. compile the unit that defines the function (found in the last full build's objects, else
     through data/units.csv) to bitcode with exactly the command build.ninja uses (--src FILE
     compiles a variant file in place of the unit's source, under the unit's own name);
  2. rerun the ThinLTO thin link (`ld.lld --thinlto-index-only`) over every unit's bitcode from
     the last full build, with this unit's new bitcode in its place in the link order;
  3. run the code-generation back end (`clang -x ir -fthinlto-index=`) for this unit only;
  4. compare the function with tools/check.py's compare and print its diff, plus every other
     O function of the unit that the new object breaks.
For an unchanged tree the object is byte-identical to the full build's build/lto/game.elf<N>.lto.o.
A unit outside LTO (build/obj) is simply recompiled.

Limits:
  * Every other unit is taken from the last full build (build/bc). A change to a header or a
    signature that alters other units' code or summaries (what they inline from this unit, what
    they export to it) is only seen after a full build: quick.py warns when ninja would rebuild
    other units. What other units inline from this one is not checked here.
  * Do not run it while ninja builds in the same tree.
  * Always land through a full build and the gate (bash tools/gate.sh): quick.py is for iteration.
"""
import argparse
import csv
import hashlib
import os
import pickle
import re
import shutil
import subprocess
import sys
import threading
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import check  # noqa: E402
import lto  # noqa: E402
from paths import COMPILERS  # noqa: E402

ROOT = check.ROOT
QDIR = os.environ.get("QUICK_QDIR", "build/quick")  # one per concurrent run (tools/stmtmove.py)
LTO_OUT = "build/lto/game.elf"


def ninja_exe():
    for c in (os.path.join(ROOT, "compilers", "ninja", "ninja.exe"), os.path.join(COMPILERS, "ninja", "ninja.exe"),
              os.path.join(COMPILERS, "ninja", "ninja")):
        if os.path.exists(c):
            return c
    return shutil.which("ninja") or "ninja"


# ------------------------------------------------------------------ build.ninja

def read_ninja():
    """(variables, {output: (rule, inputs, {var: value})}) from build.ninja (only what configure.py writes)."""
    with open(os.path.join(ROOT, "build.ninja")) as f:
        text = re.sub(r"\$\n[ \t]*", "", f.read())
    glob_vars, builds, cur = {}, {}, None
    for line in text.split("\n"):
        if not line.strip() or line.startswith("#"):
            continue
        if line.startswith("build "):
            head, _, rest = line[6:].partition(": ")
            outs = head.split("|")[0].split()
            rule, *ins = rest.split()
            ins = ins[:ins.index("|")] if "|" in ins else ins
            ins = ins[:ins.index("||")] if "||" in ins else ins
            cur = {}
            for o in outs:
                builds[o] = (rule, ins, cur)
        elif line.startswith((" ", "\t")):
            if cur is not None:
                k, _, v = line.strip().partition(" = ")
                cur[k] = v
        else:
            cur = None
            if " = " in line and not line.startswith("rule "):
                k, _, v = line.partition(" = ")
                glob_vars[k.strip()] = v.strip()
    return glob_vars, builds


# ------------------------------------------------------------------ objects

def parse_cached(path):
    with open(path, "rb") as f:
        blob = f.read()
    cache = check._cache_dir()
    key = os.path.join(cache, f"{hashlib.sha1(blob).hexdigest()}.v{check.CACHE_VERSION}.pkl")
    if os.path.exists(key):
        try:
            with open(key, "rb") as cf:
                return pickle.load(cf)
        except Exception:
            pass
    parsed = check._parse_object(blob)
    try:
        os.makedirs(cache, exist_ok=True)
        tmp = f"{key}.{os.getpid()}_{threading.get_ident()}.tmp"
        with open(tmp, "wb") as cf:
            pickle.dump(parsed, cf, protocol=pickle.HIGHEST_PROTOCOL)
        os.replace(tmp, key)
    except OSError:
        pass
    return parsed


def to_funcs(parsed, rel):
    import array
    out = {}
    for name, size, words, relocs in parsed:
        fn = check.ObjFunc()
        fn.name, fn.obj, fn.size = name, rel, size
        fn.words = array.array("I")
        fn.words.frombytes(words)
        fn.relocs = relocs
        out.setdefault(name, []).append(fn)
    return out


def objects_defining(name):
    """Built objects (relative paths) whose symbol table holds `name`, found by a byte search.
    Results are kept per object (mtime, size) in build/quick_symidx/: only objects that changed since
    the last query for this name are read again (the full search reads every object, ~15 s under load)."""
    # The string table shares a symbol's name with the tail of its section's (.text.<name>).
    pat = re.compile(b"(\0|\\.text\\.)" + re.escape(name.encode()) + b"(\0|\\.llvm\\.)")
    idx_path = os.path.join(ROOT, "build", "quick_symidx", hashlib.sha1(name.encode()).hexdigest() + ".pkl")
    try:
        with open(idx_path, "rb") as f:
            seen = pickle.load(f)
    except Exception:
        seen = {}
    hits, now, dirty = [], {}, False
    for p in check.object_paths():
        rel = os.path.relpath(p, ROOT).replace("\\", "/")
        st = os.stat(p)
        sig = (st.st_mtime_ns, st.st_size)
        old = seen.get(rel)
        if old is not None and old[0] == sig:
            hit = old[1]
        else:
            with open(p, "rb") as f:
                hit = bool(pat.search(f.read()))
            dirty = True
        now[rel] = (sig, hit)
        if hit:
            hits.append(rel)
    if dirty or len(now) != len(seen):
        try:
            os.makedirs(os.path.dirname(idx_path), exist_ok=True)
            tmp = f"{idx_path}.{os.getpid()}_{threading.get_ident()}.tmp"
            with open(tmp, "wb") as f:
                pickle.dump(now, f, protocol=pickle.HIGHEST_PROTOCOL)
            os.replace(tmp, idx_path)
        except OSError:
            pass
    return hits


# ------------------------------------------------------------------ main

def run(cmd, cwd=ROOT, what=""):
    r = subprocess.run(cmd, cwd=cwd, capture_output=True, text=True)
    if os.environ.get("QUICK_LOG"):  # keep every step's stderr (remarks: tools/inlinewhy.py)
        with open(os.environ["QUICK_LOG"], "a", encoding="utf-8") as lf:
            lf.write(f"#### {what}\n" + r.stderr)
    err = "\n".join(l for l in (r.stdout + r.stderr).splitlines()
                    if l.strip() and "warning" not in l and "generated." not in l)
    if r.returncode:
        sys.exit(f"{what} failed:\n{err}")
    return err


# ------------------------------------------------------------------ fast compile

PCH_DIR = "build/quick_pch"
PCH_MARK = ("precompiled header", "PCH file", "AST file")


def pch_on():
    """QUICK_PCH=0 turns the precompiled-prefix compile off (default on)."""
    return os.environ.get("QUICK_PCH", "1") != "0"


def pch_prefix(data):
    """Number of leading lines of a source that are only preprocessor directives, comments and blank lines
    (the #include block), ending at #if depth 0. 0 when there is no #include among them."""
    lines = data.split(b"\n")
    depth, last, in_c, inc = 0, 0, False, False
    for i, raw in enumerate(lines):
        s = raw.strip()
        if in_c:
            if b"*/" in s:
                in_c = False
                if s.split(b"*/", 1)[1].strip():
                    break
            continue
        if not s or s.startswith(b"//"):
            continue
        if s.startswith(b"/*"):
            if b"*/" not in s[2:]:
                in_c = True
            elif s[2:].split(b"*/", 1)[1].strip():
                break
            continue
        if not s.startswith(b"#") or s.endswith(b"\\") or b"/*" in s:
            break
        d = s[1:].strip().split(None, 1)
        d = d[0] if d else b""
        if d in (b"if", b"ifdef", b"ifndef"):
            depth += 1
        elif d == b"endif":
            depth -= 1
        elif d == b"include":
            inc = True
        if depth == 0:
            last = i + 1
    return last if inc else 0


def _pch_build(cc, flags, prefix, key, cwd):
    d = os.path.join(ROOT, PCH_DIR)
    os.makedirs(d, exist_ok=True)
    hdr, pch = os.path.join(d, key + ".h"), os.path.join(d, key + ".pch")
    if not os.path.exists(hdr):
        tmp = f"{hdr}.{os.getpid()}_{threading.get_ident()}.tmp"   # threads of one process too (MAP2)
        with open(tmp, "wb") as f:
            f.write(prefix)
        try:
            os.replace(tmp, hdr)
        except OSError:
            os.remove(tmp)
    tmp = os.path.join(d, f"{key}.{os.getpid()}_{threading.get_ident()}.tmp.pch")
    dep = tmp + ".d"
    r = subprocess.run(cc + flags + ["-x", "c++-header", hdr, "-o", tmp, "-MD", "-MF", dep], cwd=cwd,
                       capture_output=True, text=True)
    if r.returncode or not os.path.exists(tmp):
        for f in (tmp, dep):
            if os.path.exists(f):
                os.remove(f)
        return None
    # Every header the prefix read, with its content hash: checked before each use (clang itself only
    # compares mtime and size, which an overlay header rewritten within a second can keep).
    with open(dep) as f:
        text = f.read().replace("\\\n", " ")
    os.remove(dep)
    deps = [p.replace("\\ ", " ") for p in re.split(r"(?<!\\)\s+", re.split(r":\s", text, maxsplit=1)[1].strip()) if p]
    hashes = {}
    for p in deps:
        p = p if os.path.isabs(p) else os.path.join(cwd, p)
        with open(p, "rb") as f:
            hashes[p] = hashlib.sha1(f.read()).hexdigest()
    with open(tmp + ".deps", "wb") as f:
        pickle.dump(hashes, f)
    try:
        os.replace(tmp + ".deps", pch + ".deps")
        os.replace(tmp, pch)
    except OSError:          # another process has it open (Windows): use ours under its own name
        return tmp
    # keep the newest 32 PCHs (~20-60 MB each)
    old = sorted((os.path.getmtime(os.path.join(d, f)), f) for f in os.listdir(d) if f.endswith(".pch"))
    for _, f in old[:-32]:
        for g in (f, f + ".deps"):
            try:
                os.remove(os.path.join(d, g))
            except OSError:
                pass
    return pch


def _pch_fresh(pch):
    """Every header the PCH was built from still has the same content."""
    try:
        with open(pch + ".deps", "rb") as f:
            hashes = pickle.load(f)
        for p, h in hashes.items():
            with open(p, "rb") as f:
                if hashlib.sha1(f.read()).hexdigest() != h:
                    return False
        return True
    except Exception:
        return False


def g0_on():
    """QUICK_G0=1 scores with -g0 (opt-in, NOT exact): compile ~1.4x and back end ~1.5x faster, but the
    build's -g is part of the match: debug intrinsics change scheduling/register allocation in some functions
    (wld::chr::Direction::calcSide: 2 of 30 valset control units differ in one function). Off while QUICK_LOG
    collects remarks (they need debug locations)."""
    return os.environ.get("QUICK_G0", "0") == "1" and not os.environ.get("QUICK_LOG")


def compile_bc(cc, flags, unit, data, out, mirror, pch=None):
    """Compile `data` (the unit's source text, bytes) as `unit` to `out` (absolute path) with cwd=`mirror`;
    `flags` must hold absolute include paths and -iquote <unit dir> (irsearch.Pipeline's flags).
    With the precompiled prefix (default; QUICK_PCH=0 off) the source's leading #include block is compiled
    once into build/quick_pch/<key>.pch (key: the block's text, compiler and flags) and the unit is compiled
    with -include-pch and those lines blanked, so line numbers stay. Checked exact: the
    bitcode differs only in debug metadata, every function's code in the unit's ThinLTO object is
    identical. A stale PCH (clang checks every header's mtime and size) is rebuilt; any PCH failure falls
    back to the plain compile. Returns (returncode, stderr text, used_pch)."""
    if pch is None:
        pch = pch_on()
    if g0_on():
        flags = flags + ["-g0"]
    dst = os.path.join(mirror, unit)
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    n = pch_prefix(data) if pch else 0
    if n:
        lines = data.split(b"\n")
        prefix = b"\n".join(lines[:n]) + b"\n"
        key = hashlib.sha1(b"\0".join(x.encode() for x in cc + flags) + b"\0" + prefix).hexdigest()[:20]
        body = b"\n" * n + b"\n".join(lines[n:])
        with open(dst, "wb") as f:
            f.write(body)
        path = os.path.join(ROOT, PCH_DIR, key + ".pch")
        for attempt in (0, 1):
            if attempt or not os.path.exists(path) or not _pch_fresh(path):
                path = _pch_build(cc, flags, prefix, key, mirror)
                if path is None:
                    break
            r = subprocess.run(cc + flags + ["-include-pch", path, "-c", unit, "-o", out], cwd=mirror,
                               capture_output=True, text=True)
            if not r.returncode:
                return 0, r.stderr, True
            if not any(m in r.stderr for m in PCH_MARK):
                return r.returncode, r.stdout + r.stderr, True   # the variant's own error
    with open(dst, "wb") as f:
        f.write(data)
    r = subprocess.run(cc + flags + ["-c", unit, "-o", out], cwd=mirror, capture_output=True, text=True)
    return r.returncode, r.stdout + r.stderr, False


def abs_flags(flags, unit):
    fixed, it = [], iter(flags)
    for fl in it:
        if fl in ("-I", "-isystem", "-iquote"):
            p = next(it)
            fixed += [fl, p if os.path.isabs(p) else os.path.join(ROOT, p)]
        elif fl.startswith("-I") and not os.path.isabs(fl[2:]):
            fixed.append("-I" + os.path.join(ROOT, fl[2:]))
        else:
            fixed.append(fl)
    return fixed + ["-iquote", os.path.join(ROOT, os.path.dirname(unit))]


# ------------------------------------------------------------------ link reuse

LR_DIR = "build/quick_lr"


def build_mllvm():
    """The -mllvm options build.ninja passes (configure.py DEFAULT_MLLVM + --mllvm), as back-end flags.
    The real ThinLTO back end gets them from the link; without them quick.py's code generation differed
    from the gate's (e.g. -aarch64-compress-jt-empty-asm: jump tables of functions with a FAKE)."""
    opts = []
    try:
        with open(os.path.join(ROOT, "build.ninja")) as f:
            toks = f.read().replace("$\n", " ").splitlines()
    except OSError:
        return []
    # The ThinLTO link command (the line with --lto-O2) carries exactly what the real back end gets;
    # per-unit compile options (e.g. -clang-argtemp-lifetime) are not back-end flags.
    for line in toks:
        if "--lto-O2" not in line:
            continue
        w = line.split()
        for i, x in enumerate(w[:-1]):
            if x == "-mllvm" and w[i + 1] not in opts:
                opts.append(w[i + 1])
    return [y for o in opts for y in ("-mllvm", o)]


def linkreuse_on():
    """QUICK_LINKREUSE=0 always runs the thin link (default: reuse an earlier index when it is safe)."""
    return os.environ.get("QUICK_LINKREUSE", "1") != "0"


def _other_strtabs(inputs, out):
    """Every other link input's bitcode string table, concatenated (cached per file by mtime and size)."""
    import bcsum
    path = os.path.join(ROOT, LR_DIR, "strtabs.pkl")
    try:
        with open(path, "rb") as f:
            cache = pickle.load(f)
    except Exception:
        cache = {}
    parts, dirty = [], False
    for p in inputs:
        if p == out or not p.endswith(".bc"):
            continue
        try:
            st = os.stat(os.path.join(ROOT, p))
        except OSError:
            continue
        sig = (st.st_mtime_ns, st.st_size)
        ent = cache.get(p)
        if ent is None or ent[0] != sig:
            with open(os.path.join(ROOT, p), "rb") as f:
                try:
                    blob = bcsum.strtab(f.read())
                except Exception:
                    blob = b""
            ent = cache[p] = (sig, blob)
            dirty = True
        parts.append(ent[1])
    if dirty:
        try:
            os.makedirs(os.path.dirname(path), exist_ok=True)
            tmp = f"{path}.{os.getpid()}_{threading.get_ident()}.tmp"
            with open(tmp, "wb") as f:
                pickle.dump(cache, f, protocol=pickle.HIGHEST_PROTOCOL)
            os.replace(tmp, path)
        except OSError:
            pass
    return b"\0".join(parts)


class LinkReuse:
    """Skip the thin link when the unit's new bitcode would get the same index as an earlier link.

    The distributed index of a unit depends only on the combined summary. bcsum.signature() reads the
    unit's per-module summary with value ids mapped to names; when it equals an earlier link's (same
    other inputs, exports map and module path) except for instruction counts, the index is reused if no
    function whose count changed can be an import candidate of another module: it is not reachable (calls
    and refs inside the unit) from a function another unit names (its strtab) or from a local that link
    promoted (name.llvm.N in its object). Instruction counts only steer importing; the back end does not
    read them. The module hash in a reused index is the earlier bitcode's, which changes only the
    .llvm.<hash> suffix of promoted names (check.py strips it). Checked against the full link.
    Entries: build/quick_lr/<module path hash>/ (6 newest per module path)."""

    def __init__(self, qout, inputs, out, extra=b""):
        h = hashlib.sha1(b"lr2\0" + extra + b"\0" + qout.encode())
        for p in inputs:
            if p == out:
                continue
            try:
                st = os.stat(os.path.join(ROOT, p))
                h.update(f"{p}\0{st.st_mtime_ns}\0{st.st_size}\n".encode())
            except OSError:
                h.update(f"{p}\0-\n".encode())
        self.state = h.hexdigest()
        self.inputs, self.out = inputs, out
        self.dir = os.path.join(ROOT, LR_DIR, hashlib.sha1(qout.encode()).hexdigest()[:16])
        self.sig = None
        self.why = ""

    def lookup(self, bc, index):
        """Copy a reusable index to `index` and return True, else False (self.why says why)."""
        import bcsum
        try:
            with open(os.path.join(ROOT, bc), "rb") as f:
                self.sig = bcsum.signature(f.read())
        except Exception as e:
            self.sig, self.why = None, f"summary unreadable ({e})"
            return False
        if self.sig is None:
            self.why = "no summary"
            return False
        sig0, inst, local = self.sig
        if not os.path.isdir(self.dir):
            self.why = "first link"
            return False
        ents = sorted((f for f in os.listdir(self.dir) if f.endswith(".pkl")), reverse=True)
        others = None
        self.why = "summary changed"
        for e in ents:
            try:
                with open(os.path.join(self.dir, e), "rb") as f:
                    ent = pickle.load(f)
            except Exception:
                continue
            if ent["state"] != self.state:
                self.why = "other inputs changed"
                continue
            if ent["sig0"] != sig0:
                continue
            changed = {n for n in set(inst) | set(ent["inst"]) if inst.get(n) != ent["inst"].get(n)}
            if changed:
                if others is None:
                    others = _other_strtabs(self.inputs, self.out)
                seeds = {n for n in ent["inst"] if (n in ent["promoted"]) or
                         (not ent["local"].get(n) and n.encode() in others)}
                reach, work = set(seeds), list(seeds)
                while work:
                    for m in ent["edges"].get(work.pop(), ()):
                        if m not in reach:
                            reach.add(m)
                            work.append(m)
                bad = changed & reach
                if bad:
                    self.why = f"instcount of an importable function changed ({sorted(bad)[0]})"
                    continue
            shutil.copyfile(os.path.join(self.dir, e[:-4] + ".idx"), os.path.join(ROOT, index))
            self.why = f"index reused ({len(changed)} instcount change(s))"
            return True
        return False

    def store(self, index, obj):
        if self.sig is None:
            return
        sig0, inst, local = self.sig
        with open(os.path.join(ROOT, obj), "rb") as f:
            blob = f.read()
        promoted = {n for n, l in local.items() if l and (n + ".llvm.").encode() in blob}
        edges = {}
        for r_ in sig0[1]:
            if r_[0] in (1, 2, 19):
                edges[r_[1]] = set(r_[6]) | {c if isinstance(c, str) else c[0] for c in r_[7]}
            elif r_[0] == 3:
                edges[r_[1]] = set(r_[4])
        ent = {"state": self.state, "sig0": sig0, "inst": inst, "local": local, "promoted": promoted,
               "edges": edges}
        try:
            os.makedirs(self.dir, exist_ok=True)
            k = f"{time.time_ns():020d}_{os.getpid()}_{threading.get_ident() % 100000}"
            shutil.copyfile(os.path.join(ROOT, index), os.path.join(self.dir, k + ".idx"))
            tmp = os.path.join(self.dir, k + ".tmp")
            with open(tmp, "wb") as f:
                pickle.dump(ent, f, protocol=pickle.HIGHEST_PROTOCOL)
            os.replace(tmp, os.path.join(self.dir, k + ".pkl"))
            old = sorted(f for f in os.listdir(self.dir) if f.endswith(".pkl"))
            for f in old[:-6]:
                for ext in (".pkl", ".idx"):
                    try:
                        os.remove(os.path.join(self.dir, f[:-4] + ext))
                    except OSError:
                        pass
        except OSError:
            pass


# ------------------------------------------------------------------ dedupe

DD_DIR = "build/quick_dd"
_dd_puts = [0]


def dedupe_on():
    """QUICK_DEDUPE=0 always runs the link and back end; =bytes keys on the exact bitcode bytes; default: the
    line-insensitive key (Dedupe.key)."""
    return os.environ.get("QUICK_DEDUPE", "1") != "0"


OPT = os.path.join(COMPILERS, "llvm-13-build", "bin", "opt.exe")
_LINECOL = re.compile(rb"\b(line|column|scopeLine): \d+")
_ANONLOC = re.compile(rb"(\((?:lambda|unnamed \w+|anonymous \w+) at [^()\"]*?):\d+:\d+\)")


def line_key(bc):
    """sha1 of the module's IR text (opt -S) with every debug line/column number zeroed and comments dropped, or
    None. Two variants that differ only in where their statements sit in the file (moved, split, blank lines)
    get the same key; any other difference (instructions, dbg.value calls, variables, types) changes it. The
    values of inline asm !srcloc nodes (source offsets for diagnostics) are dropped too."""
    if not os.path.exists(OPT):
        return None
    r = subprocess.run([OPT, "-S", "-disable-verify", bc, "-o", "-"], capture_output=True)
    if r.returncode or not r.stdout:
        return None
    text = b"\n".join(l for l in r.stdout.split(b"\n") if not l.startswith(b";"))
    # inline asm !srcloc nodes hold clang SourceLocation encodings (file offsets, for diagnostics only)
    src = set(re.findall(rb"!srcloc !(\d+)", text))
    if src:
        text = re.sub(rb"(?m)^!(\d+) = !\{[^}\n]*\}$", lambda m: b"!" + m.group(1) + b" = !{}" if m.group(1) in src
                      else m.group(0), text)
    text = _ANONLOC.sub(rb"\1)", text)   # debug names of lambdas / unnamed records: "(lambda at f.cpp:137:56)"
    return hashlib.sha1(_LINECOL.sub(rb"\1: 0", text)).digest()


class Dedupe:
    """Skip the thin link and the back end when the unit's new bitcode equals an earlier variant's.

    Key: the bitcode's line-insensitive IR (line_key; QUICK_DEDUPE=bytes: its exact bytes), the other link
    inputs (path, mtime, size), the link arguments and the back end command; the scratch directory (QDIR, slot) is
    masked, so slots, runs and tools share entries. With the same bytes the object is the same by construction
    (deterministic link and back end; also byte-identical across scratch dirs). The line-insensitive
    key also equates bitcode that differs only in debug line/column numbers: checked on the 30 valset control units
    (every function of the object the same with all lines shifted); -g itself must
    stay (QUICK_G0). In an irsearch run 68% of the compiled variants had the same IR as an earlier one.
    Entries: build/quick_dd/<key>.o (+ .txt for a caller's extra output, e.g. irsearch's printed IR), newest 400."""

    def __init__(self, qdir, inputs, out, extra=b""):
        def others():
            g = hashlib.sha1()
            for p in inputs:
                if p == out:
                    continue
                st = _mt(os.path.join(ROOT, p))
                g.update(f"{p}\0{st}\n".encode())
            return g.digest()
        h = hashlib.sha1(b"dd3\0" + extra.replace(qdir.encode(), b"<Q>"))
        h.update(_memo("ddin:" + out, (_build_sig(), len(inputs)), others))   # stats ~1100 inputs: once per build
        self.state = h.digest()
        self.dir = os.path.join(ROOT, DD_DIR)

    def key(self, bc, tag=""):
        path = os.path.join(ROOT, bc)
        lk = line_key(path) if os.environ.get("QUICK_DEDUPE", "1") != "bytes" else None
        if lk is None:
            with open(path, "rb") as f:
                lk = b"bytes\0" + f.read()
        return hashlib.sha1(self.state + tag.encode() + b"\0" + lk).hexdigest()

    def get(self, key, obj):
        """Copy the cached object to `obj`; returns the extra text ('' if none) or None on a miss."""
        p = os.path.join(self.dir, key)
        try:
            shutil.copyfile(p + ".o", os.path.join(ROOT, obj))
        except OSError:
            return None
        try:
            with open(p + ".txt", encoding="utf-8") as f:
                return f.read()
        except OSError:
            return ""

    def put(self, key, obj, text=None):
        p = os.path.join(self.dir, key)
        tmp = f"{p}.{os.getpid()}_{threading.get_ident()}.tmp"
        try:
            os.makedirs(self.dir, exist_ok=True)
            if text is not None:
                with open(tmp, "w", encoding="utf-8") as f:
                    f.write(text)
                os.replace(tmp, p + ".txt")
            shutil.copyfile(os.path.join(ROOT, obj), tmp)
            os.replace(tmp, p + ".o")      # the object last: get() keys on it
        except OSError:
            return
        _dd_puts[0] += 1
        if _dd_puts[0] % 50 == 1:
            try:
                old = sorted((e.stat().st_mtime, e.name) for e in os.scandir(self.dir) if e.name.endswith(".o"))
                for _, f in old[:-400]:
                    for ext in (".o", ".txt"):
                        try:
                            os.remove(os.path.join(self.dir, f[:-2] + ext))
                        except OSError:
                            pass
            except OSError:
                pass


# ------------------------------------------------------------------ in-process use
# A long-lived caller (mutate.py, answer2src.py) runs main() in its own process through run_inproc(): no
# interpreter start and imports (~1-2 s a variant), and the tables below are read once (memoised on the files'
# mtime and size) instead of per variant.

_MEMO = {}
_MEMO_LOCK = threading.Lock()


def _mt(p):
    try:
        st = os.stat(p)
        return st.st_mtime_ns, st.st_size
    except OSError:
        return None


def _memo(name, sig, make):
    with _MEMO_LOCK:
        ent = _MEMO.get(name)
    if ent is not None and ent[0] == sig:
        return ent[1]
    val = make()
    with _MEMO_LOCK:
        _MEMO[name] = (sig, val)
    return val


def _build_sig():
    """Changes whenever ninja builds anything in this tree (objects, bitcode)."""
    return _mt(os.path.join(ROOT, ".ninja_log")), _mt(check.OBJ_LIST)


def _linked_inputs():
    """The inputs of the last full link, in its order (game.elf<N>.lto.o is the N-th), from lld's resolution file.
    build.ninja's list differs from it once configure.py has run after a unit was added or removed. None: no file."""
    try:
        with open(os.path.join(ROOT, LTO_OUT + ".resolution.txt")) as f:
            return [ln.strip() for ln in f if not ln.startswith("-r=") and ln.strip()] or None
    except OSError:
        return None


def _stale_units():
    r = subprocess.run([ninja_exe(), "-n", "-d", "explain"], cwd=ROOT, capture_output=True, text=True)
    return sorted({m.group(1) for m in re.finditer(r"^\[\d+/\d+\] CC (\S+)", r.stdout, re.M)})


def _funcs_cached(rel):
    """to_funcs of a built object (read-only), memoised on its mtime and size."""
    return _memo("funcs:" + rel, _mt(os.path.join(ROOT, rel)), lambda: to_funcs(parse_cached(rel), rel))


class _ThreadOut:
    """sys.stdout stand-in: a thread with a buffer registered writes there, every other thread to the real stream."""

    def __init__(self, real):
        self.real, self.local = real, threading.local()

    def write(self, s):
        buf = getattr(self.local, "buf", None)
        return buf.append(s) if buf is not None else self.real.write(s)

    def flush(self):
        if getattr(self.local, "buf", None) is None:
            self.real.flush()

    def __getattr__(self, k):
        return getattr(self.real, k)


_OUT_LOCK = threading.Lock()


def run_inproc(args, qdir=None):
    """quick.py's output for `args` (its command line without the program), run in this process; thread-safe
    when every concurrent call has its own `qdir` (scratch dir, like QUICK_QDIR). Same text as the command,
    including the error line of a failed step. Environment knobs (QUICK_PRE, QUICK_FLAGS, ...) are read from
    os.environ as the command would."""
    with _OUT_LOCK:
        if not isinstance(sys.stdout, _ThreadOut):
            sys.stdout = _ThreadOut(sys.stdout)
    out = sys.stdout
    out.local.buf = buf = []
    try:
        main(list(args), qdir)
    except SystemExit as e:
        if e.code not in (None, 0) and not isinstance(e.code, int):
            buf.append(f"{e.code}\n")
    except Exception as e:   # a crash must not take the caller down: report it like the command would
        import traceback
        buf.append(traceback.format_exc() + f"quick.py crashed: {type(e).__name__}: {e}\n")
    finally:
        out.local.buf = None
    return "".join(buf)


class QdirLock:
    """One run at a time per scratch directory. Two runs in one directory overwrite each other's bitcode and object
    between the compile and Dedupe.put, which stored one variant's object under another variant's key; a later run
    then got it back as an exact result. A second run waits here (another QUICK_QDIR runs at the same time)."""

    def __init__(self, qd):
        self.path = os.path.join(ROOT, qd, ".lock")

    def __enter__(self):
        os.makedirs(os.path.dirname(self.path), exist_ok=True)
        self.f = open(self.path, "a")
        try:
            import fcntl
        except ImportError:      # not on Windows
            return self
        fcntl.flock(self.f, fcntl.LOCK_EX)
        return self

    def __exit__(self, *exc):
        self.f.close()


def main(argv=None, qdir=None):
    """The command line; argv/qdir for in-process use (run_inproc)."""
    a = parse_args(argv)
    os.chdir(ROOT)
    with QdirLock(qdir or QDIR):
        run_quick(a, qdir)


def parse_args(argv):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("function", help="mangled name or 0xaddress (a row of data/functions.csv)")
    ap.add_argument("--src", help="compile this file in place of the unit's source (a variant)")
    ap.add_argument("--unit", help="the unit's source path (src/...cpp), when it cannot be found")
    ap.add_argument("--no-diff", action="store_true", help="only print the result lines")
    return ap.parse_args(argv)


def run_quick(a, qdir):
    t0 = time.time()
    qd = qdir or QDIR

    header, rows = _memo("csv", _mt(check.CSV_PATH), check.read_csv)
    key = a.function
    cand = [r for r in rows if r[3] == key or r[0].lower() == key.lower()]
    if not cand:
        sys.exit(f"{key}: not in data/functions.csv")
    if len(cand) > 1 and not key.lower().startswith("0x"):
        print(f"note: {len(cand)} rows are named {key}; using {cand[0][0]} (pass the address to choose)")
    row = cand[0]
    name, addr, size = row[3], int(row[0], 16) - check.BASE, int(row[2])
    if not name:
        sys.exit(f"{key}: the row has no name")

    gv, builds = _memo("ninja", _mt(os.path.join(ROOT, "build.ninja")), read_ninja)
    src_of = {}       # unit source -> build output
    for out, (rule, ins, v) in builds.items():
        if rule == "cc" and ins:
            src_of[ins[0]] = out
    link = builds.get(LTO_OUT)
    inputs = link[1] if link else []
    linked = _memo("linked", _mt(os.path.join(ROOT, LTO_OUT + ".resolution.txt")), _linked_inputs) or inputs

    # ---- which unit
    old_obj, unit = None, None
    if a.unit:
        unit = a.unit.replace("\\", "/")
    elif a.src and a.src.replace("\\", "/") in src_of:
        unit = a.src.replace("\\", "/")
    hits = _memo("defs:" + name, _build_sig(), lambda: objects_defining(name))
    old_defs = {}
    for h in hits:
        for fn in _funcs_cached(h).get(name, []):
            old_defs.setdefault(h, fn)

    def obj_unit(obj):
        m = re.match(re.escape(LTO_OUT) + r"(\d+)\.lto\.o$", obj)
        if m:
            n = int(m.group(1)) - 1
            bc = linked[n] if n < len(linked) else None
            return next((s for s, o in src_of.items() if o == bc), None)
        return next((s for s, o in src_of.items() if o == obj), None)

    if unit is None and old_defs:
        best = min(old_defs, key=lambda h: abs(old_defs[h].size - size))
        unit = obj_unit(best)
        if len(old_defs) > 1:
            print(f"note: {name} is defined in {len(old_defs)} objects; using {unit} (closest size; --unit to choose)")
    if unit is None:
        a_ = int(row[0], 16)
        with open(os.path.join(ROOT, "data", "units.csv"), newline="") as f:
            for u in csv.DictReader(f):
                if int(u["Start"], 16) <= a_ < int(u["End"], 16) and f"src/{u['Unit']}.cpp" in src_of:
                    unit = f"src/{u['Unit']}.cpp"
    if unit is None or unit not in src_of:
        sys.exit(f"{name}: no built unit defines it; pass --unit src/....cpp")
    out = src_of[unit]
    for o, d in old_defs.items():
        if obj_unit(o) == unit:
            old_obj = d
    rule, ins, v = builds[out]
    is_lto = out in inputs

    # ---- other units out of date?
    stale_note = None
    stale = sorted(set(_memo("stale", (_build_sig(), int(time.time() // 60)), _stale_units)) - {unit})
    if stale:  # printed after the verdict, which stays the first line
        stale_note = (f"  warning: {len(stale)} other unit(s) changed since the last full build and are taken as built "
              f"(e.g. {', '.join(stale[:3])}); run a full build for exact results")

    # ---- 1. compile
    t = time.time()
    cc = gv["cc"].split()
    flags = gv["cflags"].split() + v.get("extra", "").split()
    # Experiments: $QUICK_PRE goes before the unit's flags (e.g. -isystem DIR to override a libc++
    # header), $QUICK_FLAGS after them (e.g. -std=gnu++14).
    flags = os.environ.get("QUICK_PRE", "").split() + flags + os.environ.get("QUICK_FLAGS", "").split()
    qout = f"{qd}/{out}"
    os.makedirs(os.path.dirname(qout), exist_ok=True)
    # The source is compiled under the unit's own path (relative to a mirror root), so its module keeps
    # the same source name; include paths are made absolute, and the unit's directory is searched first
    # for quoted includes. With the precompiled prefix (compile_bc) the #include block is parsed once.
    with open(a.src or os.path.join(ROOT, unit), "rb") as f:
        data = f.read()
    rc, err, used_pch = compile_bc(cc, abs_flags(flags, unit), unit, data, os.path.join(ROOT, qout),
                                   os.path.join(ROOT, qd, "mirror"))
    if os.environ.get("QUICK_LOG"):
        with open(os.environ["QUICK_LOG"], "a", encoding="utf-8") as lf:
            lf.write("#### compile\n" + err)
    if rc:
        err = "\n".join(l for l in err.splitlines() if l.strip() and "warning" not in l and "generated." not in l)
        sys.exit(f"compile failed:\n{err}")
    t_cc = time.time() - t

    # ---- 2+3. thin link and back end
    t = time.time()
    lr = None
    if is_lto:
        exports = f"{qd}/exports.map"
        _memo("exports:" + exports, (_mt(check.CSV_PATH), _mt(exports)), lambda: lto.exports(exports))
        stubs_s, stubs_o = f"{qd}/stubs.s", f"{qd}/stubs.o"
        _memo("stubs:" + stubs_s, (_mt(check.CSV_PATH), _mt(stubs_s)), lambda: lto.stubs(stubs_s))
        if not os.path.exists(stubs_o) or os.path.getmtime(stubs_o) < os.path.getmtime(stubs_s):
            run(cc + ["--target=aarch64-linux-gnu", "-c", stubs_s, "-o", stubs_o], what="stubs")
        idx = inputs.index(out)
        link_in = [qout if p == out else stubs_o if p == "build/lto/stubs.o" else p for p in inputs]
        with open(f"{qd}/link.rsp", "w", newline="\n") as f:
            f.write("\n".join(link_in) + "\n")
        index = qout + ".thinlto.bc"
        if os.path.exists(index):
            os.remove(index)
        ld = (cc[:-1] + ["ld.lld"]) if cc[-1] == "clang" else [os.path.join(os.path.dirname(cc[0]), "ld.lld")]
        ld_args = ["-m", "aarch64linux", "-pie", "--export-dynamic", "--unresolved-symbols=ignore-all", "--lto-O2",
                   "--thinlto-index-only", f"--thinlto-prefix-replace=build/bc/;{qd}/idx/",
                   "--version-script", exports, "-o", f"{qd}/index.elf", f"@{qd}/link.rsp"]
        # The module must be named by the same relative path as in the index: under another name
        # the back end finds no summary for it and silently drops every external definition.
        obj = qout + ".lto.o"
        be = cc + ["--target=aarch64-linux-musl", "-mcpu=cortex-a57", "-fPIC", "-O2", "-ffunction-sections",
                   "-fdata-sections", "-x", "ir", qout, f"-fthinlto-index={index}", "-c", "-o", obj] \
            + build_mllvm() + os.environ.get("QUICK_BEFLAGS", "").split()
        with open(exports, "rb") as f:
            extra = f.read()
        with open(stubs_o, "rb") as f:
            extra += f.read()
        dd = dkey = None
        deduped = False
        if dedupe_on() and not os.environ.get("QUICK_LOG"):
            dd = Dedupe(qd, inputs, out, extra + "\0".join(ld + ld_args + be + link_in).encode())
            dkey = dd.key(qout)
            deduped = dd.get(dkey, obj) is not None
        reused = False
        if not deduped:
            if linkreuse_on():
                lr = LinkReuse(qout, inputs, out, extra + "\0".join(ld + ld_args).encode())
                reused = lr.lookup(qout, index)
            if not reused:
                run(ld + ld_args, what="thin link")
            if not os.path.exists(index):
                sys.exit(f"thin link wrote no index for {qout}")
        t_link = time.time() - t
        t = time.time()
        if not deduped:
            run(be, what="back end")
            if lr is not None and not reused:
                lr.store(index, obj)
            if dd is not None:
                dd.put(dkey, obj)
        old_path = f"{LTO_OUT}{linked.index(out) + 1}.lto.o" if out in linked else ""
    else:
        t_link, reused, deduped = 0, False, False
        t = time.time()
        obj = qout
        old_path = out
    t_be = time.time() - t

    # ---- 4. compare
    new = to_funcs(parse_cached(obj), obj)
    old = _funcs_cached(old_path) if os.path.exists(old_path) else {}
    if not new or (old and len(new) < len(old) // 2):
        sys.exit(f"the new object defines {len(new)} functions against {len(old)} in the last build: "
                 "the back end probably did not find the module's summary")
    orig = _memo("orig", _mt(check.MAIN_ELF), check.Original)
    name_to_addr = {}
    for r_ in rows:
        if r_[3]:
            name_to_addr.setdefault(r_[3], set()).add(int(r_[0], 16) - check.BASE)

    def status(fn, a_, s_):
        if fn.size != s_:
            return "mismatch", [f"size {fn.size} vs original {s_}"]
        return check.compare(orig, a_, fn, name_to_addr)

    if name not in new:
        sys.exit(f"{name}: not emitted by {unit} (inlined everywhere, internalised, or renamed)")
    fn = new[name][0]
    st, notes = status(fn, addr, size)
    print(f"{name}  {row[0]}  quality={row[1]}  size ours={fn.size} original={size}  -> {st}")
    if stale_note:
        print(stale_note)
    for n_ in notes:
        print("  " + n_)
    if old_obj is not None:
        ost = status(old_obj, addr, size)[0]
        same = old_obj.size == fn.size and old_obj.words == fn.words
        print(f"  last full build: size {old_obj.size} -> {ost}{' (same code)' if same else ''}")
        if stale_note and row[1] == "O" and st == "mismatch" and ost != "mismatch":
            # Units built with two versions of a shared header do not share its types at the link, and code of
            # functions that never use them can change (seqEnd after player.h, hammer.h and ac.h changed).
            print("  maybe a false alarm: it passed in the last full build and other units are older than your headers; "
                  "only a full build tells. Do not report it as broken on main from this")

    # Other O rows of this unit that the new object breaks: compared with the original itself, since the last full
    # build may already hold the broken version (ninja before quick.py). A file-local name can sit on the rows of
    # several units: it is broken only if no row passes.
    broken, by_name = [], {}
    for r_ in rows:
        if r_[1] in "OmM" and r_[3] != name:
            by_name.setdefault(r_[3], []).append(r_)
    for n_, rs in by_name.items():
        os_ = [r_ for r_ in rs if r_[1] == "O"]
        if n_ in new:
            f_new, f_old = new[n_][0], old[n_][0] if n_ in old else None
            bad = lambda f, r_: status(f, int(r_[0], 16) - check.BASE, int(r_[2]))[0] == "mismatch"
            if os_ and all(bad(f_new, r_) for r_ in os_):
                broken += [f"{r_[0]} {n_}" for r_ in os_]
            elif f_old and f_old.words != f_new.words:
                broken += [f"{r_[0]} {n_}" for r_ in rs if r_[1] != "O" and not bad(f_old, r_) and bad(f_new, r_)]
        elif os_ and n_ in old:
            broken += [f"{r_[0]} {n_} (no longer emitted: renamed, e.g. a lambda's $_N, or inlined everywhere)" for r_ in os_]
    if broken:
        # A name that several units emit (inline functions): fine when another unit's copy of the last build passes.
        others = check.load_objects()
        others = others[0] if isinstance(others, tuple) else others
        def elsewhere(b):
            a_, n_ = b.split()[:2]
            r_ = next(r_ for r_ in rows if r_[0] == a_)
            mine = old[n_][0].words if n_ in old else None
            return any(f.words != mine and status(f, int(a_, 16) - check.BASE, int(r_[2]))[0] != "mismatch"
                       for f in others.get(n_, []))
        broken = [b for b in broken if not elsewhere(b)]
    for b in broken:
        print(f"  BREAKS {b}")
    # Other U rows of this unit that the new object makes pass.
    for r_ in rows:
        if r_[1] == "U" and r_[3] in new and r_[3] in old and r_[3] != name:
            f_new, f_old = new[r_[3]][0], old[r_[3]][0]
            if f_new.size == f_old.size and f_new.words == f_old.words:
                continue
            a_ = int(r_[0], 16) - check.BASE
            if status(f_new, a_, int(r_[2]))[0] != "mismatch":
                print(f"  FIXES {r_[0]} {r_[3]}")
    if old:
        changed = sorted(n_ for n_ in set(new) | set(old)
                         if [(f.size, f.words) for f in new.get(n_, [])] != [(f.size, f.words) for f in old.get(n_, [])])
        if not changed:
            print("  the unit's object has the same code as the last full build's")
        else:
            print(f"  {len(changed)} function(s) of the unit differ from the last full build"
                  + (f": {', '.join(changed[:4])}{' ...' if len(changed) > 4 else ''}" if len(changed) <= 8 else ""))
    if not a.no_diff:
        check.show_diff(orig, addr, fn)
    print(f"quick: {time.time() - t0:.1f} s (compile {t_cc:.1f}{' pch' if used_pch else ''}, thin link {t_link:.1f}{' reused' if is_lto and reused else ''}, back end {t_be:.1f}{' deduped' if deduped else ''}); "
          f"unit {unit}; object {obj}" + ("; link: deduped (same bitcode as an earlier variant)" if deduped else
                 f"; link: {lr.why}" if is_lto and lr is not None else ""))


if __name__ == "__main__":
    main()
