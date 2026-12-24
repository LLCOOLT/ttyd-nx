# Architecture

A map of how the game is put together and where each part lives in this tree. File paths are given for the main entry points; most have a matching header under `include/` with the same name. The original has no file names for the game's code, so the files, their names and what is grouped in them are ours. Where a class or a script namespace gives a name, the file has that one.

The program is one executable, called `main`. It holds the engine and every system. The maps, characters, menus and battles themselves are data: AngelScript programs (`.bin`), tables in small ELF files (`.elf`), models and textures, texts and sounds. The program loads them from the game's files and none of them are in this repository.

```
                     nnMain                      src/main_loop.cpp
                       |
        StartGame (creates the managers, registers their processes)
                       |
        MainLoop, once per frame: sys::proc::Manager::exec
                       |
   runs every process, lowest priority number first:
                       |
   +--------+----------+---------+---------+---------+----------+
   |        |          |         |         |         |          |
  hid     sound     scripts    world     scenes   HUD, menus  graphics
  0       1         0xa        0xb       0x14     (0x27)      0x28 to 0x126
                    as::       wld::     scene::  ui::        gfx::
                    |          |
             natives in     field, battle, characters,
             src/script/    camera, resources
```

## Start-up and the frame loop

- `src/main_loop.cpp`: `nnMain` calls `StartGame` and then `MainLoop`. `StartGame` sets the language, creates the managers (files, input, graphics, processes, time, fibers, collision, effects, save, messages, sound, scripts, scenes, world, fonts, fades, HUD) and registers the function each of them runs per frame, with a name and a priority. The priorities, not the order of the calls, give the order of a frame. `MainLoop` counts the frame, runs all processes and then clears the system flags that were switched off during the frame. These flags hold back scripts; setting one works at once. A thread of its own handles messages from the console, such as exit, resume and a change between handheld and docked play.
- `src/sys/proc/`: the processes (`sys::proc::Manager`, `Proc`). A process is an object or a function with a priority. New processes wait in a second list until the running pass is over.
- `src/sys/fiber/`: fibers, functions with their own stack that can stop in the middle and go on later.
- `src/sys/time/`: the frame clock. It keeps several time scales, so that the field, for example, can slow down or stop alone. The step of the field's clock is `pouch::g_PouchData->fieldTimeStep`, which much of the game's movement uses.

## Scenes

The game is always in one scene. `src/scene/manager.cpp` changes scenes and passes parameters such as `mapId` between them; `src/scene/scenes/` has one file for each.

| File | Scene |
|---|---|
| `a_boot.cpp` | Waits for the scripts, the start-up data and the sound |
| `a_logo.cpp` | The company logos, then the title or the opening demo |
| `b_title.cpp` | The title screen |
| `c_load.cpp` | The file select |
| `d_game_play.cpp` | The game: starts the world, enters the map and leaves for the game over, the title or the staff credits |
| `e_staff_credit.cpp` | The staff credits (map `end_00`) |
| `f_game_over.cpp` | The game over screen |

## Scripts

Most game logic is written in AngelScript: map events, NPC behaviour, shops and the attacks of every battle unit. The game reads scripts that were compiled beforehand.

- `lib/angelscript/`: AngelScript 2.35.0 with the game's changes.
- `src/as/`: the game's side of it. `as::Manager` (`src/as/context.cpp`, `include/as/manager.h`) owns the engine and runs the script threads by priority. `as::Context` is one running script, `as::ContextHandle` a safe reference to one.
- `src/script/`: the **natives**, the C++ functions that scripts call, by script namespace: `src/script/npc.cpp` is `npc::`, `src/script/btl/camera.cpp` is `btl::camera::`. A large namespace has several files, named after what their natives do (`chr.cpp`, `chr_move.cpp`, `chr_model.cpp` and so on). Files named after a map (`src/script/muj_00.cpp`) hold the natives of that map only.
- A native is registered by a static object such as `as::RegisterGlobalFunction` next to it, which carries its script declaration (`include/as/register.h`). `python tools/setup.py --tables` makes a list of everything registered from your copy of the game (`build/tables/script_api.csv`).
- A native ends its call with `Context::done()`. One that has to wait returns `NATIVE_WAIT` and is called again the next time the script runs.
- Story progress and flags: `src/pouch/switch.cpp` keeps the saved words and flags by name, `src/sw/sw.cpp` gives scripts access to them, and `src/pouch/gsw_event.cpp` holds the current story event.

## The world

`src/wld/manager.cpp` (`wld::Manager`) starts and stops a game and owns the parts below. It also loads the data modules: ELF files whose tables are found by symbol name, such as `wld::fld::data::s_npcData`. `fs::ElfFile` (`src/fs/elf_file.cpp`) does the look-up.

- `src/wld/res/`: the resources of the world by kind (model, texture, script, data module, light), counted by use.
- `src/wld/base/`: what the objects of the world share: nodes, models and state machines. Most objects have a state machine and a `state/` folder with one file for each state.
- `src/wld/chr/`: `wld::chr::Chr`, the base of everything that stands in the world: Mario, partners, NPCs, items and map objects. It covers poses, paper drawing, shadows, colours and collision shape.
- `src/wld/cam/`: the field camera and its states.
- `src/wld/gfx_obj.cpp`: the drawing scenes and cameras of the field and the battle.

## The field

`src/wld/fld/manager.cpp` (`wld::fld::Manager`) enters and leaves maps, starts battles and menus, and owns one manager for each kind of object. An area is a group of maps with a common code ([GLOSSARY.md](GLOSSARY.md#area-codes)); the data of a map is in the game's `data/map/<map>/`.

| Folder in `src/wld/fld/` | What |
|---|---|
| `player/` | Mario: movement, hammer, jumps and the paper modes, one file per state in `player/state/` |
| `party/` | The partner that follows, and its abilities |
| `npc/` | NPCs and enemies |
| `mobj/` | Map objects, such as blocks and switches. The second half of `mobj.cpp` belongs to the [battle](#battle) |
| `item/` | Items lying on the field, and the item being picked up |
| `gmap/` | The map itself as an object |
| `maplink/` | The links between maps: doors, pipes, edges |
| `cases/` | Event cases: what starts a script (entering, talking, pushing) |
| `col/` | Collision of the field; `src/wld/col/hammer_hit.cpp` tests the swing of the hammer |
| `sentai/puni/` | The Punies of the Great Tree; the rest of their system is in `src/script/puni/` (one file for each mode) and `src/script/mri_puni.cpp` |
| `data/` | The field's tables, such as items |

## Battle

`include/wld/btl/battle.h` declares `BattleWork`, the state of the current battle (`wld::btl::g_BattleWork`). It holds the units, the turn and the parts below.

- `src/wld/btl/seq.cpp`, `seq_phase.cpp` and `seq_command.cpp`: the sequence of a battle: set-up, turns, phases, the command menu, the end.
- `src/wld/fld/mobj/mobj.cpp`, second half: the start of a battle, its frame and its end (`BattleWork::init`, `start`, `main`, `end`). They stand in the file of the map objects because the match needs them there.
- `src/wld/btl/battle_damage.cpp`: damage, statuses and hit checks. `src/wld/btl/weapon/power.cpp`: the power of each kind of attack. `src/wld/btl/status_effect.cpp`: how statuses look.
- `src/wld/btl/unit/`: the units. `btlunit.cpp` is the unit itself; `mario/`, `party/`, `enemy/`, `boss/`, `npc/` and `mapobj/` have one file for each kind, with its fixed data and any code of its own. The attacks are scripts.
- `src/wld/btl/ac/`: the action commands. `src/wld/btl/sac/`: the special moves. `src/wld/btl/ui/`: what both show on the screen, and the battle's other displays, such as the command list, damage numbers and enemy HP.
- `src/wld/btl/work.cpp`: the command menu's data, the audience and the stage. `src/wld/btl/audience_event.cpp` and `audience_status.cpp`: more of the audience.
- `src/wld/btl/sub.cpp` and `camera.cpp`: helpers and the battle camera.
- `src/wld/btl/data/`: the unit, weapon and battle tables.
- `src/script/btl/`: the natives that battle scripts call. `src/script/btl/acrobat.cpp` also holds the slot machine of the audience (bingo).

## Collision

- `src/collision/`: the collision world: shapes, meshes, objects and the tests between them.
- `src/global/`: the older collision classes (`CCollisionScene`, `CMeshWiiU`, `CTreeWiiU` and others), which have no namespace.

## Graphics

- `include/gfx/manager.h` (`gfx::Manager`): the device, the frame, the lists of objects to draw and the threads that prepare them.
- `src/gfx/`: the renderer, scenes, textures and shaders. Things to draw derive from `gfx::RenderObj`; a `gfx::SceneObj` places a model, and components add shadows, fading and the like.
- `src/gfx/models/`: the kinds of model. `src/gfx/anim/`: animation. `src/gfx/grass/`: grass. `src/gfx/lct/`: locators on the bones of models.
- `src/gfx/shadow/`: shadows. `src/gfx/filters/` and `src/gfx/post/`: full-screen effects such as bloom, depth of field and tone mapping.
- `src/eft/`: effects, on top of Nintendo's effect library. `src/fade/`: screen fades. `src/mov/`: movies. `src/font/`: fonts.

## Sound

- `src/snd/manager.cpp` (`snd::Manager`): the root of the sound system. `src/snd/game.cpp` and `src/snd/gogo_s.cpp`: the game's own manager on top of it, with music, environment sounds and fanfares.
- `src/snd/data/`: the sound tables, read from a data module. `src/snd/evt/`: sound events, small programs of triggers and actions.
- `src/snd/fx/` and `src/snd/coef/`: effects and filters.
- `src/snd/target/`: the part that depends on the console. It uses NintendoWare's Atk library.
- `src/script/snd/`: the natives.

## Menus and messages

- `src/ui/layer.cpp` (`ui::Layer`): a layout, which is a model whose parts are set by name.
- `src/ui/hud/manager.cpp` (`ui::hud::Manager`): the items shown over the game. `src/ui/hud/status_bar.cpp` is the status bar.
- The pause menu ("win"): `src/ui/hud/win_main.cpp` and `src/ui/hud/win_root.cpp` (set-up, main loop, tabs, sorting), `src/ui/hud/win_mario.cpp`, `src/ui/hud/win_party.cpp` (partners), `src/ui/hud/win_item.cpp`, `win_log.cpp` and `win_gallery.cpp`.
- `src/ui/hud/selector.cpp`: message windows and choices.
- `src/msg/`: the texts. `message_file.cpp` reads the message files (`.msbt`), `message.cpp` lays the text out and handles its tags.
- `src/script/ui/staffcredit.cpp`: the staff credits.

## Memory, files and saving

- `src/mem/` (`mem::Manager`): the allocator behind `operator new` and `malloc`, with a root heap and smaller heaps for some systems.
- `src/fs/manager.cpp` (`fs::Manager`): the game's files, opened as `contents:/...`. Threads load them in the background; `fs::File` and its derived classes are the loaded files.
- `src/save/storage.cpp` (`save::Manager`): reads and writes the save data on a thread of its own. `src/save/data/pouch.cpp` stores a game, `include/save/data/config.h` the settings.
- `src/pouch/pouch.cpp` (`pouch::PouchData`): the saved state: Mario's and the partners' levels, items, badges, coins, the current map and more.

## Input and the rest

- `src/hid/`: controllers and vibration.
- `src/math/`: vectors, matrices, quaternions, random numbers and curves.
- `src/util/`: handles, strings, colours and the console's messages.
- `src/script/dbg.cpp` and `src/script/dbg/`: debug tools. Most of them do nothing in the release build.
- `include/nn/`: the parts of Nintendo's SDK that the game uses. Most are declarations; functions that the game has inlined are written out. `src/nn/` holds the parts of the SDK whose code is among the game's.

## Reading the code

- **Finding a function.** `data/functions.csv` lists every function of 1.0.1 with its address, size and name. `data/units.csv` splits the program into likely source files, by address. It was worked out from the original, so some names and borders differ from the files here ([how it was done](TOOLCHAIN.md#units)).
- **Addresses in comments.** A comment such as `// 0x71003df860` above a function is its address in the original. Many of them give the 1.0.0 address. `python tools/vershift.py to101 <address>` translates it, or look the name up in `data/functions.csv`.
- **Fakes and bugs.** A `FAKE` comment marks code written in an unnatural way to get the same instructions ([FAKES.md](FAKES.md)). Bugs of the original game are listed in [KNOWN_GAME_BUGS.md](KNOWN_GAME_BUGS.md).
- **Names.** Most class names come from the program itself; many member and function names were invented here ([NAME_PROVENANCE.md](NAME_PROVENANCE.md)).
