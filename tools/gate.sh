#!/usr/bin/env bash
# The gate: rebuild everything, then check every O/m/M function against the original.
# Prints exactly one result line. Compare that line, never the exit status of a pipe.
#   GATE OK (O <n>, m <n>, M <n>)
set -u
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
MAIN="$(dirname "$(git rev-parse --path-format=absolute --git-common-dir)")"
pick() { [ -e "$ROOT/$1" ] && echo "$ROOT/$1" || echo "$MAIN/$1"; }
# Windows layout first (venv, bundled ninja), then whatever is on PATH.
first() { for c in "$@"; do [ -e "$c" ] && { echo "$c"; return; }; command -v "$c" && return; done; }
PY="${PYTHON:-$(first "$(pick .venv/Scripts/python.exe)" "$(pick .venv/bin/python)" python3 python)}"
NINJA="${NINJA:-$(first "$(pick compilers/ninja/ninja.exe)" "$(pick compilers/ninja/ninja)" ninja)}"
# Leftover merge conflict markers in tracked text (docs and data are not compiled, so nothing else
# would notice them).
if git grep -qE '^(<<<<<<<|>>>>>>>) ' -- . ':!*.patch'; then
  git grep -nE '^(<<<<<<<|>>>>>>>) ' -- . ':!*.patch' | head -5
  echo "GATE FAIL (conflict markers)"
  exit 1
fi
"$PY" -I configure.py > /dev/null || { echo "GATE FAIL (configure)"; exit 1; }
# NINJA_JOBS caps the build (ninja -j), for machines shared with other work.
if ! out=$("$NINJA" ${NINJA_JOBS:+-j "$NINJA_JOBS"} 2>&1); then
  echo "$out" | tail -20
  echo "GATE FAIL (build)"
  exit 1
fi
"$PY" -I tools/check.py --gate
