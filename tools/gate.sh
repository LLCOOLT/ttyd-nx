#!/usr/bin/env bash
# The gate: build what has changed, check every O/m/M function against the original (tools/check.py), and check
# that the matched functions name the right variables, tables and callees (tools/refcheck.py).
# Prints exactly one result line. Compare that line, never the exit status of a pipe.
#   GATE OK (O <n>, m <n>, M <n>)
# The line before it sums up the references. An error there that data/known_reference_issues.csv does not list,
# or a listed one that is gone, gives GATE FAIL (references ...) as the last line.
# It checks main 1.0.1. `tools/gate.sh --version 1.0.0` builds and checks 1.0.0 instead (docs/VERSIONS.md;
# its line reads `GATE[1.0.0] ...`); the next plain gate.sh switches the tree back to 1.0.1.
set -u
VERSION=1.0.1
[ "${1:-}" = --version ] && { VERSION="${2:?--version 1.0.1|1.0.0}"; shift 2; }
[ $# = 0 ] || { echo "usage: tools/gate.sh [--version 1.0.1|1.0.0]"; exit 2; }
export TTYD_VERSION="$VERSION"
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
"$PY" -I configure.py --version "$VERSION" > /dev/null || { echo "GATE FAIL (configure)"; exit 1; }
# NINJA_JOBS caps the build (ninja -j), for a machine that has other work to do.
if ! out=$("$NINJA" ${NINJA_JOBS:+-j "$NINJA_JOBS"} 2>&1); then
  echo "$out" | tail -20
  echo "GATE FAIL (build)"
  exit 1
fi
if [ "$VERSION" = 1.0.1 ]; then
  # Side by side, because each of them reads all objects.
  refs=$(mktemp)
  trap 'rm -f "$refs"' EXIT
  "$PY" -I tools/refcheck.py --gate > "$refs" 2>&1 &
  job=$!
  out=$("$PY" -I tools/check.py --gate 2>&1)
  line=$(tail -1 <<<"$out")
  case "$line" in "GATE OK"*) ;; *) kill "$job" 2>/dev/null; wait "$job" 2>/dev/null; echo "$out"; exit 1 ;; esac
  wait "$job"
  status=$?
  unverified=$(sed -n 's/^O rows with unverified references: //p' <<<"$out" | tr -d '\r')
  sed "\$s/)\r*\$/; $unverified functions have references that tools\/check.py cannot verify)/" "$refs"
  if [ "$status" != 0 ] || ! grep -q '^REFERENCES OK' "$refs"; then
    echo "GATE FAIL (references: see the lines above and data/known_reference_issues.csv)"
    exit 1
  fi
  echo "$line"
else
  "$PY" -I tools/check.py --gate | sed "s/^GATE /GATE[$VERSION] /"
  echo "(data/functions_100.csv against orig/v${VERSION//./}/main.elf; plain tools/gate.sh returns this tree to 1.0.1)"
fi
