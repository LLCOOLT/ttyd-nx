"""Ghidra decompiler drafts for functions in main, with the names from data/functions.csv.

    python tools/draft.py --setup              create and analyse the Ghidra project (once)
    python tools/draft.py <name|address> ...   print the decompiled C of the function(s)
    python tools/draft.py --all [<out_dir>]    write <out_dir>/<address>.c for every function
    python tools/draft.py --rename             re-apply every name from functions.csv
    python tools/draft.py --typed ...          the same with our types: classes, fields, enums,
                                               vtables from include/ (build/ghidra-typed/,
                                               build/drafts-typed/); --typed --setup copies
                                               build/ghidra/ and applies them (docs/TOOLCHAIN.md)

The project lives in build/ghidra/ of the main checkout and is shared by all git worktrees.
Names are re-applied automatically when functions.csv changes; only changed functions
are touched, so this takes seconds, not a re-analysis.

A lookup is answered from the --all export when that export was made with the current
names (instant); otherwise Ghidra is started (about 15 s). --fresh always starts Ghidra.
Requires Ghidra and a matching JDK under compilers/ (see docs/TOOLCHAIN.md).
"""
import argparse
import csv
import glob
import hashlib
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from paths import COMPILERS, DRAFTS, GHIDRA_WORK, MAIN_ELF, ROOT, table  # noqa: E402

BASE = 0x7100000000
CSV = os.path.join(ROOT, "data", "functions.csv")
CLASSES = os.path.join(ROOT, "data", "classes.csv")
SCRIPTS = os.path.join(ROOT, "tools", "ghidra")
PROJECT_DIR = os.path.join(GHIDRA_WORK, "project")
PROJECT = "ttyd"
PROGRAM = "main.elf"
INPUT_ELF = os.path.join(GHIDRA_WORK, PROGRAM)
NAMES_STAMP = os.path.join(GHIDRA_WORK, "names.stamp")
LOCK = os.path.join(GHIDRA_WORK, "lock")
STAMP_FILE = "names.stamp"
TYPED = False


def use_typed():
    """Switch to the typed copy of the project (build/ghidra-typed/, build/drafts-typed/)."""
    global GHIDRA_WORK, PROJECT_DIR, INPUT_ELF, NAMES_STAMP, LOCK, DRAFTS, TYPED
    GHIDRA_WORK = GHIDRA_WORK + "-typed"
    DRAFTS = DRAFTS + "-typed"
    PROJECT_DIR = os.path.join(GHIDRA_WORK, "project")
    INPUT_ELF = os.path.join(GHIDRA_WORK, PROGRAM)
    NAMES_STAMP = os.path.join(GHIDRA_WORK, "names.stamp")
    LOCK = os.path.join(GHIDRA_WORK, "lock")
    TYPED = True


def types_json():
    return os.path.join(GHIDRA_WORK, "types.json")


def types_stamp():
    """Hash of everything the types come from: the headers and the two tools."""
    h = hashlib.sha256()
    files = sorted(glob.glob(os.path.join(ROOT, "include", "**", "*.h"), recursive=True))
    files += sorted(glob.glob(os.path.join(ROOT, "lib", "angelscript", "source", "as_*.h")))
    files += [os.path.join(ROOT, "tools", "typelayouts.py"), os.path.join(SCRIPTS, "TtydTypes.java")]
    named = [(os.path.relpath(path, ROOT).replace("\\", "/"), path) for path in files]
    named.append(("vtables.csv", table("vtables.csv")))   # may lie in the main checkout, on another drive
    for name, path in named:
        h.update(name.encode() + b"\0")
        with open(path, "rb") as f:
            h.update(hashlib.sha256(f.read()).digest())
    return h.hexdigest()


def types_script():
    """Re-extract the layouts; the TtydTypes post-script that applies them."""
    subprocess.run([sys.executable, "-I", os.path.join(ROOT, "tools", "typelayouts.py"),
                    "-o", types_json()], check=True, stdout=sys.stderr)
    return ["TtydTypes.java", types_json(), CLASSES, table("vtables.csv")]


def ghidra_install():
    """(ghidra_dir, java_home): the newest Ghidra under compilers/ghidra/ that the JDK can run."""
    jdks = []
    env_java = os.environ.get("JAVA_HOME")
    for home in ([env_java] if env_java else []) + sorted(glob.glob(os.path.join(COMPILERS, "jdk*", "*"))):
        release = os.path.join(home, "release")
        if os.path.isfile(release):
            m = re.search(r'JAVA_VERSION="(\d+)', open(release).read())
            if m:
                jdks.append((int(m.group(1)), home))
    best = None
    for gdir in glob.glob(os.path.join(COMPILERS, "ghidra", "ghidra_*_PUBLIC")):
        props = os.path.join(gdir, "Ghidra", "application.properties")
        if not os.path.isfile(props):
            continue
        text = open(props).read()
        need = int(re.search(r"application\.java\.min=(\d+)", text).group(1))
        ver = tuple(int(x) for x in re.search(r"application\.version=([\d.]+)", text).group(1).split("."))
        for jver, home in jdks:
            if jver >= need and (best is None or ver > best[0]):
                best = (ver, gdir, home)
    if best is None:
        sys.exit("draft: no Ghidra with a suitable JDK under %s (see docs/TOOLCHAIN.md)" % COMPILERS)
    return best[1], best[2]


def headless(args, maxmem="4G", log=None):
    gdir, java = ghidra_install()
    exe = os.path.join(gdir, "support", "analyzeHeadless.bat" if os.name == "nt" else "analyzeHeadless")
    env = dict(os.environ, JAVA_HOME=java, GHIDRA_HEADLESS_MAXMEM=maxmem)
    cmd = [exe, PROJECT_DIR, PROJECT] + args + ["-scriptPath", SCRIPTS]
    out = subprocess.run(cmd, env=env, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                         stderr=subprocess.STDOUT, text=True, errors="replace")
    if log:
        with open(log, "w", encoding="utf-8") as f:
            f.write(out.stdout)
    script_lines = [l for l in out.stdout.splitlines() if ".java> " in l or "ERROR" in l]
    ok = out.returncode == 0 and not any("ERROR" in l and "REPORT" in l for l in script_lines)
    return ok, out.stdout, script_lines


class Lock:
    """Serialise Ghidra runs: the project can only be opened by one process at a time."""

    def __init__(self, path=None):
        self.path = path

    def __enter__(self):
        path = self.path or LOCK
        os.makedirs(os.path.dirname(path), exist_ok=True)
        self.f = open(path, "a+")
        if os.name == "nt":
            import msvcrt
            while True:
                try:
                    msvcrt.locking(self.f.fileno(), msvcrt.LK_LOCK, 1)
                    break
                except OSError:
                    time.sleep(1)
        else:
            import fcntl
            fcntl.flock(self.f, fcntl.LOCK_EX)
        return self

    def __exit__(self, *exc):
        if os.name == "nt":
            import msvcrt
            self.f.seek(0)
            msvcrt.locking(self.f.fileno(), msvcrt.LK_UNLCK, 1)
        self.f.close()


def read_csv():
    with open(CSV, newline="") as f:
        return [(int(r["Address"], 16), int(r["Size"]), r["Name"]) for r in csv.DictReader(f)]


def names_stamp():
    h = hashlib.sha256()
    for addr, size, name in read_csv():
        h.update(b"%x %d %s\n" % (addr, size, name.encode()))
    with open(CLASSES, "rb") as f:
        h.update(f.read())
    return h.hexdigest()


def read_file(path):
    try:
        with open(path) as f:
            return f.read().strip()
    except OSError:
        return None


def project_exists():
    return os.path.isfile(os.path.join(PROJECT_DIR, PROJECT + ".gpr"))


def setup_typed(force):
    """Copy the plain project (under its lock), then apply the types."""
    if project_exists() and not force:
        sys.exit("draft: project already exists in %s (use --setup --force to rebuild it)" % PROJECT_DIR)
    plain = GHIDRA_WORK[:-len("-typed")]
    if not os.path.isfile(os.path.join(plain, "project", PROJECT + ".gpr")):
        sys.exit("draft: no plain project to copy; run python tools/draft.py --setup first")
    if os.path.isdir(PROJECT_DIR):
        shutil.rmtree(PROJECT_DIR)
    t = time.time()
    with Lock(os.path.join(plain, "lock")):
        shutil.copytree(os.path.join(plain, "project"), PROJECT_DIR,
                        ignore=shutil.ignore_patterns("*.lock", "*.lock~"))
        for name in ("names.stamp", PROGRAM):
            shutil.copy2(os.path.join(plain, name), os.path.join(GHIDRA_WORK, name))
    for stale in (os.path.join(GHIDRA_WORK, "types.stamp"),):
        if os.path.exists(stale):
            os.remove(stale)
    print("draft: copied the project in %.0f s; applying types ..." % (time.time() - t), flush=True)
    run_ghidra([], maxmem="8G")
    # The demangled signatures again, now that the parameter types exist (enums, records).
    run_ghidra([], maxmem="8G", force_names=True)
    print("draft: typed project ready in %.0f s" % (time.time() - t))


def setup(force):
    if project_exists() and not force:
        sys.exit("draft: project already exists in %s (use --setup --force to rebuild it)" % PROJECT_DIR)
    if force and os.path.isdir(PROJECT_DIR):
        shutil.rmtree(PROJECT_DIR)
    os.makedirs(PROJECT_DIR, exist_ok=True)
    # main.elf's section headers overlap (.dynsym and friends lie inside .rodata), which makes
    # Ghidra load .rodata and .data as overlays. Without section headers it maps the segments.
    data = bytearray(open(MAIN_ELF, "rb").read())
    struct.pack_into("<Q", data, 0x28, 0)          # e_shoff
    struct.pack_into("<HHH", data, 0x3A, 0, 0, 0)  # e_shentsize, e_shnum, e_shstrndx
    with open(INPUT_ELF, "wb") as f:
        f.write(data)
    stamp = names_stamp()
    print("draft: importing and analysing (takes a while) ...", flush=True)
    t = time.time()
    log = os.path.join(GHIDRA_WORK, "setup.log")
    ok, _, lines = headless(["-import", INPUT_ELF, "-loader", "ElfLoader",
                             "-loader-imagebase", "%x" % BASE,
                             "-preScript", "TtydSetup.java", CSV,
                             "-preScript", "TtydNames.java", CSV, CLASSES,
                             "-preScript", "TtydThunks.java",
                             # Decompiler Parameter ID replaces the demangled parameter types
                             # during analysis; apply them again on top.
                             "-postScript", "TtydNames.java", CSV, CLASSES, "force"],
                            maxmem="8G", log=log)
    for l in lines:
        print(l.split("> ", 1)[-1])
    if not ok:
        sys.exit("draft: setup failed, see %s" % log)
    with open(NAMES_STAMP, "w") as f:
        f.write(stamp)
    print("draft: done in %.0f s (log: %s)" % (time.time() - t, log))


def run_ghidra(scripts, maxmem="4G", force_names=False, force_types=False):
    """Run post-scripts on the project, re-applying names first when functions.csv changed."""
    if not project_exists():
        sys.exit("draft: no Ghidra project yet; run python tools/draft.py --setup")
    stamp = names_stamp()
    rename = force_names or read_file(NAMES_STAMP) != stamp
    args = ["-process", PROGRAM, "-noanalysis"]
    if rename:
        args += ["-postScript", "TtydNames.java", CSV, CLASSES] + (["force"] if force_names else [])
    tstamp_file = os.path.join(GHIDRA_WORK, "types.stamp")
    tstamp = types_stamp() if TYPED else None
    # Renamed functions get fresh demangler types, which TtydTypes replaces again.
    retype = TYPED and (rename or force_types or read_file(tstamp_file) != tstamp)
    if retype:
        print("draft: applying types ...", file=sys.stderr, flush=True)
        args += ["-postScript"] + types_script()
        maxmem = "8G"
    if not rename and not retype:
        args += ["-readOnly"]
    for s in scripts:
        args += ["-postScript"] + s
    ok, out, lines = headless(args, maxmem=maxmem)
    for l in lines:
        if "TtydNames" in l or "TtydTypes" in l or "ERROR" in l:
            print("draft: " + l.split("> ", 1)[-1], file=sys.stderr)
    if not ok:
        sys.stderr.write(out[-4000:])
        sys.exit("draft: Ghidra failed")
    if rename:
        with open(NAMES_STAMP, "w") as f:
            f.write(stamp)
    if retype:
        with open(tstamp_file, "w") as f:
            f.write(tstamp)
    return lines


def resolve(target, rows):
    """Function start addresses for an address or a name (mangled, substring or a::b)."""
    t = target.strip()
    if re.fullmatch(r"0x[0-9a-fA-F]+|(?=.*\d)[0-9a-fA-F]{6,}", t):
        a = int(t, 16)
        if a < BASE:
            a += BASE
        for addr, size, _ in rows:
            if addr <= a < addr + size:
                return [addr]
        sys.exit("draft: %s is not inside any function" % target)
    exact = [addr for addr, _, name in rows if name == t]
    if exact:
        return exact
    if "::" in t:
        parts = t.split("::")
        key = "".join("%d%s" % (len(p), p) for p in parts)
        hits = [(addr, name) for addr, _, name in rows if key in name]
    else:
        hits = [(addr, name) for addr, _, name in rows if t in name]
    if not hits:
        sys.exit("draft: no function matches %r" % target)
    if len(hits) > 8:
        print("draft: %d functions match %r, be more specific:" % (len(hits), target), file=sys.stderr)
        for addr, name in hits[:30]:
            print("  0x%x  %s" % (addr, name), file=sys.stderr)
        sys.exit(1)
    return [addr for addr, _ in hits]


def export_stamp():
    """What an --all export was made with: the names, and with --typed the types."""
    s = read_file(NAMES_STAMP) or ""
    if TYPED:
        s += " " + (read_file(os.path.join(GHIDRA_WORK, "types.stamp")) or "")
    return s


def current_stamp():
    s = names_stamp()
    if TYPED:
        s += " " + types_stamp()
    return s


def export_all(out_dir):
    os.makedirs(out_dir, exist_ok=True)
    for old in glob.glob(os.path.join(out_dir, "0x*.c")):
        os.remove(old)
    t = time.time()
    with Lock():
        lines = run_ghidra([["TtydDecompile.java", "all", out_dir]], maxmem="8G")
        for l in lines:
            if "TtydDecompile" in l:
                print(l.split("> ", 1)[-1].replace(" (GhidraScript)", "").strip())
        with open(os.path.join(out_dir, STAMP_FILE), "w") as f:
            f.write(export_stamp())
    print("draft: wrote %s in %.0f s" % (out_dir, time.time() - t))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("targets", nargs="*", help="function names or addresses")
    ap.add_argument("--setup", action="store_true", help="create and analyse the project")
    ap.add_argument("--force", action="store_true", help="with --setup: rebuild an existing project")
    ap.add_argument("--rename", action="store_true", help="re-apply every functions.csv name")
    ap.add_argument("--all", nargs="?", const=DRAFTS, metavar="OUT_DIR",
                    help="export every function (default %(const)s)")
    ap.add_argument("--fresh", action="store_true", help="ignore the --all export, run Ghidra")
    ap.add_argument("--typed", action="store_true",
                    help="use the typed project (build/ghidra-typed/, drafts in build/drafts-typed/)")
    ap.add_argument("--types", action="store_true", help="with --typed: re-apply the types")
    args = ap.parse_args()
    if args.typed:
        use_typed()
        if args.all == DRAFTS[:-len("-typed")]:
            args.all = DRAFTS
    if args.types:
        if not TYPED:
            sys.exit("draft: --types needs --typed")
        with Lock():
            run_ghidra([], maxmem="8G", force_types=True)
        return

    if args.setup:
        with Lock():
            (setup_typed if TYPED else setup)(args.force)
        return
    if args.rename:
        with Lock():
            run_ghidra([], force_names=True)
        return
    if args.all:
        export_all(os.path.abspath(args.all))
        return
    if not args.targets:
        ap.print_help()
        return

    rows = read_csv()
    addrs = []
    for t in args.targets:
        addrs += [a for a in resolve(t, rows) if a not in addrs]

    if not args.fresh and read_file(os.path.join(DRAFTS, STAMP_FILE)) == current_stamp():
        paths = [os.path.join(DRAFTS, "0x%x.c" % a) for a in addrs]
        if all(os.path.isfile(p) for p in paths):
            for p in paths:
                print(open(p, encoding="utf-8").read())
            return

    fd, out = tempfile.mkstemp(suffix=".c", prefix="draft-")
    os.close(fd)
    try:
        with Lock():
            run_ghidra([["TtydDecompile.java", "list", out] + ["%x" % a for a in addrs]])
        print(open(out, encoding="utf-8").read(), end="")
    finally:
        os.remove(out)


if __name__ == "__main__":
    main()
