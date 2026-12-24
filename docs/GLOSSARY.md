# Glossary

The original source names things in romanised Japanese, after the game's Japanese names. This page maps the names you meet in the code to the English release, and explains the area codes and common abbreviations.

The code and names are in this repository. Where the English name is not in the code, it comes from the glossary of the [GameCube version's decompilation](https://github.com/LLCOOLT/ttyd), which uses the same names.

## Area codes

A map is named `<area>_NN` (`gor_00`, `gor_01`, ...). `src/wld/fld/manager.cpp` (`GetAreaIndex`) numbers the areas that the menus list, and `src/wld/btl/data/data.cpp` (`LoadDisposForSetupTable`) lists those with battles. An area whose scripts need native code has files in `src/script/`, such as `src/script/muj_00.cpp`.

| Code | Area | Note |
|---|---|---|
| `aaa` | Mario Bros.' house | `aaa_00` is where a new game starts (`src/scene/scenes/d_game_play.cpp`) |
| `aji` | X-Naut Fortress | *ajito*, hideout |
| `bom` | Fahr Outpost | after the Bob-ombs who live there |
| `dmo` | opening demo | `dmo_00`, entered from the logos and the title (`src/scene/scenes/a_logo.cpp`, `b_title.cpp`) |
| `dou` | Pirate's Grotto | *dōkutsu*, cave |
| `eki` | Riverside Station | *eki*, station |
| `end` | ending and credits | `end_00` runs in the staff credits (`src/scene/scenes/e_staff_credit.cpp`) |
| `gon` | Hooktail Castle | after *Gonbaba* (Hooktail) |
| `gor` | Rogueport | *Gorotsuki* town |
| `gra` | Twilight Trail | |
| `hei` | Petal Meadows | *heigen*, plain |
| `hom` | the platform of Riverside Station and the Excess Express ride scenes | *hōmu*, platform |
| `jin` | Creepy Steeple | |
| `jon` | Pit of 100 Trials | |
| `kpa` | Bowser's interludes | *Koopa*, Bowser |
| `las` | Palace of Shadow | *last* |
| `moo` | the Moon | |
| `mri` | the Great Tree | *mori*, forest |
| `muj` | Keelhaul Key | *mujintō*, desert island |
| `nok` | Petalburg | after the Koopas (*Nokonoko*) who live there |
| `pik` | Poshley Heights | |
| `rsh` | Excess Express | *ressha*, train |
| `sys` | system maps | `sys_02` is the game over scene's (`src/scene/scenes/f_game_over.cpp`), `sys_03` the title's (`b_title.cpp`) |
| `tik` | Rogueport Sewers | *chika*, underground |
| `tou` | Glitzville and the Glitz Pit | *tōgijō*, arena |
| `usu` | Twilight Town | *usugurai*, dim |
| `win` | Boggly Woods | |
| `yuu` | Pianta Parlor games | *yūgijō*, amusement hall |

`bti_01` to `bti_04` are battle stage data (`src/wld/btl/work.cpp`), not areas.

Some menus split an area further. `GetCurrentAreaIndex` in `src/wld/fld/manager.cpp` gives these maps a code of their own (and counts `hom_00` as `eki`, `gra_06` as `jin`, `muj_10` to `muj_12` as `dou` and all `jon` maps as `tik`):

| Code | Maps |
|---|---|
| `stn1` | `hei_02` |
| `stn2` | `hei_03` to `hei_12` |
| `hou` | `win_04`, `win_05` |
| `uro` | `tou_01` |
| `sin` | `pik_02`, `pik_03` |
| `bom1` | `bom_00`, `bom_03`, `bom_04` |

## Characters

The battle's data files are in `src/wld/btl/unit/`: `party/`, `boss/`, `enemy/`, `npc/`, `mario/` and `mapobj/`.

### Partners

The Japanese names are in `src/script/msg.cpp`. The names in capitals are those of the partners' icons, in `src/wld/btl/seq_command.cpp`.

| In the code | Japanese | English | Battle unit |
|---|---|---|---|
| `christine`, `KURIBO` | クリスチーヌ | Goombella | `party/christine.cpp` |
| `nokotarou`, `KAME` | ノコタロウ | Koops | `party/nokotarou.cpp` |
| `clauda`, `CLOUD` | クラウダ | Flurrie | `party/clauda.cpp` |
| `yoshi` | チビヨッシー | Yoshi | `party/yoshi.cpp` |
| `vivian` | ビビアン | Vivian | `party/vivian.cpp` |
| `barrel`, `sanders`, `BOMB` | バレル | Admiral Bobbery | `party/barrel.cpp` |
| `chuchurina`, `CHUCHU` | チュチュリーナ | Ms. Mowz | `party/chuchurina.cpp` |

### Bosses and story characters

| In the code | English |
|---|---|
| `koopa`, `koopa_tou` | Bowser (the second in Glitzville) |
| `black_peach` | the Shadow Queen |
| `kamec_obaba` | Kammy Koopa |
| `gonbaba`, `bunbaba`, `zonbaba` | Hooktail, Gloomtail, Bonetail |
| `gesso` | Blooper |
| `rampell` | Doopliss |
| `faker_mario` | the fake Mario |
| `majolyne`, `marilyn`, `vivian` | Beldam, Marilyn, Vivian (the Shadow Sirens) |
| `batten` | the X-Nauts (*batten*, the X mark) |
| `batten_leader` | Sir Grodus |
| `kanbu1`, `kanbu3` | Lord Crump |
| `gundan_zako` | X-Naut (rank and file) |
| `magnum_battender` | Magnus von Grapple |
| `macho_gance` | Macho Grubba |
| `champion` | Rawk Hawk |
| `prince_mash` | Prince Mush (プリンス・マッシュ) |
| `cortez` | Cortez |
| `moamoa` | Smorg, and the many small ones it is made of |
| `atomic_teresa` | Atomic Boo |
| `frankli` | Professor Frankly |
| `kinopio`, `kinopiko` | Toad, Toadette |
| `ac_master` | the action command master (達人キノピオ) |
| `monban` | Gus (*monban*, gatekeeper) |
| `puni`, `jabbi` | the Punies, the Jabbies |

### Enemies

| In the code | English | | In the code | English |
|---|---|---|---|---|
| `kuribo` | Goomba | | `karon` | Dry Bones |
| `patakuri` | Paragoomba | | `honenoko` | Dull Bones |
| `togekuri` | Spiky Goomba | | `red_honenoko` | Red Bones |
| `nokonoko` | Koopa Troopa | | `black_karon` | Dark Bones |
| `patapata` | Koopa Paratroopa | | `teresa` | Boo |
| `togezo` | Spiny | | `heiho` | Shy Guy |
| `met` | Buzzy Beetle | | `bomhei` | Bob-omb |
| `togemet` | Spike Top | | `pakkun_flower` | Piranha Plant |
| `patamet` | Parabuzzy | | `chorobon` | Fuzzy |
| `jyugem` | Lakitu | | `wanwan` | Chain Chomp |
| `kamec` | Magikoopa | | `killer`, `killer_cannon` | Bullet Bill, Bill Blaster |
| `barriern` | Yux | | `sambo` | Pokey |
| `mahorn` | Wizzerd | | `basabasa` | Swooper |
| `pansy` | Crazee Dayzee | | `borodo`, `badge_borodo` | Bandit, Badge Bandit |
| `togedaruma` | Bristle | | `sinemon` | Cleft |

Prefixes: `pata` is the winged (Para-) form, `toge` the spiked form, `hyper_` the Hyper form, `yami_` the dark form (`yami_kuribo`, Gloomba), `ura_` the Shady form (`ura_nokonoko`, Shady Koopa), `monochrome_` the Pale form.

### Special moves

Files in `src/wld/btl/sac/`; each display is `src/wld/btl/ui/ui_<name>.cpp`.

| In the code | English |
|---|---|
| `genki` | Sweet Treat and Sweet Feast |
| `deka` | Earth Tremor |
| `bakugame` | Clock Out |
| `muki` | Power Lift |
| `scissor` | Art Attack |
| `suki` | Showstopper |
| `zubastar` | Supernova |

## Abbreviations

| Term | Meaning |
|---|---|
| `ac` | action command (`src/wld/btl/ac/`) |
| `sac` | special action command: the special moves (`src/wld/btl/sac/`) |
| `uiac` | the display of an action command (`src/wld/btl/ui/uiac.cpp`) |
| `as` | AngelScript, the script language, and the game's code around it (`src/as/`) |
| `bero` | a map entrance or exit (`src/wld/fld/cases/check_bero.cpp`) |
| `dokan` | a pipe (`src/wld/fld/cases/check_dokan.cpp`) |
| cases | the field's event cases: what starts a script, such as an entrance, a door, a talk or a pushed object (`src/wld/fld/cases/`) |
| `btl` | battle |
| `chr` | character: Mario, a partner, an NPC, but also an item or a map object (`src/wld/chr/`) |
| `eft` | effect (`src/eft/`) |
| `evt`, event | a script; as a prefix of a native, one that scripts call. In `src/snd/evt/`, a sound event |
| `FF` | fanfare (`src/script/snd/ff.cpp`) |
| `fld` | field: the world outside battle |
| `gmap` | the field's map as an object (`src/wld/fld/gmap/`) |
| `gobj` | the graphics objects of a map, such as grass (`include/gfx/manager.h`) |
| `GSW`, `GSWF` | global words and flags kept in the save, by name (`include/pouch/switch.h`) |
| `LSW`, `LSWF` | saved words and flags of one area (`include/sw/sw.h`) |
| `GswEvent` | the story's progress: the name of the current event, such as `STG3_04` (`include/pouch/gsw_event.h`) |
| `hagure` | stray: a Puni that lost the group |
| `hud` | the 2D display over the game, with the menus and message windows (`src/ui/hud/`) |
| `jabara` | the spring jump (`src/wld/fld/player/state/jabara_jump.cpp`) |
| `kaiten` | spin: the spinning hammer (`src/wld/fld/player/state/hammer_kaiten.cpp`) |
| `koura` | a shell |
| `lct` | locator: a transform bound to a bone of a model (`include/gfx/lct/locator.h`) |
| `mobj` | map object, such as a block or a switch (`src/wld/fld/mobj/`, `src/wld/btl/mobj/`) |
| `monosiri` | Tattle |
| `nannpc` | the crowds of simple NPCs (`include/wld/fld/nannpc.h`) |
| native | a C++ function that scripts call (`build/tables/script_api.csv` lists them; `python tools/setup.py --tables` makes it) |
| `pera` | paper: the flat characters and their shadows (`include/gfx/pera_obj_shadow.h`) |
| `piyori` | dizzy |
| plane, slit, roll, ship | Mario's paper modes (`src/script/player_paper_mode.cpp`) |
| pouch | the inventory and the rest of the player's saved state (`include/pouch/pouch.h`) |
| `senkaron` | the fight with a thousand Dull Bones (`src/script/gon_03.cpp`) |
| `seq` | sequence: the steps of a battle (`src/wld/btl/seq.cpp`) |
| `stg`, `STG` | stage: a chapter |
| `snd` | sound (`src/snd/`) |
| unit | a battle participant: Mario, a partner, an enemy or an object (`src/wld/btl/unit/`). In comments about the program's layout, a unit is one source file |
| `win` | the pause menu (`src/ui/hud/win_root.cpp`); also the area code of Boggly Woods |
| `wld` | world: field, battle, characters, maps and their resources (`src/wld/`) |
| `.bfres`, `.bntx` | model and texture files (`include/wld/res/`) |
| `.msbt`, `.msbp` | message text and message project files (`src/msg/`) |
| `.bfgrp` | a group of sounds loaded together (`src/snd/`) |
| `.elf` | the game's data modules: tables that the program looks up by symbol name (`include/fs/`) |
| RTTI | the class names the compiler left in the program; most class names here come from it ([NAME_PROVENANCE.md](NAME_PROVENANCE.md)) |
