#!/usr/bin/env python3
"""Prepare the original executable for the decomp.

  python tools/setup.py --nso <ExeFS main of the 1.0.1 update>
  python tools/setup.py --version 1.0.0 --nso <ExeFS main of 1.0.0>
  python tools/setup.py --tables    # only for some of the tools; alone or together with --nso

Writes orig/v101/main.elf (orig/v100/main.elf for 1.0.0) and checks both files against the known SHA-256
of that version. The build targets 1.0.1. Only the 1.0.0 build and the version map (tools/vermap.py) need
1.0.0. Extract the ExeFS `main` from your own copy of the game first; there is no tool for that here.

--tables reads the 1.0.1 executable and writes two tables to build/tables/: vtables.csv (tools/rtti.py)
and script_api.csv (tools/name_registrations.py). The build and the gate don't need them. They carry the
function names of data/functions.csv, so make them again after names change. It takes about a minute.
Nothing here is ever committed.
"""
import argparse
import hashlib
import os
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from nso2elf import nso_to_elf  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
# version -> (orig/ directory, SHA-256 of the ExeFS main, SHA-256 of main.elf)
VERSIONS = {
    "1.0.0": ("v100", "edf179d507c703bb920a38d55916dd1c6ef9ac1b1818f457764841f7d4c38ad1",
              "72887cc10c5f412526111bf2a8475f96edd4635965f2c0a1007e5b80a8dbb42e"),
    "1.0.1": ("v101", "31587540a5a235adf93715996f8ecf31041960e8b3a15111088d057f7b1e3d1d",
              "a28808b7c119bb8ae75624e83068c584dcc47a8687e3247f6fce9faec30fb697"),
}


def sha256(path):
    with open(path, "rb") as f:
        return hashlib.sha256(f.read()).hexdigest()


def make_tables():
    import paths
    if not os.path.isfile(paths.MAIN_ELF_101):
        sys.exit("--tables needs the 1.0.1 executable: run this with --nso <ExeFS main of the 1.0.1 update> as well")
    if sha256(paths.MAIN_ELF_101) != VERSIONS["1.0.1"][2]:
        sys.exit(f"{paths.MAIN_ELF_101} is not the 1.0.1 executable; prepare it again with --nso")
    for script, *args in (("rtti.py", "--vtables-only"), ("name_registrations.py",)):
        subprocess.run([sys.executable, "-I", os.path.join(ROOT, "tools", script), *args], check=True)
    print(f"OK: tables written to {os.path.relpath(paths.TABLES, ROOT)}")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--nso")
    ap.add_argument("--version", choices=sorted(VERSIONS), default="1.0.1",
                    help="the version of the file (default: 1.0.1)")
    ap.add_argument("--tables", action="store_true", help="make the tables in build/tables/ from the 1.0.1 executable")
    a = ap.parse_args()
    if a.tables and not a.nso:
        make_tables()
        return
    if not a.nso:
        ap.error("give --nso or --tables")
    sub, MAIN_NSO_SHA256, MAIN_ELF_SHA256 = VERSIONS[a.version]
    ORIG = os.path.join(ROOT, "orig", sub)

    got = sha256(a.nso)
    if got != MAIN_NSO_SHA256:
        sys.exit(f"main does not match v{a.version}\n  expected {MAIN_NSO_SHA256}\n  got      {got}")
    os.makedirs(ORIG, exist_ok=True)
    elf = os.path.join(ORIG, "main.elf")
    with open(a.nso, "rb") as f:
        data, _ = nso_to_elf(f.read())
    with open(elf, "wb") as f:
        f.write(data)
    got = sha256(elf)
    if got != MAIN_ELF_SHA256:
        sys.exit(f"main.elf conversion differs from the reference\n  expected {MAIN_ELF_SHA256}\n  got      {got}")
    print(f"OK: {os.path.relpath(elf, ROOT)} (v{a.version})")
    if a.tables:
        make_tables()


if __name__ == "__main__":
    main()
