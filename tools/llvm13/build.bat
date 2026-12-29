@echo off
rem Build the patched clang 13 (docs/TOOLCHAIN.md) into compilers\llvm-13-patched\bin.
rem
rem   tools\llvm13\build.bat            (NJ=8 by default: set NJ=4 to build with fewer jobs)
rem
rem Needs: git, Python 3, Visual Studio Build Tools 2022 with the MSVC 14.29 toolset (VS 2019's) and
rem its bundled CMake, and ninja (compilers\ninja, or on PATH). About an hour at -j 8, 2.5 GB of disk.
rem Steps: sparse clone of llvmorg-13.0.1 into compilers\llvm-13-src, git apply fork-options.patch,
rem configure and build clang and lld in compilers\llvm-13-build, copy clang.exe and ld.lld.exe.
rem Each step is skipped when already done, so the script can be rerun after a failure.
setlocal
if "%NJ%"=="" set NJ=8
set ROOT=%~dp0..\..
pushd "%ROOT%" || exit /b 1
set ROOT=%CD%
popd
rem In a git worktree: use the main checkout's compilers directory.
rem The quotes around --path-format=absolute matter: cmd splits an unquoted = into two arguments.
set COMMON=
for /f "delims=" %%d in ('git -C "%ROOT%" rev-parse "--path-format=absolute" --git-common-dir') do set COMMON=%%d
if not defined COMMON (
  echo git could not find this repository: clone it with git, then run this script again.
  exit /b 1
)
for %%d in ("%COMMON%\..") do set MAIN=%%~fd
set C=%MAIN%\compilers
set SRC=%C%\llvm-13-src
set BLD=%C%\llvm-13-build
set OUT=%C%\llvm-13-patched\bin
set PATCH=%ROOT%\tools\llvm13\fork-options.patch
rem ld.lld only: --save-temps keeps the .lto.o of units taken from the ThinLTO cache (configure.py).
set LLD_PATCH=%ROOT%\tools\llvm13\lld-cache.patch
if "%VSDIR%"=="" set VSDIR=C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools

if not exist "%SRC%\.git" (
  git clone --depth 1 --branch llvmorg-13.0.1 --filter=blob:none --sparse https://github.com/llvm/llvm-project.git "%SRC%" || exit /b 1
  git -C "%SRC%" sparse-checkout set llvm clang lld cmake libunwind/include || exit /b 1
)
rem Apply the patch unless it is already applied.
git -C "%SRC%" apply --reverse --check "%PATCH%" 2>nul
if errorlevel 1 (
  git -C "%SRC%" apply "%PATCH%" || exit /b 1
)
git -C "%SRC%" apply --reverse --check "%LLD_PATCH%" 2>nul
if errorlevel 1 (
  git -C "%SRC%" apply "%LLD_PATCH%" || exit /b 1
)

call "%VSDIR%\VC\Auxiliary\Build\vcvarsall.bat" x64 -vcvars_ver=14.29 || exit /b 1
set PATH=%VSDIR%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;%C%\ninja;%PATH%
for /f "delims=" %%p in ('where python') do if not defined PY set PY=%%p
if not exist "%BLD%" mkdir "%BLD%"
cd /d "%BLD%" || exit /b 1
if not exist build.ninja (
  cmake -G Ninja "%SRC%\llvm" -DCMAKE_BUILD_TYPE=Release -DLLVM_ENABLE_ASSERTIONS=OFF -DLLVM_ENABLE_PROJECTS=clang;lld -DLLVM_TARGETS_TO_BUILD=AArch64 -DLLVM_INCLUDE_TESTS=OFF -DLLVM_INCLUDE_EXAMPLES=OFF -DLLVM_INCLUDE_BENCHMARKS=OFF -DLLVM_INCLUDE_DOCS=OFF -DCLANG_INCLUDE_TESTS=OFF -DLLVM_ENABLE_ZLIB=OFF -DLLVM_ENABLE_LIBXML2=OFF -DLLVM_ENABLE_TERMINFO=OFF -DCLANG_ENABLE_ARCMT=OFF -DCLANG_ENABLE_STATIC_ANALYZER=OFF -DLLVM_OPTIMIZED_TABLEGEN=ON -DLLVM_ENABLE_DIA_SDK=OFF "-DPython3_EXECUTABLE=%PY%" || exit /b 1
)
ninja -j %NJ% clang lld || exit /b 1

if not exist "%OUT%" mkdir "%OUT%"
copy /y "%BLD%\bin\clang.exe" "%OUT%\clang.exe" >nul || exit /b 1
copy /y "%BLD%\bin\ld.lld.exe" "%OUT%\ld.lld.exe" >nul || exit /b 1
rem configure.py turns the ThinLTO cache on only for an ld.lld with lld-cache.patch.
echo save-temps-cache> "%OUT%\ld.lld.features"
echo Patched clang 13: %OUT%\clang.exe
