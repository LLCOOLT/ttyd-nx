"""Shared locations. Untracked inputs (orig/, compilers/) are looked up in this checkout first,
then in the main checkout, so git worktrees can share one copy of them."""
import os
import subprocess

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def _main_checkout():
    try:
        common = subprocess.run(["git", "rev-parse", "--path-format=absolute", "--git-common-dir"],
                                cwd=ROOT, capture_output=True, text=True, check=True).stdout.strip()
        return os.path.dirname(common)
    except (OSError, subprocess.CalledProcessError):
        return ROOT


def shared(*parts):
    """Path to an untracked shared input, preferring this checkout."""
    local = os.path.join(ROOT, *parts)
    if os.path.exists(local):
        return local
    return os.path.join(_main_checkout(), *parts)


MAIN_ELF = shared("orig", "v100", "main.elf")
COMPILERS = shared("compilers")
