#!/usr/bin/env bash
# Build the patched clang 13 (docs/TOOLCHAIN.md, "Patched clang 13") into compilers/llvm-13-patched/bin
# on Linux or macOS. On Windows use tools/llvm13/build.bat (MSVC 14.29).
#
#   tools/llvm13/build.sh            (NJ=8 by default)
#
# Needs git, cmake, ninja, Python 3 and a C++14 host compiler. Each step is skipped when already
# done, so the script can be rerun after a failure.
set -eu
NJ="${NJ:-8}"
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
# Worktrees share the main checkout's compilers directory.
MAIN="$(dirname "$(git -C "$ROOT" rev-parse --path-format=absolute --git-common-dir)")"
C="$MAIN/compilers"
SRC="$C/llvm-13-src" BLD="$C/llvm-13-build" OUT="$C/llvm-13-patched/bin"
PATCH="$ROOT/tools/llvm13/fork-options.patch"
# ld.lld only: --save-temps keeps the .lto.o of units taken from the ThinLTO cache (configure.py).
LLD_PATCH="$ROOT/tools/llvm13/lld-cache.patch"

if [ ! -d "$SRC/.git" ]; then
  git clone --depth 1 --branch llvmorg-13.0.1 --filter=blob:none --sparse \
    https://github.com/llvm/llvm-project.git "$SRC"
  git -C "$SRC" sparse-checkout set llvm clang lld cmake libunwind/include
fi
git -C "$SRC" apply --reverse --check "$PATCH" 2>/dev/null || git -C "$SRC" apply "$PATCH"
git -C "$SRC" apply --reverse --check "$LLD_PATCH" 2>/dev/null || git -C "$SRC" apply "$LLD_PATCH"

mkdir -p "$BLD" "$OUT"
cd "$BLD"
[ -f build.ninja ] || cmake -G Ninja "$SRC/llvm" -DCMAKE_BUILD_TYPE=Release -DLLVM_ENABLE_ASSERTIONS=OFF \
  -DLLVM_ENABLE_PROJECTS="clang;lld" -DLLVM_TARGETS_TO_BUILD=AArch64 -DLLVM_INCLUDE_TESTS=OFF \
  -DLLVM_INCLUDE_EXAMPLES=OFF -DLLVM_INCLUDE_BENCHMARKS=OFF -DLLVM_INCLUDE_DOCS=OFF \
  -DCLANG_INCLUDE_TESTS=OFF -DLLVM_ENABLE_ZLIB=OFF -DLLVM_ENABLE_LIBXML2=OFF -DLLVM_ENABLE_TERMINFO=OFF \
  -DCLANG_ENABLE_ARCMT=OFF -DCLANG_ENABLE_STATIC_ANALYZER=OFF -DLLVM_OPTIMIZED_TABLEGEN=ON
ninja -j "$NJ" clang lld
# bin/clang and bin/ld.lld are symlinks to versioned files; copy their targets.
cp -L bin/clang "$OUT/clang"
cp -L bin/ld.lld "$OUT/ld.lld"
echo "save-temps-cache" > "$OUT/ld.lld.features"
echo "Patched clang 13: $OUT/clang"
