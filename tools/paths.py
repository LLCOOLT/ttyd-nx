"""Shared locations. Untracked inputs (orig/, compilers/) are looked up in this checkout first,
then in the main checkout, so git worktrees can share one copy of them."""
import os
import subprocess

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


_MAIN = []


def _main_checkout():
    """The main checkout (the directory holding the common .git), read from .git / gitdir / commondir: starting
    git for it takes longer."""
    if _MAIN:
        return _MAIN[0]
    res = None
    try:
        g = os.path.join(ROOT, ".git")
        if os.path.isdir(g):
            res = ROOT
        else:
            with open(g) as f:
                gitdir = f.read().strip().split("gitdir:", 1)[1].strip()
            gitdir = os.path.normpath(os.path.join(ROOT, gitdir))
            with open(os.path.join(gitdir, "commondir")) as f:
                common = os.path.normpath(os.path.join(gitdir, f.read().strip()))
            res = os.path.dirname(common)
    except (OSError, IndexError):
        res = None
    if res is None or not os.path.isdir(res):
        try:
            common = subprocess.run(["git", "rev-parse", "--path-format=absolute", "--git-common-dir"],
                                    cwd=ROOT, capture_output=True, text=True, check=True).stdout.strip()
            res = os.path.dirname(common)
        except (OSError, subprocess.CalledProcessError):
            res = ROOT
    _MAIN.append(res.replace("\\", "/"))
    return res


def shared(*parts):
    """Path to an untracked shared input, preferring this checkout."""
    local = os.path.join(ROOT, *parts)
    if os.path.exists(local):
        return local
    return os.path.join(_main_checkout(), *parts)


# The game version that is built and checked (docs/VERSIONS.md): $TTYD_VERSION, else build/version.txt (written
# by configure.py --version), else 1.0.1.
VERSIONS = {"1.0.1": "v101", "1.0.0": "v100"}
DEFAULT_VERSION = "1.0.1"


def _version():
    v = os.environ.get("TTYD_VERSION", "").strip()
    if not v:
        try:
            v = open(os.path.join(ROOT, "build", "version.txt")).read().strip()
        except OSError:
            v = DEFAULT_VERSION
    v = {"101": "1.0.1", "100": "1.0.0"}.get(v, v)
    if v not in VERSIONS:
        raise SystemExit(f"unknown TTYD version {v!r} (known: {', '.join(VERSIONS)})")
    return v


VERSION = _version()
# data/functions.csv holds the 1.0.1 addresses; data/functions_100.csv the 1.0.0 ones (same functions,
# translated by data/version_diff.csv, tools/vershift.py).
FUNCTIONS_CSV = os.path.join(ROOT, "data", "functions.csv" if VERSION == "1.0.1" else "functions_100.csv")
MAIN_ELF = shared("orig", VERSIONS[VERSION], "main.elf")
COMPILERS = shared("compilers")

# data/functions.csv and every table made from it are about 1.0.1, whichever version is being built.
MAIN_ELF_101 = shared("orig", "v101", "main.elf")

# Tables read out of the game's executable. They hold its text, so they are made on your machine
# (tools/setup.py --tables) and never committed.
TABLES = os.path.join(ROOT, "build", "tables")


def table(name):
    """Path to a table made by tools/setup.py --tables."""
    path = shared("build", "tables", name)
    if not os.path.isfile(path):
        raise SystemExit(f"build/tables/{name} is missing. Make it from your own copy of the game: python tools/setup.py --tables")
    return path


def zig_install():
    """(folder, executable name) of Zig 0.9.1: the Windows release, the Linux/macOS release, or
    `pip install ziglang==0.9.1`."""
    for name, exe in (("zig-windows-x86_64-0.9.1", "zig.exe"), ("zig-linux-x86_64-0.9.1", "zig"),
                      ("zig-macos-x86_64-0.9.1", "zig"), ("zig-macos-aarch64-0.9.1", "zig")):
        if os.path.exists(os.path.join(COMPILERS, name, exe)):
            return os.path.join(COMPILERS, name), exe
    try:
        import importlib.util
        spec = importlib.util.find_spec("ziglang")
        if spec and spec.origin:
            return os.path.dirname(spec.origin), "zig"
    except (ImportError, ValueError):
        pass
    return os.path.join(COMPILERS, "zig-windows-x86_64-0.9.1"), "zig.exe"


MAIN_CHECKOUT = _main_checkout()
# Ghidra project and decompiler drafts (tools/draft.py), one copy for all worktrees.
GHIDRA_WORK = os.path.join(MAIN_CHECKOUT, "build", "ghidra")
DRAFTS = os.path.join(MAIN_CHECKOUT, "build", "drafts")
