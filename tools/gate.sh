#!/usr/bin/env bash
# The gate: rebuild everything, then check every O/m/M function against the original.
# Prints exactly one result line. Compare that line, never the exit status of a pipe.
#   GATE OK (O <n>, m <n>, M <n>)
set -u
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
MAIN="$(dirname "$(git rev-parse --path-format=absolute --git-common-dir)")"
pick() { [ -e "$ROOT/$1" ] && echo "$ROOT/$1" || echo "$MAIN/$1"; }
PY="${PYTHON:-$(pick .venv/Scripts/python.exe)}"
NINJA="${NINJA:-$(pick compilers/ninja/ninja.exe)}"
# Leftover merge conflict markers in tracked text (docs and data are not compiled, so nothing else
# would notice them).
if git grep -qE '^(<<<<<<<|>>>>>>>) ' -- . ':!*.patch'; then
  git grep -nE '^(<<<<<<<|>>>>>>>) ' -- . ':!*.patch' | head -5
  echo "GATE FAIL (conflict markers)"
  exit 1
fi
"$PY" -I configure.py > /dev/null || { echo "GATE FAIL (configure)"; exit 1; }
if ! out=$("$NINJA" 2>&1); then
  echo "$out" | tail -20
  echo "GATE FAIL (build)"
  exit 1
fi
"$PY" -I tools/check.py --gate
