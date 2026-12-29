Paper Mario: The Thousand-Year Door (Nintendo Switch)
![Code Progress] ![Functions Progress] ![Named Progress]
=============

[Code Progress]: https://img.shields.io/badge/Code-100.00%25-blue
[Functions Progress]: https://img.shields.io/badge/Functions-100.00%25-blue
[Named Progress]: https://img.shields.io/badge/Named-100.00%25-blue

A matching decompilation of Paper Mario: The Thousand-Year Door for the Nintendo Switch, versions 1.0.0 and 1.0.1. The game's code is rebuilt as C++ that compiles to the same instructions as the original, function by function.

This repository does **not** contain any game executables, assets or console keys. You need your own copy of the game to build it. The one key in the source is the game's own for its save files, which is part of the code (`src/save/storage.cpp`).

## Status

**Scope:** the game's own code and the AngelScript 2.35.0 library built into it. About 664 KB of Nintendo SDK and C++ library code in the same file is not part of this project.

A function counts as matched when its instructions are the same as the original's. Not every reference from a function to data can be proven. The current figures are under [Detailed progress](#detailed-progress).

Some functions use small behaviour-identical tricks to reach the same instructions. They are marked in the code with `FAKE` comments and listed in [docs/FAKES.md](docs/FAKES.md).

[![Progress treemap: one cell per source file of main, sized by code bytes and coloured by how much of it matches](docs/progress.svg)](https://claude.ai/artifact/EmSkpa6BAW5Udg1C2NvBhu)

Live progress map (the interactive version of the treemap above): [1.0.1](https://claude.ai/artifact/EmSkpa6BAW5Udg1C2NvBhu)

## Quick build

You need git, Python 3.12 or newer, [ninja](https://github.com/ninja-build/ninja/releases), the headers of Zig 0.9.1 and a patched clang 13.0.1, which you build once (20 to 60 minutes). [docs/BUILDING.md](docs/BUILDING.md) has the steps for each.

```sh
git clone https://github.com/LLCOOLT/ttyd-nx.git
cd ttyd-nx
python -m venv .venv
source .venv/bin/activate    # Windows, in Git Bash: source .venv/Scripts/activate
pip install -r requirements.txt
python tools/setup.py --version 1.0.1 --nso <exefs/main of the 1.0.1 update>
# Once: get the Zig 0.9.1 headers and build the compiler (docs/BUILDING.md)
bash tools/llvm13/build.sh   # Windows, in Git Bash: ./tools/llvm13/build.bat
python configure.py
ninja
bash tools/gate.sh
```

A good build ends with a line that starts with `GATE OK`.

## Documentation

| Document | What it covers |
|---|---|
| [docs/BUILDING.md](docs/BUILDING.md) | Game versions, dependencies, the compiler, building and checking |
| [docs/CONTRIBUTING.md](docs/CONTRIBUTING.md) | The gate rule, code standards, fakes, layout of the game code |
| [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) | How the game is put together, and where each part lives |
| [docs/VERSIONS.md](docs/VERSIONS.md) | The two versions, and what 1.0.1 changed |
| [docs/GLOSSARY.md](docs/GLOSSARY.md) | Names, area codes and abbreviations used in the code |
| [docs/KNOWN_GAME_BUGS.md](docs/KNOWN_GAME_BUGS.md) | Bugs of the original game that the code keeps |
| [docs/TOOLCHAIN.md](docs/TOOLCHAIN.md) | The original program file, the compiler and its flags, the compiler patch, recovered source files |
| [docs/FAKES.md](docs/FAKES.md) | The behaviour-identical matching tricks, per function |
| [docs/NAME_PROVENANCE.md](docs/NAME_PROVENANCE.md) | Where names come from, and which were invented here |
| [docs/COMPILER.md](docs/COMPILER.md) | How the compiler turns source into instructions, and what to try when a function no longer matches |
| [docs/THIRD_PARTY.md](docs/THIRD_PARTY.md) | Third-party code and tools, origins and licences |
| [tools/README.md](tools/README.md) | The scripts in `tools/` |

## Project layout

- `src/`: the game's code, by namespace: `wld/` (`fld/` field, `btl/` battle, `chr/` characters), `gfx/`, `snd/`, `ui/`, `script/`, `collision/` and others.
- `include/`: headers, mirroring `src/`. `include/nn/` declares the parts of Nintendo's SDK that the game uses.
- `lib/angelscript/`: AngelScript 2.35.0 with the changes the game has.
- `data/`: tables about the original. `functions.csv` lists every function with its address, size, name and status.
- `docs/`, `tools/`: documentation and scripts.

## Licence and credit

The project's own code is under the MIT licence: [LICENSE](LICENSE). Third-party code keeps its own licence; see [docs/THIRD_PARTY.md](docs/THIRD_PARTY.md). Thanks to the authors of:

- [AngelScript](https://www.angelcode.com/angelscript/) by Andreas Jonsson, included under the zlib licence.
- The [GameCube decompilation](https://github.com/LLCOOLT/ttyd) and [doldecomp/ttyd](https://github.com/doldecomp/ttyd) by NWPlayer123, which it began from, under the MIT licence.
- [LLVM](https://llvm.org/) (clang 13 and ld.lld) and [Zig](https://ziglang.org/) 0.9.1 for the headers.
- [Ghidra](https://github.com/NationalSecurityAgency/ghidra), [Capstone](https://www.capstone-engine.org/) and [pyelftools](https://github.com/eliben/pyelftools).
- `tools/ninja_syntax.py` from the [Ninja](https://ninja-build.org/) project.

## Detailed progress

Generated by `tools/update_readme.py` from `data/functions.csv`. In that file `O` marks a matched function, `U` one that doesn't match (there are none) and `L` library code that isn't counted.

<!-- progress-start -->
| Measure | Value |
|---|---|
| **Code matching** (by code size) | **100.00%** (10,543,612 / 10,543,612 bytes) |
| Functions matching | 29,636 / 29,636 (100.00%) |
| Functions named | 29,636 / 29,636 (100.00%) |

| Region | Code matching | Bytes | Functions matching | Named |
|---|---|---|---|---|
| Game code | 100.00% | 9,729,632 / 9,729,632 | 28,026 / 28,026 | 28,026 |
| AngelScript | 100.00% | 813,980 / 813,980 | 1,610 / 1,610 | 1,610 |
<!-- progress-end -->
