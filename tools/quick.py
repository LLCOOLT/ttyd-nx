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
        tmp = f"{key}.{os.getpid()}.tmp"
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
    """Built objects (relative paths) whose symbol table holds `name`, found by a byte search."""
    # The string table shares a symbol's name with the tail of its section's (.text.<name>).
    pat = re.compile(b"(\0|\\.text\\.)" + re.escape(name.encode()) + b"(\0|\\.llvm\\.)")
    hits = []
    for p in check.object_paths():
        with open(p, "rb") as f:
            if pat.search(f.read()):
                hits.append(os.path.relpath(p, ROOT).replace("\\", "/"))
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


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("function", help="mangled name or 0xaddress (a row of data/functions.csv)")
    ap.add_argument("--src", help="compile this file in place of the unit's source (a variant)")
    ap.add_argument("--unit", help="the unit's source path (src/...cpp), when it cannot be found")
    ap.add_argument("--no-diff", action="store_true", help="only print the result lines")
    a = ap.parse_args()
    t0 = time.time()
    os.chdir(ROOT)

    header, rows = check.read_csv()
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

    gv, builds = read_ninja()
    src_of = {}       # unit source -> build output
    for out, (rule, ins, v) in builds.items():
        if rule == "cc" and ins:
            src_of[ins[0]] = out
    link = builds.get(LTO_OUT)
    inputs = link[1] if link else []

    # ---- which unit
    old_obj, unit = None, None
    if a.unit:
        unit = a.unit.replace("\\", "/")
    elif a.src and a.src.replace("\\", "/") in src_of:
        unit = a.src.replace("\\", "/")
    hits = objects_defining(name)
    old_defs = {}
    for h in hits:
        for fn in to_funcs(parse_cached(h), h).get(name, []):
            old_defs.setdefault(h, fn)

    def obj_unit(obj):
        m = re.match(re.escape(LTO_OUT) + r"(\d+)\.lto\.o$", obj)
        if m:
            bc = inputs[int(m.group(1)) - 1]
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
    r = subprocess.run([ninja_exe(), "-n", "-d", "explain"], cwd=ROOT, capture_output=True, text=True)
    stale = sorted({m.group(1) for m in re.finditer(r"^\[\d+/\d+\] CC (\S+)", r.stdout, re.M)} - {unit})
    if stale:
        print(f"warning: {len(stale)} other unit(s) changed since the last full build and are taken as built "
              f"(e.g. {', '.join(stale[:3])}); run a full build for exact results")

    # ---- 1. compile
    t = time.time()
    cc = gv["cc"].split()
    flags = gv["cflags"].split() + v.get("extra", "").split()
    # Experiments: $QUICK_PRE goes before the unit's flags (e.g. -isystem DIR to override a libc++
    # header), $QUICK_FLAGS after them (e.g. -std=gnu++14).
    flags = os.environ.get("QUICK_PRE", "").split() + flags + os.environ.get("QUICK_FLAGS", "").split()
    qout = f"{QDIR}/{out}"
    os.makedirs(os.path.dirname(qout), exist_ok=True)
    if a.src and a.src.replace("\\", "/") != unit:
        # The variant is compiled under the unit's own path (relative to a mirror root), so its
        # module keeps the same source name; include paths are made absolute, and the unit's
        # directory is searched first for quoted includes.
        mirror = os.path.join(ROOT, QDIR, "mirror")
        dst = os.path.join(mirror, unit)
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        shutil.copyfile(a.src, dst)
        fixed, it = [], iter(flags)
        for fl in it:
            if fl in ("-I", "-isystem", "-iquote"):
                p = next(it)
                fixed += [fl, p if os.path.isabs(p) else os.path.join(ROOT, p)]
            elif fl.startswith("-I") and not os.path.isabs(fl[2:]):
                fixed.append("-I" + os.path.join(ROOT, fl[2:]))
            else:
                fixed.append(fl)
        cmd = cc + fixed + ["-iquote", os.path.join(ROOT, os.path.dirname(unit)), "-c", unit,
                            "-o", os.path.join(ROOT, qout)]
        run(cmd, cwd=mirror, what="compile")
    else:
        run(cc + flags + ["-c", unit, "-o", qout], what="compile")
    t_cc = time.time() - t

    # ---- 2+3. thin link and back end
    t = time.time()
    if is_lto:
        exports = f"{QDIR}/exports.map"
        lto.exports(exports)
        stubs_s, stubs_o = f"{QDIR}/stubs.s", f"{QDIR}/stubs.o"
        lto.stubs(stubs_s)
        if not os.path.exists(stubs_o) or os.path.getmtime(stubs_o) < os.path.getmtime(stubs_s):
            run(cc + ["--target=aarch64-linux-gnu", "-c", stubs_s, "-o", stubs_o], what="stubs")
        idx = inputs.index(out)
        link_in = [qout if p == out else stubs_o if p == "build/lto/stubs.o" else p for p in inputs]
        with open(f"{QDIR}/link.rsp", "w", newline="\n") as f:
            f.write("\n".join(link_in) + "\n")
        index = qout + ".thinlto.bc"
        if os.path.exists(index):
            os.remove(index)
        ld = (cc[:-1] + ["ld.lld"]) if cc[-1] == "clang" else [os.path.join(os.path.dirname(cc[0]), "ld.lld")]
        run(ld + ["-m", "aarch64linux", "-pie", "--export-dynamic", "--unresolved-symbols=ignore-all", "--lto-O2",
                  "--thinlto-index-only", f"--thinlto-prefix-replace=build/bc/;{QDIR}/idx/",
                  "--version-script", exports, "-o", f"{QDIR}/index.elf", f"@{QDIR}/link.rsp"], what="thin link")
        if not os.path.exists(index):
            sys.exit(f"thin link wrote no index for {qout}")
        t_link = time.time() - t
        t = time.time()
        # The module must be named by the same relative path as in the index: under another name
        # the back end finds no summary for it and silently drops every external definition.
        obj = qout + ".lto.o"
        run(cc + ["--target=aarch64-linux-musl", "-mcpu=cortex-a57", "-fPIC", "-O2", "-ffunction-sections",
                  "-fdata-sections", "-x", "ir", qout, f"-fthinlto-index={index}", "-c", "-o", obj]
            + os.environ.get("QUICK_BEFLAGS", "").split(), what="back end")
        old_path = f"{LTO_OUT}{idx + 1}.lto.o"
    else:
        t_link = 0
        t = time.time()
        obj = qout
        old_path = out
    t_be = time.time() - t

    # ---- 4. compare
    new = to_funcs(parse_cached(obj), obj)
    old = to_funcs(parse_cached(old_path), old_path) if os.path.exists(old_path) else {}
    if not new or (old and len(new) < len(old) // 2):
        sys.exit(f"the new object defines {len(new)} functions against {len(old)} in the last build: "
                 "the back end probably did not find the module's summary")
    orig = check.Original()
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
    for n_ in notes:
        print("  " + n_)
    if old_obj is not None:
        ost = status(old_obj, addr, size)[0]
        same = old_obj.size == fn.size and old_obj.words == fn.words
        print(f"  last full build: size {old_obj.size} -> {ost}{' (same code)' if same else ''}")

    # Other O rows of this unit that the new object breaks.
    broken = []
    for r_ in rows:
        if r_[1] in "OmM" and r_[3] in new and r_[3] in old and r_[3] != name:
            f_new, f_old = new[r_[3]][0], old[r_[3]][0]
            if f_new.size == f_old.size and f_new.words == f_old.words:
                continue
            a_ = int(r_[0], 16) - check.BASE
            if status(f_old, a_, int(r_[2]))[0] != "mismatch" and status(f_new, a_, int(r_[2]))[0] == "mismatch":
                broken.append(f"{r_[0]} {r_[3]}")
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
    print(f"quick: {time.time() - t0:.1f} s (compile {t_cc:.1f}, thin link {t_link:.1f}, back end {t_be:.1f}); "
          f"unit {unit}; object {obj}")


if __name__ == "__main__":
    main()
