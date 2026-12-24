# Contributing

Contributions are welcome: clearer names and types, comments that explain what code does, documentation, and anything that makes the code easier to read while it still compiles to the original's instructions. Please open an issue in this repository for questions.

In this document "main" is the game's program file, which the build is compared with.

## The full check

Every change must pass the full gate. Run it before you commit:

```sh
bash tools/gate.sh
```

The last line must start with `GATE OK`, and the number after `O` must not be lower than before. Read the line itself, not the exit status. [BUILDING.md](BUILDING.md) explains the setup and the build.

The gate also checks what the matching functions refer to, and the line before the last sums that up. It fails when a function names another variable, table or callee than the original uses there, or when a table's contents or a class's type information differ. The cases that are still open are listed in [data/known_reference_issues.csv](../data/known_reference_issues.csv), each with its reason. That list only gets shorter: correct a new case instead of adding it. When you fix a listed one, delete its line, because the gate also fails when a listed case is gone. `python tools/refcheck.py -f <address>` shows every reference of one function with the original's address.

This applies to every kind of change, including comment-only and header-only edits:

- The game code is optimised as one program when it is linked (ThinLTO). A change in one file can change how a function in another file is inlined, so checking only the function you edited is not enough.
- Moving a function or a global to another file changes who can reach it directly. Files are linked in the order of [data/link_order.txt](../data/link_order.txt), and the first file that has a shared inline function or vtable keeps it. Every file that is linked this way has a line there: a renamed file's line stays where it is, a new file's line goes to the end. The names themselves can matter too, but only for a few functions; the comment in that file says what to do then.
- Line numbers are part of the output where an assert passes them, as in the AngelScript add-ons in `lib/angelscript/add_on/`. Don't add or remove lines there.

Every function of the game matches (`O` in [data/functions.csv](../data/functions.csv)), and none may go back to `U`, which marks one that doesn't. `python tools/quick.py <address>` checks one function in seconds once you have a finished build. It is handy while you work, but it doesn't replace the gate.

`python tools/check_repo.py` checks the documents, the tables and the writing rules below. It needs no game files and also runs on every push and pull request. It counts what is left to clean up and fails when a count rises above the one stored in `tools/check_repo_baseline.json`. Only the totals are compared, so it can't see a new case that replaces an old one. `-v` lists the places. When your change lowers a count, run it with `--update` and commit the new file.

## Code standards

The code is meant to read like the original source. Some older code doesn't follow all of these rules yet; new and edited code should.

- **Struct fields, not offsets.** Write `p->field`, never `*(T*)((u8*)p + 0x1C)`, `((s32*)p)[7]` or an offset macro. If a type is not fully known, define it with the members you can name and padding for the rest. Where the code really needs the enclosing object or a byte offset, use `offsetof` and `sizeof`, never a number.
- **One type per object.** Each class or struct is defined once, in the header of the code that owns it. Don't define a second view of the same object in another file. A `static_assert` on the size or on a member's offset keeps a layout from drifting. `python tools/check_offsets.py` finds offset comments that are wrong.
- **Unnamed bytes** follow one rule. `pad_<hex offset>` (`u8 pad_1c[0x20 - 0x1c];`) is for bytes that no code reads or writes. `reserved_<hex offset>` is for a field that is given a value but that nothing reads. A field that something reads gets a real name. The digits are lower case.
- **Types that fit the use.** Signed or unsigned, width, pointer or integer follow how the code uses a value. `include/types.h` has `s8` to `s64`, `u8` to `u64`, `f32` and `f64`. Use `bool` where the code stores or returns 0 or 1.
- **Typed data.** Tables are arrays of structs, floats are floats, strings are strings, and flags and ids use the enums and named constants that exist. Write a new flag value as `1 << n` or in hexadecimal.
- **Story flags by name.** Saved story values are read and written by the name the game uses (`"GSW_RSH_TIME_ZONE"`).
- **Declarations live in headers.** A function or variable used by more than one file is declared in its owner's header, not again in each `.cpp`.
- **Real contents.** Constant tables must hold the original values. The gate compares them where a matching function uses them, but it can't prove everything: [TOOLCHAIN.md](TOOLCHAIN.md#the-check-of-the-references) says what it doesn't see. Check that against the original yourself.

### Names

- Use the original name where the game shows it: type names (RTTI), the script functions and variables it registers, assert and log messages. Keep such a name as it is, also when it is misspelt or in another style.
- Give fields, locals and parameters real names. No `unk_d8`, `m_00c`, `field_0x10`, `var_x19`, `local_18`, `arg1` or `flag5`.
- Never put an address in a name, a file name included. Describe what the thing is.
- Members of a class are `m_Name`, which is the form the game's own messages show. Simple records (table rows, vectors, script parameters) use plain `camelCase`. Don't mix both in one type. Globals are `g_Name`, file-level and static variables `s_Name`.
- Locals and parameters are `camelCase`. Types are `PascalCase`. Enum values, macros and constants are `UPPER_SNAKE`, enum values with a prefix that names their enum.
- An invented function or global name gets a row in [NAME_PROVENANCE.md](NAME_PROVENANCE.md). For types, members, enum values and file-local helpers, the comment at the declaration gives the evidence.

### Comments

Comments say what the code does and why, for a reader who knows the game and not the original's instructions.

- Every function, table and enum has a description directly above it. Constructors, destructors, operators and one-line accessors whose name says it all can go without. Use a doc block: `/** ... */` for a short one, otherwise `/**`, ` * ` lines and ` */`. Keep lines to about 110 characters. Many older descriptions still use `//` lines. Notes inside bodies and on members use `//`.
- `Guess:` starts a description that is inferred and not confirmed by the code. `Unknown:` starts one that says what is not known, followed by what is.
- `// BUG:` marks a bug of the original game, at the line, and says what goes wrong. List it in [KNOWN_GAME_BUGS.md](KNOWN_GAME_BUGS.md) too. First make sure that the bug is not in a type or declaration written here.
- No `TODO` or `FIXME`: fix it, or write `Unknown:` with what is known.
- Leave out addresses, match counts and the history of the work. Why a line needs an odd form belongs in a `FAKE:` comment.
- Copied library code that had to be changed carries a `// TTYD:` comment (see [Library code](#library-code)).

### Formatting

Code follows the repository's `.clang-format`, used with clang-format 23. The settings set no line length: break long lines by hand, at about 120 columns, and leave wide data tables as they are laid out. Source files are UTF-8 with LF line endings and hold no control bytes: write `'\0'`, not the byte itself.

## Fakes

Sometimes the natural C++ does not produce the original instructions, and a small behaviour-identical trick does: an extra temporary, a no-op cast, a particular declaration order, an attribute. These are allowed, as long as:

1. the behaviour is identical: a fake never changes what the code does and never uses a value that was not set. The one exception is an argument that the called function ignores and that the original leaves unset too; the comment has to say so;
2. it is marked at the site with a `// FAKE:` comment that says what the trick does, in words that stand on their own;
3. it has a row in [FAKES.md](FAKES.md) (file, function, what the trick is, the natural forms that were tried).

[FAKES.md](FAKES.md#what-is-not-a-fake) says what counts as a fake, what doesn't, and which constructs are kept as possibly original. Replacing a fake with natural C++ that still matches is always welcome; then delete its comment and its row.

**No assembly.** The code stays C++. The only assembly with instructions is what the original also has in assembly, such as AngelScript's `as_callfunc_arm64_gcc.S`.

**The exception is an empty `asm`,** which adds no instruction and only holds the optimiser back. It is a fake like any other and is written only through a macro of [include/fake.h](../include/fake.h) (`FAKE_BARRIER()`, `FAKE_VALUE(x)` and others), never directly. That way `python configure.py --no-matching` turns all of them off for other compilers and processors. A new form needs a new macro there and a row in the macro table of FAKES.md.

**Never bind a variable to a register** (`register f32 x asm("s12")`).

## Layout of the game code

- **Files.** The original has no file names for game code, so the files and their grouping are this project's. Each namespace area has a directory: `src/<area>/<file>.cpp` with its declarations in `include/<area>/<file>.h`. Nested namespaces nest the directories (`wld::fld` is in `src/wld/fld/`). A file is named after what it holds. Headers use `#pragma once`.
- **Namespaces** follow the evidence in the game: type and lambda names first, then the script registration (`math::SinDeg` is registered in the script namespace `math`). A native that shares its script name with another function is often a thin wrapper; the callee keeps its own name (see `math::intplGetValue`).
- **Globals** are defined in the `.cpp` that owns them, with their real type, and declared `extern` in its header. A global is reached directly from its own file and through a table (the GOT) from the others, so define each one in the file that the original's accesses point to. A line marked `direct` in `data/lto_symbols.txt` stands in for one that the source only declares.
- **Script constants** registered by address (`const as_s32 math::MOVE_TYPE_LINEAR`) have to stay variables, because the registration needs their address.
- **SDK code** that exists only inlined in the game, such as the `nn::util` estimates, is rebuilt as inline functions in `include/nn/`.
- **Versions.** The target is 1.0.1. The few places where 1.0.0 differs are chosen with `TTYD_VERSION` (`include/version.h`).

Which source form gives which instructions is explained in [COMPILER.md](COMPILER.md).

## Library code

`lib/angelscript` starts from the stock 2.35.0 release. The game's build changed it, so changes that make it match are allowed. Mark each with a `// TTYD:` comment: the zlib licence asks for altered versions to be plainly marked. Other third-party code and its licences are listed in [THIRD_PARTY.md](THIRD_PARTY.md).

## Commit messages

One line that says what changed, in the imperative or as a short statement, in about 72 characters. A leading area (`battle:`, `gfx:`, `docs:`) helps when the change sits in one place. For example:

```
battle: name the status fields of BTLUNIT
gfx: one definition for the shadow parameters
fakes: a plain loop replaces the spare copy in winScrollBar
docs: say which game version the build needs
```

Add a body when the reason is not obvious. Keep each commit to one topic, and make sure that every commit passes the full gate on its own. Leave addresses, match counts and working notes out of the title.

Never commit game files, keys or anything extracted from the game (`orig/` is ignored for that reason).
