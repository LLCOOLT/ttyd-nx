# Versions

This project covers two versions of the game, and both match: 1.0.1, the default, and 1.0.0. One source builds both. [BUILDING.md](BUILDING.md) says how to set up, build and check each of them.

| Version | Where it comes from | Counted functions matching |
|---|---|---|
| 1.0.1 | The update | 29,636 / 29,636 |
| 1.0.0 | Game card or base game | 29,636 / 29,636 |

## How the source tells them apart

`TTYD_VERSION` in `include/version.h` is 101 for 1.0.1 and 100 for 1.0.0. Where the versions differ, the source has an `#if` block that tests it, such as `#if TTYD_VERSION >= 101`. There are few of them: only 11 functions changed, none was added or removed, and the writable data stayed at the same addresses.

`data/functions.csv` lists the functions of 1.0.1, `data/functions_100.csv` those of 1.0.0, in the same order. `data/version_diff.csv` maps the addresses of one version to the other and lists the 11 changed functions.

## What 1.0.1 changed

Read from the code; the effects were not tried out in the game.

| Function | Change |
|---|---|
| `PouchData::upgrade` | Repairs older saves when they are loaded. In the map `gra_02` without `ITEM_KEY_ROLL` the player starts again at a fixed place. For saves around the story events `STG2_18` to `STG2_20`, the flags of the maps `mri_08` and `mri_09` are set as that point of the story needs them |
| `_StopPlayer` and three functions of its abort callback | A stop called by the `damage` or `npc_encount` event keeps the saved stick, menu and shortcut switches in its own script context, so that a second stop can't overwrite them |
| `JumpStandJump` | If Mario can't start the jump, the water range set for it goes back to 0 |
| `BattleDamageDirect` | Damage of pattern `0x1c` no longer raises Mario's attack counter, which the arena's conditions use. Unknown: what pattern `0x1c` is |
| `CommandWork::seqTurn` | The Happy Heart and Happy Flower badges do nothing in the tutorial battles `gor_02_ac_lecture`, `gor_02_sac_lecture` and `hei_02_03_lec_off_1` |
| `CommandWork::commandInput` | The "event ended" flag is cleared when the audience's item event interrupts the choice of a command |
| `ShopList` | The point window can only be closed once it is loaded and its opening animation has ended |
| `UIStatusIcon::release` | The balloons' pointer to their unit is cleared too |

## Checking 1.0.0

`tools/gate.sh --version 1.0.0` switches the build to 1.0.0 and checks it. A good result starts with `GATE[1.0.0] OK`. The next plain `tools/gate.sh` switches back. A change inside a version block needs both.
