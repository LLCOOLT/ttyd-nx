# Toolchain and original program

What is known about the original program file and the tools that made it, and how this project reproduces them. How to set everything up is in [BUILDING.md](BUILDING.md). How the compiler turns source into instructions is in [COMPILER.md](COMPILER.md).

In this document "`main`" is the game's program file: Paper Mario: The Thousand-Year Door for the Nintendo Switch, title `0100ECD018EBE000`. Addresses are those of 1.0.1, with `main` loaded at `0x7100000000`, unless a line says otherwise.

## Versions

The build targets 1.0.1, the update, by default, and can also build 1.0.0. [VERSIONS.md](VERSIONS.md) says what changed between them and how the source tells them apart.

- `python configure.py --version 1.0.0` or `1.0.1` chooses the version and remembers it in `build/version.txt`. The environment variable `TTYD_VERSION` overrides the choice for the tools. `tools/gate.sh` always checks 1.0.1 unless it is called with `--version 1.0.0`.
- `data/functions.csv` holds the 1.0.1 addresses, `data/functions_100.csv` the 1.0.0 ones.
- Both versions have the same functions, and 11 of them changed. The functions up to `0x71002a72dc` have the same address in both. Nearly all later ones moved up by 0x20c to 0x9f8 bytes. `.rodata` grew by 0x98 bytes, and `.data` and `.bss` kept their addresses and sizes.
- Many comments in `src/` and `include/` give 1.0.0 addresses. `python tools/vershift.py to101 <address>` translates the start of a function to 1.0.1, and `to100` goes the other way.
- `data/version_diff.csv` holds the moved ranges and the changed functions. `python tools/vermap.py --out <folder>` compares the two program files again and writes a diff of each changed function. It needs both of them.

## Preparing `main`

Extract the ExeFS of your own copy of the game, then run:

```
python tools/setup.py --nso <exefs/main of the 1.0.1 update>
python tools/setup.py --version 1.0.0 --nso <exefs/main of 1.0.0>
```

`tools/setup.py` checks the file, turns it into an ELF file with `tools/nso2elf.py`, checks that too and writes `orig/v101/main.elf` or `orig/v100/main.elf`. Git ignores `orig/`.

### Expected hashes (SHA-256)

The script checks `main` and `main.elf`. The other files aren't needed; their hashes help to tell whether a dump is good.

| File | 1.0.1 | 1.0.0 |
|---|---|---|
| `main` | `31587540a5a235adf93715996f8ecf31041960e8b3a15111088d057f7b1e3d1d` | `edf179d507c703bb920a38d55916dd1c6ef9ac1b1818f457764841f7d4c38ad1` |
| `main.elf` (converted) | `a28808b7c119bb8ae75624e83068c584dcc47a8687e3247f6fce9faec30fb697` | `72887cc10c5f412526111bf2a8475f96edd4635965f2c0a1007e5b80a8dbb42e` |
| `main.npdm` | `4b9f3798818aaa4d3d85326fc0b29bfe63db93a273bc416bd4b52464ccae9dbb` | `bfb34e1a739bf7778903284183d91c093fc9556a917f03134d34dbd824efff08` |
| `rtld` | `28317605926caa40a5cbee3e3cb290c65783b4d9f8c3697b43ca41ab2866a44d` | the same |
| `sdk` | `50f4d98aee0d9170be6d5d929222dd4b4558cb212a4803ec26b404851b4fbf6e` | the same |
| `subsdk0` | `65840709f2b98dd26a266cdda59ed294ce5f579f02ca078aa0beb7fd73d98273` | the same |

The module ID of `main` is `0effe4af1dec3a7966b934d4a7c3d2bf566a9c62` in 1.0.1 and `78f37bb55d015be3b368ec22af595455f1544dc1` in 1.0.0.

## What the ExeFS contains

| Module | What it is | Part of this project |
|---|---|---|
| `main` | The game, with AngelScript and some SDK libraries linked in | Yes, except the SDK code |
| `subsdk0` | `multimedia.nss`, the SDK's movie library | No |
| `sdk` | `nnSdk.nss`, the SDK itself with the C and C++ libraries | No |
| `rtld` | The loader that links the modules at start-up | No |

### Layout of `main`

| Segment | Offset | Size in 1.0.1 | Size in 1.0.0 |
|---|---|---|---|
| `.text` | 0x0 | 0xac1a80 | 0xac1090 |
| `.rodata` | 0xac2000 | 0x3cf948 | 0x3cf8b0 |
| `.data` | 0xe92000 | 0x8d388 | the same |
| `.bss` | 0xf1f388 | 0x16f8c78 | the same |

- **Functions.** The unwind table (`.eh_frame_hdr`) has 32,728 entries, and `data/functions.csv` has one row for each. 29,636 belong to the game and AngelScript. The other 3,092 are library code, marked `L`, which isn't decompiled.
- **Symbols.** The file is stripped. Of its 870 dynamic symbols only 57 are defined, mostly template code of the SDK and the C++ library; the rest are imported from `nnSdk.nss` and `multimedia.nss`.
- **Class names.** The run-time type information is still there. `python tools/rtti.py` reads 3,330 classes from it into `data/classes.csv`, 2,101 of them with a vtable.
- **Script names.** The game registers its functions, types and variables with AngelScript by name. These declarations gave many functions their names ([NAME_PROVENANCE.md](NAME_PROVENANCE.md)).

## Compiler and flags

| Part | Original | Evidence |
|---|---|---|
| SDK | NintendoSDK 15.3.2 | The library tags in `main`, such as `NintendoWare_Atk-15_3_2-Release` |
| Compiler | Nintendo's build of clang, based on LLVM 13 | `main` names no compiler. AngelScript's source is public, so it was compiled with several versions of clang and compared; 13.0.1 matched far more than 12 or 14. All the game's code now matches with it, with the [differences](#patched-clang-13) below |
| C++ library | libc++ 13 | `std::__1` in the names. The helper `__vector_base<T>::__throw_length_error`, which vectors call when they grow, exists in no other release |
| Script engine | AngelScript 2.35.0, changed by the game | The source path in its assert messages |
| Source folder | `D:/NX/GogoS_New/` | The same path. "GogoS" seems to be the project's internal name |

The flags are in `configure.py`. All files share these:

| Flag | Evidence |
|---|---|
| `-mcpu=cortex-a57` | The order of instructions and the choice of float registers. With a generic CPU almost nothing matches |
| `-O3` | `-O2` and `-Os` match far less |
| `-fPIC` | Globals of other files are reached through the global offset table |
| `-fno-strict-aliasing` | Values are loaded again after a store of an unrelated type |
| `-mno-implicit-float` | Structs are copied and cleared with integer registers |
| `-fno-exceptions` | `main` doesn't import `__cxa_throw`, and libc++'s error helpers call `abort` |
| `-g` | See [Debug information](#debug-information) |

The game's own code adds these to them, or replaces the shared one:

| Flag | Evidence |
|---|---|
| `--target=aarch64-linux-musl` | `main` calls `fmaf`. For the GNU target, which AngelScript uses here, clang writes `fmadd` instead |
| `-std=gnu++17` | `fs::File` uses the element that `emplace_back` of a list returns, which it does only from C++17 on. AngelScript is built as C++14 here, and so is `src/fs/cache_file.cpp`, where the original's `emplace_back` returns nothing |
| `-fsigned-char` | Characters are extended with their sign |
| `-fno-builtin-bcmp` | `main` imports `memcmp` but not `bcmp`, which clang would call when only equality matters. AngelScript has this flag too |
| `-fno-finite-loops` | Loops without any effect are still there. AngelScript's library has this flag too |
| `-flto=thin` | Functions are inlined across files, and in a way that only a second optimisation at the link gives |

AngelScript is built with `-fno-rtti`, because the type information slot of its vtables is empty in `main`.

### Files built differently

| Files | Difference | Reason |
|---|---|---|
| `lib/angelscript/`, `src/as/string.cpp`, most of `src/snd/`, `src/nn/g3d/play_policy.cpp` | No link-time optimisation | Libraries that were linked as finished machine code. The sound library, for example, calls `operator new` where the game's code has it inlined |
| `src/msg/lms*.cpp` | `-O2` | The message library. A loop in its label search isn't doubled, as `-O3` would do |
| `src/wld/curve_editor.cpp` | `-O1` | The loops that copy its tables aren't unrolled |
| Seven files in `src/wld/btl/ui/` (`ARGTEMP_UNITS`) | An option of the patched compiler | See [below](#patched-clang-13) |
| Three files (`NO_DEBUG_INFO`) | No `-g` | Not a finding about the original: their source matches only without it |

### The link

The rest of the game is linked with ThinLTO by `ld.lld` at its default level (`--lto-O2`) into one position-independent file. That file is only used for the comparison and can't be run.

- The order of the files matters. It is written down in `data/link_order.txt`, which also explains the rules. The original's order isn't known.
- `data/lto_symbols.txt` lists symbols that need special treatment at the link, and says why.

### The check of the references

A function can have the original's instructions and still name the wrong variable, because an address is only filled in at the link. `tools/check.py` passes such a function and counts it as unverified. `tools/refcheck.py` then takes the address of each reference from the original's instructions and compares:

- the same variable or table must have the same address in every function that uses it;
- a call must go to the function that has this name in `data/functions.csv`, or to the import of this name;
- tables, vtables, type information, strings and constants must have the original's contents.

`tools/gate.sh` runs both for 1.0.1 and fails when `refcheck.py` finds something that `data/known_reference_issues.csv` doesn't list, or no longer finds something that is listed. With `--version 1.0.0` this part is left out.

It can't see these cases:

- a wrong name for a variable without starting values, when all functions that use it are wrong in the same way or only one uses it;
- two variables that were swapped everywhere;
- a call to library code whose row has no name;
- the second and later differences in one table: only the first one is reported;
- functions that share their name and instructions with another one that our build has only once.

## System headers

Nothing is taken from the computer's own system (`-nostdinc++ -nostdlibinc`). `configure.py` has two sets of headers:

| Set | Used by | Folders, in search order |
|---|---|---|
| `stubs` | The AngelScript library | `tools/stubsys/include` (a few C declarations written by hand), clang's own headers |
| `libcxx` | AngelScript's add-ons and the game | `tools/libcxx`, libc++ 13, clang's own headers, the musl C headers |

libc++, musl and clang's headers are read from Zig 0.9.1, which ships all three. They aren't copied into this repository, apart from the changed files in `tools/libcxx`:

- `__config_site` configures libc++, and `__config` includes it before the real one. It has to come first in the search order. Two settings are visible in `main`: every file has its own copy of libc++'s hidden helpers, and threads use the `pthread` functions.
- `__locale` has the character classes of the SDK's C++ library, which are glibc's and not libc++'s own.
- `__random/uniform_int_distribution.h` keeps one function from being inlined, because the original always calls it.

musl is used because the SDK's C library is based on it: `main` imports `__nnmusl_init_dso`.

The add-ons keep their asserts, as in the original. `-fmacro-prefix-map` gives them the original's source path, and `#line` directives keep their line numbers.

## Patched clang 13

The compiler is clang 13.0.1 from the public LLVM source with two small patches. No tool of the SDK is used. `configure.py` expects it in `compilers/llvm-13-patched/bin/`.

**Why a patch.** Nintendo's compiler differs from the public one in ways that no source code can reproduce. The main one is the trap instruction: public clang writes `brk #1`, and `main` has the word `0xe7ffdefe` in all 33 places, 21 in the game's code and 12 in the SDK's. All that have a name are deleting destructors of abstract classes.

`tools/llvm13/fork-options.patch` adds five options. Each is off by default, and `configure.py` turns on three:

| Option | What it does | Used |
|---|---|---|
| `-aarch64-trap-a32-udf` | Writes the trap as `0xe7ffdefe` | Always |
| `-aarch64-compress-jt-empty-asm` | Lets a function with an empty `asm` keep small jump tables. This is no difference of Nintendo's compiler: it only undoes a side effect of the macros in `include/fake.h` | Always |
| `-clang-argtemp-lifetime=N` | Marks where the life of certain temporary arguments begins, but not where it ends. This decides which of them share a place on the stack | In seven files, with `N` = 9. Why the original differs only there isn't known |
| `-clang-this-attrs=N` | Changes what the compiler may assume about `this` | Never: the original behaves like public clang |
| `-simplifycfg-bonus-liveout` | Restores a branch optimisation of the first 13.0.0 release candidates | Never, for the same reason |

`tools/llvm13/lld-cache.patch` changes only the linker. It makes the ThinLTO cache work together with `--save-temps`, so that a build after a small change is faster. The code stays the same.

**Building it.** Run `tools\llvm13\build.bat` on Windows (in Git Bash `./tools/llvm13/build.bat`) or `bash tools/llvm13/build.sh` on Linux and macOS. [BUILDING.md](BUILDING.md#compiler) lists what they need. Steps that are already done are skipped, so a script can be started again after an error. When a patch has changed since you built the compiler, reset the source first, which undoes the old patch, and run the script again:

```
git -C compilers/llvm-13-src checkout -- clang llvm lld
```

**Using it.** `configure.py` finds it by itself. For experiments:

- `--mllvm <option>` (or `TTYD_MLLVM`) passes a back-end option to both the compiler and the linker. Both need it, because most of the code is generated at the link. `--mllvm-cc` (or `TTYD_MLLVM_CC`) passes one to the compiler only.
- `--compiler <path>` (or `TTYD_COMPILER`) uses another compiler. The unpatched one doesn't know the options above. They are left out for a compiler named `zig`, except the one for the seven files, which then don't compile.

**What isn't different.** Register allocation, instruction scheduling, inlining limits, block placement and the estimates of how often a block runs were compared with many settings changed one at a time. None brought the result closer to the original overall. When a function differs in these, look for the cause in the source, not in the compiler.

## Debug information

`main` contains no debug information, but it was compiled with `-g`. This shows in the code. One step for the Cortex-A57 renames the results of float multiplications, and the notes that `-g` adds about named variables stop it in some places. Without `-g`, or with `-gline-tables-only`, some float registers come out different. [COMPILER.md](COMPILER.md#floating-point) says what this means for the source.

`TTYD_DEBUG_FLAGS` replaces the flag for experiments. The check compares only code, so the debug information in our own files does no harm.

## Units

A unit is one source file of the original. `data/units.csv` divides `.text` into 940 of them, without gaps. Each row has a name, the address range, the number of functions, the evidence and a confidence. It is a reconstruction: the files in `src/` don't follow it everywhere.

This is possible because the linker placed the code of each source file in one piece. The evidence, strongest first:

| Evidence | What it shows |
|---|---|
| Static initialisers | A file's initialiser is the last function the compiler writes for it, so it marks the end |
| AngelScript's object files | Which functions each of them holds, from our own build |
| Shared private objects | Functions that use the same file-local function or variable belong to one file |
| Order of the data | `.data`, `.rodata` and `.bss` follow the order of the files too |
| Change of class or namespace | A likely border where nothing else decides |

**Confidence.** `high` means that both ends are fixed by an initialiser or by AngelScript's object files. `medium` and `low` mean that an end was placed by a change of class or by size, or that the unit may hold several files. 301 units are `high`, 56 `medium` and 583 `low`.

**Names.** A unit is named after the class or namespace with the most code in it: `wld::fld::npc::state::Dead` gives `wld/fld/npc/state/dead`. Script functions are under `script/`, classes without a namespace under `global/`, the library under `AngelScript/`, and a unit without any name is `unknown/<start address>`. The original's file names aren't in `main`, apart from those of AngelScript's add-ons.

`python tools/units.py` writes the table again. A unit whose name in the table is a file of `src/` keeps that name. It needs `orig/v101/main.elf`, the tables of `python tools/setup.py --tables`, and a finished build.

## Drafts

`tools/draft.py` prints what the decompiler Ghidra makes of a function in the original, with the names of `data/functions.csv`. It is a help for reading. The output doesn't compile. Neither the build nor the gate needs it.

**Setup.** Nothing is installed outside `compilers/`.

1. Unpack Ghidra 12.1.4 into `compilers/ghidra/`, and a JDK 21 into `compilers/jdk21/`. Each keeps the folder it is packed in. The script takes the newest Ghidra there that one of the JDKs can run.
2. Run `python tools/draft.py --setup`. It imports and analyses `main`, which takes some minutes. The project is kept in `build/ghidra/`.

| Command | What it does |
|---|---|
| `python tools/draft.py <name or address>` | Prints the draft of a function, or of several. `math::SinDeg`, a mangled name, a part of one and an address all work |
| `python tools/draft.py --all` | Writes every function to `build/drafts/`, to search in them |
| `python tools/draft.py --rename` | Applies all names again. Changed names are applied by themselves at the next call |

### Typed drafts

With `--typed` the drafts also know the classes, structs and enums of `include/`, so they show `this->m_StateMachine` where the plain ones show `*(long *)(this + 0x22f0)`. Setup, after the one above:

```
pip install --target compilers/libclang-13.0.0 libclang==13.0.0
python tools/setup.py --tables
python tools/draft.py --typed --setup
```

This copies the project to `build/ghidra-typed/`. `tools/typelayouts.py` works out the layout of every type with clang 13, and `tools/ghidra/TtydTypes.java` hands them to Ghidra. They are applied again when a header changes.

### What to watch out for

- Return types are guesses, and static member functions are shown with a `this` that they don't have.
- Global variables appear as `PTR_DAT_<address>`, where the address is that of their entry in the global offset table.
- Without types, calls through a vtable show no arguments.
- Vector code is hard to read as a draft. `python tools/disasm.py <mangled name or address>` shows the instructions instead.
