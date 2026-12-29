# Building

The build compiles the code and compares it with the original, function by function. It does not produce a playable game.

## Game versions

| Version | Where it comes from | SHA-256 of the ExeFS `main` |
|---|---|---|
| 1.0.1 (the target) | Update NSP, title `0100ECD018EBE800` | `31587540a5a235adf93715996f8ecf31041960e8b3a15111088d057f7b1e3d1d` |
| 1.0.0 | Game card or base game, title `0100ECD018EBE000` | `edf179d507c703bb920a38d55916dd1c6ef9ac1b1818f457764841f7d4c38ad1` |

## Dependencies and setup

You need git, Python 3.12 or newer, Ninja (on `PATH`; `tools/gate.sh` also finds it in `compilers/ninja/`) and the `main` file of your own copy of the game. Everything below goes under `compilers/` and `orig/`, which git ignores, so none of it is ever committed.

### Python packages

Install them into a virtual environment named `.venv` in the repository's root:

```
python -m venv .venv
source .venv/bin/activate          # Linux, macOS
source .venv/Scripts/activate      # Windows, in Git Bash
pip install -r requirements.txt
```

In PowerShell, activate it with `.venv\Scripts\Activate.ps1`. The versions are pinned to the ones the project is checked with.

`tools/gate.sh` uses the Python in `.venv` by itself. It runs Python in isolated mode, which ignores packages installed for your user only, so a plain `pip install` outside a virtual environment may not be enough. To use another Python that has the packages, set `PYTHON=<path>`.

`pip install ninja` in the same environment is one way to get Ninja. It is then on `PATH` only while the environment is active.

### The game's `main`

```
python tools/setup.py --nso <exefs/main of the 1.0.1 update>
python tools/setup.py --version 1.0.0 --nso <exefs/main of 1.0.0>
```

`setup.py` checks the file against the SHA-256 above and writes `orig/v101/main.elf` or `orig/v100/main.elf`. Extract the ExeFS `main` from your own copy of the game first; this repository has no tool for that. The gate needs only 1.0.1. The check of 1.0.0 and the version map (`tools/vermap.py`) also need 1.0.0, so set up both if you can (see [Versions](TOOLCHAIN.md#versions)).

### Tables for some of the tools

```
python tools/setup.py --tables
```

This reads your 1.0.1 executable and writes `build/tables/vtables.csv` (every vtable slot) and `build/tables/script_api.csv` (every function, type and variable registered with AngelScript). Neither the build nor the gate needs them. The typed drafts (`tools/draft.py --typed`) and `tools/units.py` do. They hold text from the game, so they are never committed.

### Headers

The libc++, musl and clang builtin headers come from Zig 0.9.1. On Linux or macOS run `pip install ziglang==0.9.1` in the same virtual environment. On Windows download [zig-windows-x86_64-0.9.1.zip](https://ziglang.org/download/0.9.1/zig-windows-x86_64-0.9.1.zip) and unzip it in `compilers/` (create that folder first), which gives `compilers/zig-windows-x86_64-0.9.1/`. `configure.py` finds either.

### Compiler

The build uses clang 13.0.1 with `tools/llvm13/fork-options.patch`, which adds options for known differences of the compiler that Nintendo's SDK uses. A second small patch, `lld-cache.patch`, lets the linker reuse the results of earlier links. [TOOLCHAIN.md](TOOLCHAIN.md#patched-clang-13) explains what each option does. Build the compiler once:

```
bash tools/llvm13/build.sh      # Linux, macOS: needs git, cmake, ninja and a C++ compiler
./tools/llvm13/build.bat        # Windows, in Git Bash: needs Visual Studio Build Tools 2022 with the MSVC 14.29 toolset
```

It fetches `llvmorg-13.0.1`, applies the patches and puts `clang` and `ld.lld` in `compilers/llvm-13-patched/bin/`, where `configure.py` looks (worktrees share the main checkout's copy). Expect 20 to 60 minutes and 2 to 2.5 GB of disk. Both scripts run 8 compile jobs at a time; set `NJ` to change that, such as `NJ=4`.

In cmd or PowerShell the Windows script is `tools\llvm13\build.bat`. In the Visual Studio Installer, choose "Desktop development with C++" with its CMake tools, and add "MSVC v142 - VS 2019 C++ x64/x86 build tools (v14.29-16.11)" under Individual components.

On Windows the script also needs git, Python and Ninja (on `PATH` or in `compilers\ninja\`). It uses the CMake that comes with Visual Studio. It looks for Visual Studio in `C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools`; for another edition or folder, set `VSDIR` to that folder first.

With GCC 13 or newer, run the Linux script as `CXXFLAGS="-include cstdint -include limits" bash tools/llvm13/build.sh`.

`--compiler` of `configure.py`, or `$TTYD_COMPILER`, chooses another compiler. It has to know the options of the patch: an unpatched clang 13 can't compile every file and doesn't give the original's code.

### Optional extras

- Decompiler drafts: Ghidra 12.1.4 in `compilers/ghidra/` and a JDK 21 in `compilers/jdk21/`, then `python tools/draft.py --setup`. See [Drafts](TOOLCHAIN.md#drafts).
- `tools/check_offsets.py` and the typed drafts need libclang 13: `pip install --target compilers/libclang-13.0.0 libclang==13.0.0`.

## Building and checking

```
python configure.py
ninja
bash tools/gate.sh
```

`ninja` compiles AngelScript to `build/obj/`, compiles the game code to bitcode in `build/bc/` and links it with ThinLTO into `build/lto/`. The first build takes about 10 minutes with 8 jobs. `build/` takes 3.2 GB; allow about 7 GB for everything. The linker's warning `cannot find entry symbol _start` is expected.

To use fewer processor cores, run `ninja -j 4`. `NINJA_JOBS=4` does the same for `tools/gate.sh`, and `TTYD_LTO_JOBS=4`, set before `configure.py`, limits the link.

`tools/gate.sh` needs a Bash shell; on Windows, Git Bash will do. It builds what has changed, checks every function marked `O` (matching) in `data/functions.csv`, and checks that these functions refer to the right variables, tables and callees. The line that starts with `GATE` is the result:

- `GATE OK (O n, m n, M n)`: every function marked as matching still matches. `m` and `M` stand for functions with a small or a large known difference; there are none left.
- `GATE FAIL (...)`: a change broke a match, or the build failed. Failing functions are listed below the line, build errors and wrong references above it.

To build and check 1.0.0 instead, run `bash tools/gate.sh --version 1.0.0`. Its result line starts with `GATE[1.0.0]`, as in `GATE[1.0.0] OK`, and one more line follows it. The next plain `tools/gate.sh` goes back to 1.0.1.

`main` must stay at `GATE OK`. Compare the line itself, not the exit status. Every change has to pass this check, also one that only touches comments; see [CONTRIBUTING.md](CONTRIBUTING.md).

`python tools/check_repo.py` checks the documents, tables and writing rules. It needs no build and no game files.

`configure.py` also writes `compile_commands.json`, which gives [clangd](https://clangd.llvm.org/) the flags of every file. In VS Code, install the extensions the project recommends.

### Checking one function

`data/functions.csv` lists every function by its mangled name, in which each part has its length in front: `math::SinDeg` is `_ZN4math6SinDegEf`. Search the file for `6SinDeg`, take the address from the first column and pass it to a tool:

```
python tools/quick.py 0x71002d0100
python tools/disasm.py 0x71002d0100
```

`quick.py` compiles the function's file and compares the function with the original. It takes everything else from the last full build, so `ninja` must have finished once before. `disasm.py` shows the original's instructions and needs no build. The other scripts are in [tools/README.md](../tools/README.md).
