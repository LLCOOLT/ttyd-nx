# Third-party code and tools

The code written for this project is under the MIT licence in [LICENSE](../LICENSE). That licence covers this project's own work. It gives no rights to the game, its assets or its original code, which belong to their owners. This project is not affiliated with or endorsed by Nintendo.

The parts below come from others and keep their own terms.

## In this repository

| Path | What it is | Licence |
|---|---|---|
| `lib/angelscript/` | [AngelScript](https://www.angelcode.com/angelscript/) 2.35.0 by Andreas Jonsson: the library and the add-ons in `add_on/` (but see the next row), with the changes the game's build of it has. Changed and added files are marked `TTYD`. | zlib licence, text below. The add-on files carry no notice of their own; they are part of the AngelScript SDK and under the same licence. |
| `lib/angelscript/include/as_proxy.h`, `lib/angelscript/source/as_proxy.cpp`, `lib/angelscript/add_on/scriptprint/` | Not part of AngelScript: written here for an interface and an add-on of the game's own | MIT, as the rest of this project |
| Parts of `src/` where this game does the same as the 2004 one, for example `src/sys/qqsort.cpp` and `src/wld/btl/sac/scissor.cpp` | Written after the [GameCube decompilation](https://github.com/LLCOOLT/ttyd), which began as a fork of [doldecomp/ttyd](https://github.com/doldecomp/ttyd) by NWPlayer123 | MIT, text below |
| `tools/libcxx/__locale`, `tools/libcxx/__random/` | Changed copies of headers of [libc++](https://libcxx.llvm.org/) 13 | Apache License 2.0 with LLVM Exceptions, notice in the files |
| `tools/libcxx/__config`, `tools/libcxx/__config_site` | Small configuration headers for libc++, written here | MIT |
| `tools/llvm13/*.patch` | Changes to [LLVM](https://llvm.org/) 13.0.1 (clang, lld). They quote parts of the LLVM source. | Apache License 2.0 with LLVM Exceptions |
| `tools/ninja_syntax.py` | From the [Ninja](https://ninja-build.org/) project | Apache License 2.0, notice in the file |
| `include/nn/` | Declarations for the part of Nintendo's SDK that the game uses, written for this project from the game and from general knowledge of the SDK's published names, and not checked against Nintendo's files ([where the names come from](NAME_PROVENANCE.md#nintendos-sdk)). No SDK files or libraries are included. | This project's own text: MIT. The SDK itself belongs to Nintendo. |

## Needed to build, not included

| Tool | Used for |
|---|---|
| [LLVM 13.0.1](https://github.com/llvm/llvm-project) | clang and ld.lld, built with the patches above |
| [Zig 0.9.1](https://ziglang.org/) | its libc++, musl and clang headers |
| libclang 13, [pyelftools](https://github.com/eliben/pyelftools), [Capstone](https://www.capstone-engine.org/) | the scripts in `tools/` |
| [Ghidra](https://github.com/NationalSecurityAgency/ghidra) (optional) | reading the original code |

## Licence of the GameCube decompilation

```
MIT License

Copyright (c) 2019-2025 NWPlayer123
Copyright (c) 2026 LLCOOLT and contributors

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

## AngelScript licence

```
   AngelCode Scripting Library
   Copyright (c) 2003-2020 Andreas Jonsson

   This software is provided 'as-is', without any express or implied
   warranty. In no event will the authors be held liable for any
   damages arising from the use of this software.

   Permission is granted to anyone to use this software for any
   purpose, including commercial applications, and to alter it and
   redistribute it freely, subject to the following restrictions:

   1. The origin of this software must not be misrepresented; you
      must not claim that you wrote the original software. If you use
      this software in a product, an acknowledgment in the product
      documentation would be appreciated but is not required.

   2. Altered source versions must be plainly marked as such, and
      must not be misrepresented as being the original software.

   3. This notice may not be removed or altered from any source
      distribution.

   The original version of this library can be located at:
   http://www.angelcode.com/angelscript/

   Andreas Jonsson
   andreas@angelcode.com
```
