# How the compiler turns source into instructions

This is a guide for someone who changes a function and finds that it no longer matches. It explains, by subject, how
clang 13 with ThinLTO gets from the C++ here to the instructions of the original, and which source form steers which
decision. Examples from the code are named by file and function.

How the compiler and its flags were found is in [TOOLCHAIN.md](TOOLCHAIN.md). What may be done to the code and what
counts as a fake is in [CONTRIBUTING.md](CONTRIBUTING.md) and [FAKES.md](FAKES.md).

In this document "the original" is the game's program file, which comments in the code call "main".

## Where to start

1. Check the function: `python tools/quick.py <address>`. It needs one finished build (`ninja`). It compiles one file, runs the real link step for it and
   prints the differences in seconds. `--src <file>` tries a variant without touching the source.
2. Put the differences right in this order, because each one causes the later ones:
   1. the calls: the same callees, the same number of times, in the same order;
   2. the size of the stack frame and the saved registers;
   3. the shape: loops, branches, order of the blocks;
   4. the order of loads and stores;
   5. the registers.
3. Before trying odd forms, look for a wrong type, a wrong declaration or an existing function that does the same work.
   These explain more differences than anything the compiler does by itself.
4. Run the full gate at the end. A change in one file can change functions in other files, and `quick.py` doesn't see
   those.

A difference in registers or in order nearly always has a cause earlier on: the compiler was given other input. The
register allocator and the schedulers here behave like those of stock LLVM 13, so don't look for a compiler setting.

Several edits do nothing in most cases, and can be skipped at first: swapping `a * b` for `b * a`, splitting a
declaration from its first assignment, adding braces, and writing `&&` as nested `if`s. What does change the output is a
value read into a local at another point, and the order of loads and stores.

## What differs, and what to try

| What differs | What to try | Section |
|---|---|---|
| A call is missing or extra | Is the helper `inline`, `static`, used once, or in another file? | [Inlining](#inlining-and-importing) |
| A call that the original inlines stays a call deep inside nested tests | Move the block into a helper | [Inlining](#inlining-and-importing) |
| `adrp` + `ldr` (GOT) against `adrp` + `add` | Which file defines the symbol, and who else emits it | [Files](#what-lives-in-which-file) |
| A load comes too late or too early | Read the value into a local where the original loads it | [Loads](#loads) |
| A value is loaded again, or kept where the original loads it again | A local, or a read at each use | [Loads](#loads) |
| One block of zero stores against several | A non-zero store, a call or the end of a scope between them | [Stores](#stores-zeroing-and-copies) |
| 8-byte copies against float or vector copies | Copy the struct as a whole, or field by field | [Stores](#stores-zeroing-and-copies) |
| A loop is unrolled on one side only | Where the function called in the body is defined | [Loops](#loops) |
| A loop counts down on one side and up on the other | An unsigned counter, or a guard before the loop | [Loops](#loops) |
| `ldr q` and lane moves against several `ldr s` | Read the vector into one local | [Vectors](#vectors) |
| `csel` against a branch | An early return, or a small helper with a `return` for each case | [Branches](#branches-selects-and-block-order) |
| `cmp #1; b.lt` against `cmp #0; b.le` | The order of the blocks in the source | [Branches](#branches-selects-and-block-order) |
| The tests of a `switch` or `if` chain are in another order | The order of the cases in the source | [Branches](#branches-selects-and-block-order) |
| `ccmp` against two branches | Test both members in a helper that takes a reference | [Branches](#branches-selects-and-block-order) |
| `tbz #0` against `cbz` on a `bool` | Write the test the other way round | [Branches](#branches-selects-and-block-order) |
| `bl` and `ret` against a closing `b` | Move the local whose address is passed on out of the function | [Tail calls](#tail-calls) |
| The frame is too small or too large | By-value arguments, scopes, helpers | [Stack frame](#stack-frame) |
| Only registers differ | The order in which values are first computed, and how long they live | [Registers](#register-allocation) |
| Only the order of instructions differs | The order of the statements that feed them | [Order](#instruction-order) |
| The operands of an `fmul`, `fadd`, `and` or `orr` are swapped | Which operand is loaded first | [Order](#instruction-order) |
| `fmul` or `fadd` with another destination register | Which intermediate results have a name | [Floating point](#floating-point) |
| `$_4` against `$_6` in a symbol name | The order and number of the lambdas in the file | [Lambdas](#lambdas-and-stdfunction) |

## The two stages of the build

Knowing at which stage something happens explains most of the rules below.

1. **The compile.** Each file is compiled on its own to LLVM's intermediate code with `-O3 -flto=thin`. Functions of the
   same file and inline functions from headers are inlined here. Functions of other files are plain calls that may read
   and write anything.
2. **The link.** The linker takes over small functions from other files ("importing"), and optimises and generates code
   once more, one file at a time, at level 2.

Three consequences:

- **Something inlined at the link leaves traces.** The code around it was already optimised while it was still a call:
  values were reloaded after it, loops around it were unrolled, tail calls were decided. If the original looks like
  that, the function lives in another file.
- **Each file is still separate at the link.** Its own globals are reached directly and those of others through a table.
- **An unchanged function can change** because a function in another file grew, moved or lost its last other user.

Flags that show in the code (all are in `configure.py`):

| Flag | Effect |
|---|---|
| `-fno-strict-aliasing` | A store through any pointer may change any memory whose address is known elsewhere, whatever the types |
| `-mno-implicit-float` | Inline zeroing and copying uses 8-byte integer registers, not vector registers |
| `-mcpu=cortex-a57` | The scheduling model, and a pass that renames float registers |
| `-g` | Changes float registers; see [Floating point](#floating-point) |
| `-fno-finite-loops` | Loops without any effect are kept |
| `-fno-exceptions` | No clean-up code for exceptions |
| `--target=aarch64-linux-musl` | `std::fma` is a call of `fmaf`, not an `fmadd` instruction |
| `-fno-builtin-bcmp` | A `memcmp` that is only tested for equality stays a `memcmp` |

Not every file is built like this. AngelScript, `src/as/string.cpp` and most of the sound library in `src/snd/` are
compiled straight to machine code: nothing of theirs is inlined into other files and nothing of others into theirs. The
message library (`src/msg/lms*.cpp`) is built at `-O2`. The list with the reasons is in
[TOOLCHAIN.md](TOOLCHAIN.md#files-built-differently).

## Inlining and importing

**Cost and threshold.** A call is inlined when the estimated cost of the body is below a threshold. In the compile it is
250, or 325 when the function is marked `inline`; at the link 225, or 325 with `inline`. A body inside a class doesn't
count as marked. So a function that is just too large may need the word `inline`, as `math::TanRad` in
`src/math/math.cpp`.

**Rarely reached calls.** A call that is reached less than about 2 % as often as the function's start gets a threshold
of only 45. Each test on the way halves the estimate, so a call behind six tests is there. In
`as::Variable::setVariable` (`src/msg/message.cpp`) the later calls of the `else if` chain stay calls for this reason; a
`switch` would give every case the same share and inline more.

**Moving a block into a helper resets that count.** Inside the helper the block starts from the beginning again.
`DrawHealIcons` in `src/wld/btl/ui/ui_genki.cpp` holds a chain of string comparisons which, written in `UIGenki::draw`,
stop being inlined one test too early.

**A single use is nearly always inlined.** A `static` function, a lambda or a template with only one call in the file is
inlined at nearly any size. To keep such a call, the file needs a second one. `CollisionStep::checkPair`
(`src/collision/hit/collision_step.cpp`) calls `push_back` once in each arm; the compiler merges the two calls after it
has decided not to inline them:

```cpp
if (position) {
    ...
    m_Results.push_back(pair);
} else {
    ...
    m_Results.push_back(pair);
}
```

**The limit for importing.** The linker takes over a function from another file only if it has at most 100 intermediate
instructions after its own compile, and fewer for functions that are reached through another imported one. Above the
limit it is an unknown call: callers assume that it changes memory, and load their values again after it.

**Arguments that are not used.** If a `static` function ignores a parameter, the argument disappears from the calls. The
same happens at the link to a function that nothing outside needs. When the original still passes the argument, the
function was visible to others. A line `extern <name>` in `data/lto_symbols.txt` keeps a function whole and a line
`local <name>` allows the change; the head of that file explains both.

**References become values.** A `static` function that only reads a `const T&` receives the loaded value instead, and
the load moves to the call. In `ClosestPointOnBox` (`src/collision/shape/geometry.cpp`) the order of the parameters
therefore decides which argument is loaded first.

## What lives in which file

**Direct or through the table.** The file that defines a global reaches it directly (`adrp` + `add`). Every other file
goes through the global offset table, the GOT (`adrp` + `ldr`). So the original's code tells which file a global belongs
to. A difference here is fixed by moving the definition, not by changing the statement.

**Hidden symbols are always direct.** `__attribute__((visibility("hidden")))` on the declaration makes every file reach
it directly, and the definition must be hidden too. `g_StartupDataInstance` in `src/gfx/memory_pool_set.cpp` is an
example.

**Shared definitions.** An inline function's `static`, a template's `static` member or a vtable without an owner can be
emitted by several files. The first file in `data/link_order.txt` keeps its copy. If a later file holds a copy too, even
the keeper goes through the table. That is why the order of the link matters, and why some files stand at the top of
that list with a reason.

**Vtables.** A class's vtable is emitted in the file that defines its first virtual function that is not inline. An
inline constructor in a header makes the files that use it emit copies, and then the owner reaches its own vtable
through the table. Define the constructor in the `.cpp` when the original is direct:
`gfx::RenderObj::RenderObj(Manager&)` in `src/gfx/render_obj.cpp`.

**Templates.** `template class X<T>;` puts a template's functions and vtable into a chosen file, and
`extern template class X<T>;` in the header keeps them out of the others. `msg::Handle<msg::Message>` in
`include/msg/message.h` is declared this way.

**A helper's place decides when it is inlined.** This is the strongest lever of all. In the same file it is inlined
before the surrounding code is optimised, in another file after it:

- `data::ClearWeaponFields` (`src/wld/btl/data/data.cpp`) clears a weapon for `AudienceWork::clear`. As a call it ends a
  run of zero stores in the compile; inlined at the link it leaves no trace of a call.
- `wld::btl::IsUnitDead` owns two output variables, so that its callers in `src/script/btl/stage.cpp` keep their closing
  tail calls.
- `GetAfterReflectionCategory` (`src/gfx/scene_obj.cpp`) compares strings; its callers load the literals from memory,
  because the comparison was not yet visible to them in the compile.

A function with external linkage in the *same* file behaves alike if it is too large to be inlined in the compile and
has only one caller: the link makes it private and then inlines it. See `PlayFootstep` in `src/wld/btl/unit/model.cpp`.

## Loads

**A load happens where the source reads the value.** Loads keep their order among each other in most cases, and a load
does not move above an earlier store or call that could change it. The most successful edit by far is a new local at the
point where the original loads. In `getParamValue` (`src/wld/cam/road_camera.cpp`):

```cpp
f32 next = values[(i + 1) << 1];   // read before t is reduced
t -= static_cast<f32>(i);
return (1.0f - t) * value + t * next;
```

`QuadraticEaseInOut` in `src/math/bezier_curve.cpp` copies both parameters into locals first, for the same reason.

**The right side comes first.** In C++17 `a->x = b->y` evaluates `b->y` before `a`. A call `obj->f(arg)` evaluates `obj`
before `arg`. To turn either order round, read one of them into a local first.

**Array and index.** `v[i]` where both are members loads one after the other, and a local fixes which is first.
`ModelCtrl::hasAnime` (`src/wld/chr/pera_calculator.cpp`) takes the array first:

```cpp
base::ModelUnit* const* objs = model->m_Objs.data();
return objs[model->m_CurrentObj]->obj->m_AnimSet->hasAnime(name);
```

**Arguments with a call among them.** If the last argument of a call is itself a call, members read in the arguments
before it were loaded before it. When the original loads them after it, the inner call stood in a statement of its own.
In `src/as/context.cpp`:

```cpp
s32 core = nn::os::GetCurrentCoreNumber() + 1;
nn::os::CreateThread(m_BuildThread, BuildThread, this, m_BuildStack, 0x10000, 0x1d, core);
```

**Reloading.** After a call, a global or a member has to be loaded again if the source reads it again; a local is kept
in a register. In a loop, read the global again in the source at the place where the original does. `EnemiesDoneActing`
in `src/script/btl/stage.cpp` writes `wp = g_BattleWork;` directly after the call for that reason.

**Captures and stores.** A lambda's captures are memory. A capture that is read after a store is loaded again, because
the store might have changed it. An inline setter that takes the values reads all of them first, as
`setDistFogRange(begin, end)` in `include/gfx/exponential_fog.h` does for `DistFogBeginEnd` (`src/script/gfx.cpp`).

**`operator delete` loads the heap first.** The game's version (`src/mem/new.cpp`) reads `mem::g_Manager` before it
tests the pointer for null. It is inlined nearly everywhere, so this shows in most destructors.

## Stores, zeroing and copies

**Zero stores are collected.** The compiler looks through a run of stores of the same byte value and turns neighbouring
ones into one block, placed at the *end* of the run. A run becomes a block from four stores or 16 bytes on. The search
ends at

- a store of another value,
- a load or call that may touch the memory,
- the end of a local variable's lifetime.

So the source order inside the run doesn't matter, but what stands between two runs does. `StopJump` in
`src/wld/fld/party/party.cpp` closes the scope of a local to separate the first zero from the rest:

```cpp
{
    chr::HitObj hitObj(*party->m_HitObj);
    party->m_Jump.step = 0;
}
std::memset(party->m_Jump.params, 0, sizeof(party->m_Jump.params));
```

**Zeroing in a loop** is turned into one block too, if nothing else in the loop can touch the memory. `StartList` in
`src/wld/btl/ui/ui_command_list.cpp` also reads a table; because that table is neither `const` nor `static`, it might
overlap the list, and the stores stay single.

**`T()` and `T`.** `new T()` clears the whole object first, including padding, when the class has no constructor of its
own. `new T` doesn't. A default member initialiser keeps the clearing; a constructor written by hand loses it.
`snd::evt::Trigger`'s `ActionNode` (`include/snd/evt/trigger.h`) uses `ActionNode* m_Next = nullptr;` for this.

**Other stores keep the order of the source,** apart from what the scheduler does within a few instructions. Stores to
different fields can still swap when one of them waits for its value. Compute that value earlier, or later, rather than
permuting the stores.

**Whole structs and fields.** `a = b` on a simple struct, or `memcpy`, copies 8 bytes at a time through integer
registers. Copying field by field loads and stores each one with its own type. `OverWriteColorComponent::calc`
(`src/gfx/over_write_color_component.cpp`) copies two floats of a colour with `memcpy` and the other two one by one.

**A store in both arms of an `if`** is moved behind it and done once, with a selected value. To keep two, the arms have
to differ. To get one store that only some paths reach, write it once and jump past it, as `Dash::enter`
(`src/wld/fld/party/state/dash.cpp`) and `OpenTelop` (`src/script/ui/model.cpp`) do:

```cpp
        if (!(party->m_StyleFlags & chr::STYLE_SLIT_MODE)) {
            goto done;
        }
        ...
    party->m_BaseSpeed = slow;
done:
```

## Loops

**Unrolling is decided by size, before the link.** A small loop with a known number of rounds is unrolled in the
compile. A call to a function of another file counts as small, so the loop is unrolled and the calls are inlined
afterwards. With the same function inline in the header the body is too large and the loop stays. `GlowFilter::onEvent`
(`src/gfx/glow_filter.cpp`) relies on `TextureSet::resize` being in another file.

**Returning from an unrolled loop.** Tests written out one below the other each keep their own `return`. The same tests
in a loop share one. See `StartupData::IsLoaded` in `src/gfx/memory_pool_set.cpp`.

**Counting down.** The compiler prefers to count up to the end value when it can work out the number of rounds. With a
signed counter it can; an unsigned one that is tested as signed hides it, and the loop counts down as written. From
`as::Script::isLoaded` (`src/as/script.cpp`):

```cpp
for (u32 n = m_ImportCount, i = 0; (s32)n > 0; n--, i++) {
```

**Width of the counter.** An `s32` counter that indexes an array is extended to 64 bits, usually once before the loop.
An `s64` bound (`s64 num = ...;`) puts that extension at the point of the declaration; `chorogun_approach_target` in
`src/script/btl/unit/enemy.cpp` does so.

**A search that sets a flag.** `found = true; break;` in a plain `for` can turn into the test `i < num`, carried round
the loop. A guard before the loop keeps the flag as a constant in each path. The same function:

```cpp
if (num > 0) {
    s64 i = 0;
    do {
        ...
            moving = true;
            break;
    } while (++i < num);
}
```

**A test on something that doesn't change in the loop** is moved out, and the loop is doubled ("unswitching"). When an
inlined helper tests a parameter, this happens inside the helper before it is inlined and mixes up the order of the
blocks. Make the parameter a template argument: `StepMarioCursor<kDir>` in `src/ui/hud/win_mario.cpp`.

**Where the waiting code stands.** The first statements of a loop come first in the block order.
`as::Manager::waitForBuilds` (`src/as/context.cpp`) puts the sleep at the top of a `do` loop behind `if (building)`, not
at the end of a `for (;;)`.

**Pragmas** such as `#pragma clang loop unroll(disable)` are used where the loop's own form gives no explanation, for
instance in `src/gfx/post/tonemap.cpp`.

## Vectors

**`math::Vec3` is four lanes wide.** Its `operator=` copies x, y and z and clears the fourth lane. Copying the member
`_v` moves all four at once and clears nothing. Which one the original used shows in a `mov v.s[3], wzr`.

**One vector load or three float loads.** Reading several components of a vector in memory becomes separate float loads,
unless the vector was read as a whole first and something stands between that load and the reads. The macro
`FAKE_KEEP_VECTOR` is that something; see `Quat::ToEulerianAngle` in `src/math/quat.cpp`.

## Branches, selects and block order

**Selects.** A cheap `if`/`else`, a `?:` and "set, then overwrite if" all become the same `csel`. To keep a branch, one
of these must hold:

- an arm does something that can't be done in advance: a call, a store, or a load that might fail;
- the condition compares floats, and only one arm sets the value;
- the function returns in the arm;
- the branch has a hint. `SetRenderTargets` in `src/gfx/util/texture.cpp` has one, which also decides the order of the
  operands in the `csel` that a later step makes of it.

**A helper keeps its shape a little longer.** A choice inside a small inline function becomes a select only after the
function is inlined, and then stands in another block. `SkillRowPlace` in `src/ui/hud/win_mario.cpp` is used for that.

**Which way a branch is written.** The compiler turns a branch round when its true side is the next block in source
order. The constant tells what happened: `x < 1` stays `cmp #1; b.lt`, and turned round it is `cmp #0; b.le`. So compare
the constants, and then change which block follows: swap the arms, or write `if (!(a >= b))` for `if (a < b)`.

**Ask the opposite question.** If a found case should stand at the end of the function and not in the middle, let the
helper return the opposite. `AllEnemiesActed` in `src/script/btl/stage.cpp` returns `i >= UNIT_MAX`; a function that
returned "one is left" would put the blocks the other way.

**`tbz` and `cbz` on a `bool`.** Both test the same thing. Which one comes out depends on the direction of the test.
`GetStopName` in `src/script/player.cpp` returns the empty string first:

```cpp
if (!is_stop) {
    return as::string("");
}
return name;
```

**Order of the tests in a chain.** Equality tests on one value become a `switch`, whether written as `if` or `switch`.
Up to three cases are tested one by one, and the case whose code comes next goes last. In practice the case written
first is tested last: `EasingParam::Clear` (`src/math/bezier.cpp`) asks for 1, 2, 3 and the code tests 3, 2, 1.
`Player::isJabaraGrabAll` (`src/wld/fld/player/player.cpp`) is another case. With more cases a jump table or a bit mask
appears.

**`ccmp`.** Two members are tested together only if both may be loaded in advance. A reference parameter promises that
the object exists, a pointer doesn't. So the test goes into a helper, as `IsOwnerActive` in
`src/collision/hit/shape_hit.cpp`:

```cpp
static inline bool IsOwnerActive(const object::ObjRoot& obj) { return obj.m_Enabled && obj.m_Active; }
```

**Likely and unlikely blocks.** The compiler estimates how often each block runs: a pointer is probably not null, an
integer probably not zero, a loop probably goes on. The estimate decides the order of blocks, what is inlined and which
value keeps its register. An extra `if` around a block changes all three.

**Equal endings are merged.** Two paths that end in the same instructions share them if that saves enough. A `return` in
each path often leads to separate endings, `goto` to one shared one.

## Tail calls

A call at the very end of a function becomes a jump (`b`) unless an earlier call received the address of a local
variable that it might have kept. This is decided in the compile, where any function of another file might keep it.

If the original ends in a jump although such a local exists, that local belonged to a function that was inlined only at
the link. Put the code that owns it into a function in another file, or into a large function with external linkage in
the same file. The closing call must stay outside: a call that isn't a jump inside the helper won't be one after
inlining.

- `wld::fld::item::EnterStayEffect` (`src/wld/fld/item/item.cpp`) for `SetStayEffect` in `src/script/item.cpp`
- `RequestMarioTexture` for the lambda in `SetBadgeColor` (`src/wld/chr/color.cpp`)
- `SelectVirtualShader` in `src/gfx/virtual_render_component.cpp`, with one caller in the same file

The reverse also happens: ours jumps and the original doesn't. Then something follows the call, such as a store in the
destructor of a base class, or a local does escape in the original.

## Stack frame

**Order.** Locals lie in the order of their declaration, the first one highest (nearest `x29`). The locals of an inlined
function come above all locals of the function it is inlined into. If two objects are swapped but the stores are in the
right order, one of them belongs in a helper.

**Sharing.** Two objects share a place when both have a known lifetime and the lifetimes don't overlap. The end of a
`{ }` block ends a lifetime. Without a known lifetime are, in clang 13:

- an argument passed by value whose class has its own copy constructor or destructor, such as `snd::Fade`, or a
  `math::Vec3`;
- a local that a `goto` or `case` jumps past, such as `message` in `SetBadgeColor` (`src/wld/chr/color.cpp`).

Seven files in `src/wld/btl/ui/` are an exception (`ARGTEMP_UNITS` in `configure.py`). There such arguments get a start of
their lifetime but no end, through an option of the patched compiler.

**One place for each call.** If the original has a separate place for each of several `snd::Fade` arguments, the calls
are written out in the function. If they share one, the calls went through an inline helper, which gives everything in
it a lifetime, or the parameter is a `const&`. `IsInTraceArea` and `IsInView` in `src/wld/fld/npc/manager.cpp` make
their copies share a place in this way. `RunCopy` in `src/fade/fade.cpp` takes its vector by value, so that each call
keeps its own.

**An unused `x28`.** From about 256 bytes on, the function saves one more register than it needs. If all are in use, it
reserves 8 bytes at the top of the frame instead. So a missing `x28` means that the frame is too small, not that a value
is missing. A gap at `sp` is alignment.

## Register allocation

**The order of allocation.** Values that must be in a certain register (arguments, results) come first, then values that
live across several blocks, the longest first, then values within one block in the order of the code. Each takes the
first free register: `x8` to `x18`, then `x0` to `x7`, and `x19` to `x28` for a value that lives across a call; `v0` to
`v7`, `v16` to `v31`, then `v8` to `v15`.

From this follows what the source can do:

- **Two swapped registers within a block:** compute the values in the other order. The final order of the instructions
  may hide this, because they are sorted again afterwards.
- **Two swapped registers across calls:** make one value live longer or shorter. A few instructions are enough: move its
  first computation or its last use past another statement.
- **One register too many:** a value is kept across a call that the original loads again. Read the member again instead
  of keeping a local, or the other way round.
- **Equal length:** the value defined first wins. For variables that are set on several paths, the order of declaration
  counts.

**When there aren't enough registers,** the value with the lowest weight goes to the stack: the number of uses, each
multiplied by how often its block runs, divided by the length of its life. In large functions such decisions can hang on
a small difference, and an edit far away can flip them. Look for a wrong block frequency (a missing test, a helper
boundary) before moving statements.

**Members in a destructor.** An array of members is destroyed from one kept base address, separate members each from
their own. `GaussianFilter` (`include/gfx/gaussian_filter.h`) has `m_Phase0`, `m_Phase1` and `m_Phase2` and not an array
for that reason.

## Instruction order

**The scheduler starts from the source order.** Within a block, instructions keep the order of the statements unless
waiting for a result makes another order better. When only the order differs, find the first pair that is swapped and
look at what feeds it.

**Constants come with their first use.** A constant or a select is placed where the first statement that needs it
stands. `OverWriteColorComponent::calc` (`src/gfx/over_write_color_component.cpp`) makes the comparison early and the
choice late:

```cpp
bool opaque = m_BlendType == BLEND_TYPE_OPAQUE;
f32 emissionAlpha = m_EmissionAlpha;
f32 usesAlpha = opaque ? 0.0f : 1.0f;
```

**Operands of `+` and `*`.** The compiler sorts them, so `a * b` and `b * a` are mostly the same. For floats the operand
that was loaded or computed earlier goes to the left. To swap them, change the order of the loads.

**Operands of `&&` and `||`.** `a & b` on two `bool`s is sorted as well, `a && b` on values that are already computed
isn't. If the order matters, combine them in a helper that takes them by value: `AllOf` in `src/script/hit.cpp`, or
`IsFindStopped` in `src/wld/fld/npc/manager.cpp`, which reads both flags through a reference.

**A `bool` parameter** is reduced to its lowest bit (`and w, w, #1`) where it is first used, or at the start of the
function if it is used in several blocks. Passed to an inline setter, that moves to the setter's place: `SetPeraFlag` in
`src/wld/chr/pera_calculator.cpp`.

**Arguments at the start of the function** are copied in reverse order of the parameters. If only these copies differ,
check the order of the parameters. Integers and floats are counted separately, so a wrong order between them doesn't
show at the call.

## Constants, literals and tables

**`const` tables are read by the compiler.** Entries of a `static const` table, or of a `static` table that nobody
writes, are folded into the code. If the original loads them, the table is writable or visible from outside. The rules
table `s_Rules` in `src/script/tou_main.cpp` is neither `static` nor `const`, because the original compares its entries
one by one.

**A `switch` that only picks a constant** becomes a table that the compiler builds itself. It differs from an array
written by hand: the index is extended with its sign (`sxtw`), and the default is a branch around it. See the
`switch (codeLook)` in `src/script/nannpc.cpp`.

**Tables of pointers** in the compiler's own tables hold 32-bit distances (`ldrsw` and `add`). Such a table with a
second user in the file keeps full pointers.

**When a function returns constants,** a test on its result can be folded into its `switch`. `Element::getBlendRank`
(`src/gfx/element.cpp`) returns `m_BlendType == 1 ? 1 : 2` for one group, so that the rank stays a value and the table
remains.

**Equal literals** are one object within a file. If the original has the address of `""` twice, the two came from
different files: `GetPartAnimNameOf` is defined in `src/ui/ui.cpp` for `src/ui/hud/select_window.cpp`.

**Lengths of literals.** `s == "text"` compares with a length that becomes a constant only after some steps. With
`"text"sv` it is constant from the start, and equal lengths are tested once. `src/wld/fld/mobj/mobj.cpp` uses this for
its model names.

## Lambdas and std::function

**Numbers.** Lambdas without a name are numbered `$_0`, `$_1` and so on within a file, and the number is part of the
symbol. A new lambda renumbers those after it, also one that is fully inlined. Use a named `static inline` function for
a new helper, and put a new lambda below the others.

**The order of the numbers** isn't always the order in the file. A lambda passed to a function template whose return
type is deduced gets its number while the file is parsed, one that is converted to `std::function` only when its
function is compiled. `element::MakeFilter` in `include/gfx/element.h` moves lambdas into the first group.

**`std::function` parameters.** By value, each call needs its own place on the stack. With `const std::function<...>&`
they share one.

**Empty functions.** After a call with an empty `std::function` the compiler tests whether it has to be destroyed,
unless it can see that the callee leaves it alone. An overload in the callee's file that makes the empty function itself
removes the test: `TextureSet::initialize` in `src/gfx/uniform_buffer.cpp` has three versions.

## Strings and containers

**Assigning a C string.** `s = p` calls `assign(const char*)`. `s = std::string_view(p)` calls
`assign(const char*, size_t)` with an inlined `strlen`. `SetIgnoreDokanName` in `src/script/gmap.cpp` is of the second
kind.

**Empty strings.** `std::string s;` clears 24 bytes, `std::string s("");` writes only two (`strh wzr`). For the elements
of a vector the same holds for `emplace_back()` and `emplace_back("")`; see
`src/wld/fld/maplink/ctrl/link_bero_door.cpp`.

**`push_back` and `emplace_back`.** `push_back` of a named object tests `end != capacity` (`b.eq`), `emplace_back` tests
`end < capacity` (`b.hs`).

**One construction or two.** `x = c ? a : b;` builds one string from a chosen pointer. `if (c) x = a; else x = b;`
builds it in both arms, and the common end is merged later: `NotificationNews::setMessage` in
`src/ui/hud/notification.cpp`.

**`as::string`** is the script engine's string class. Its own functions are never inlined into game code, those of its
base class `std::string` can be.

## Constructors and destructors

**Initialiser list or body.** Members in the initialiser list are set in the order of their declaration, before anything
in the body. Statements in the body come in their own order. Moving a member from one to the other is the usual way to
split or join runs of zero stores.

**A destructor stores its own vtable pointer first,** if a later step could notice. If the class has nothing of its own
to destroy and the body is empty, the store disappears. A member with a destructor keeps it.

**Work after the members are destroyed** belongs to the destructor of a member or a base class, never to the body.

**Stores before `delete`.** What a destructor writes into the object just before the global `operator delete` is
dropped. With an `operator delete` in the class it stays: `sys::proc::Proc` in `include/sys/proc/proc.h`.

**Abstract classes.** The deleting destructor of an abstract class is a single trap word, `0xe7ffdefe`. The patched
compiler writes it by itself. If a real destructor comes out instead, the class isn't abstract here: a pure virtual
function of its base is declared in it that the original leaves out.

## Floating point

**Library functions.**

| Source | Instructions |
|---|---|
| `std::fmin`, `std::fmax` | `fminnm`, `fmaxnm` |
| `std::min`, `std::max` | `fcmp` and `fcsel` |
| `std::sqrt` | `fsqrt`, and a call of `sqrtf` for a result that is not a number |
| `x <= 0.0f` against `!(x > 0.0f)` | other condition codes, because they differ when `x` is not a number |

The clamp `std::fmin(std::fmax(x, 0.0f), last)` in `src/collision/hit/collision_step.cpp` is the first kind.

**Names change registers.** The game was built with debug information, and so is this code. It leaves nothing in the
program, but a pass for the Cortex-A57 that renames the results of multiplications takes a named local for a use of the
value. So it matters whether a product has a name. `Random` in `src/snd/param.cpp` names both of its products. The
polynomials in `include/nn/util/util_MathEst.h` name none:

```cpp
y = x2 * y - detail::SinCoefficients[2];
y = x2 * y + detail::SinCoefficients[3];
```

If float registers differ after an `fmul` and nothing else does, name the product, or write it inside the next
expression.

**The scope counts too.** A load that is moved into an inlined function's code from outside has a similar effect.
`AtanPolySub` in the same header therefore reads its constant itself instead of getting the value from the caller.

## When no plain form works

The macros of `include/fake.h` hold the optimiser back in one place without adding an instruction. They are the last
resort, and each use needs a comment and a row in [FAKES.md](FAKES.md). Always use the macros: public clang gives every
`switch` table of a function with an `asm` statement 4-byte entries, and an option of the patched compiler prevents that
only for an empty one. What they are good for:

| Macro or attribute | Typical use | Example |
|---|---|---|
| `FAKE_BARRIER()` | At the end of one arm: keeps equal endings of two arms apart | `EntryWait::update`, `src/wld/fld/item/state/entry_wait.cpp` |
| `FAKE_CLOBBER()` | Makes the next read load from memory again | `src/eft/emitter.cpp` |
| `FAKE_VALUE(x)` | The compiler forgets what it knows about `x` and keeps it in a register from here | `UniformBuffer::initialize`, `src/gfx/uniform_buffer.cpp` |
| `FAKE_NEW_BLOCK()` | The code after it is scheduled on its own | `src/gfx/model_translucent_component.cpp` |
| `FAKE_KEEP_VECTOR(v)` | Keeps one vector load | `src/math/quat.cpp` |
| `noinline`, `always_inline` | A call that is inlined on one side only, where cost and place don't explain it | `SetBadgeColor`, `src/wld/chr/color.cpp` |
| `weak` | The function is inlined only at the link, and its unused arguments stay | `CopyHandle`, `src/script/btl/unit.cpp` |
| `__builtin_expect_with_probability` | A block that is estimated as too frequent or too rare | `CollisionStep::checkPair` |

A place where one of these helps also says where to look for the plain form: the original had something there, such as a
function boundary, the end of a scope or another type.

## Looking inside the compiler

`tools/quick.py` passes extra options on: `QUICK_FLAGS` to the compile and `QUICK_BEFLAGS` to the code generation of the
link. `QUICK_LOG=<file>` keeps what the compiler prints. These options belong to clang and LLVM themselves:

| Question | Option |
|---|---|
| Why was a call inlined or not? | `-Rpass=inline -Rpass-missed=inline` prints cost and threshold; a threshold of 45 means "rarely reached" |
| Which step changed the function? | `-mllvm -print-changed -mllvm -filter-print-funcs=<mangled name>` |
| How are the stack objects laid out? | `-mllvm -print-before=stack-coloring`, with the same filter |
| What did the register allocator start from? | `-mllvm -print-before=greedy`, with the same filter |
| How often does each block run? | `-mllvm -print-machine-bfi` |

Run the same options in both stages when you don't know in which one something happens. `python tools/disasm.py <name>`
shows the original with the names of callees, strings and globals, and `python tools/xref.py <name>` shows who uses a
function or an entry of the table.
