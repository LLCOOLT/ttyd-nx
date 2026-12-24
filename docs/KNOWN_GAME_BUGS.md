# Known game bugs

The code reproduces the original game, so it reproduces the game's bugs too. This page lists the ones found so far, with the place in the code. Many are marked in the source with a `// BUG:` comment. Do not fix them here: the code would no longer match.

An entry is listed only when the bug is both in our code and in the instructions of the original 1.0.1 program at the address given. To read those instructions, run `python tools/disasm.py <address>`. The address is the function's row in `data/functions.csv`; "inlined in" means the function has no copy of its own.

The scripts of the maps, characters and battles are data files of the game and are not in this repository, so bugs in scripts are not covered. 1.0.0 has not been checked.

"As on the GameCube" marks a bug that the GameCube version has too.

## Reads and writes outside the data

| Where | Bug |
|---|---|
| `src/ui/hud/selector.cpp`, `EntryMessage` (0x7100978740) | `EntryMessageWindow` returns -1 when all ten message windows are in use. The result is not checked, so the set-up writes before the start of the window table. As on the GameCube. |
| `src/ui/hud/selector.cpp`, `OpenCounter` (0x7100971ac0); the same code in `OpenWindow` in `src/script/shop.cpp` and `src/script/badgeshop.cpp` | The search for a free counter entry can end without finding one. The entry after the last of the 32 is then written. |
| `src/snd/bus.cpp`, `Bus::Change` (0x7100097e30) | The old setting is cleared before its effects are released, and the release loop reads the number of lines through the cleared pointer (`state.m_Data->lineCount`). Changing from one bus setting to another, or to none, would read address 0x10. The loop also never counts up, so with the right pointer it would not end. Unknown: whether the game ever changes a setting that is in use. |
| `src/snd/target/base_nx.cpp`, `BaseNX::OpenArchive` (0x7100068b78) | When both archive records are in use, the function goes on with a null record and writes to it. |
| `src/script/chr_model.cpp`, `IsDecalVisible` (0x71005cbe80) | The name is looked up without checking that it was found. An unknown name reads past the end of the map. |
| `src/script/dou_10.cpp`, `evt_sub_entrymgr_setreg` (0x7100a47810) and `evt_sub_entrymgr_getreg` (0x7100a47910) | An id that was never registered uses the entry after the last one. |
| `src/wld/btl/seq_command.cpp`, `GetPartyIcon` (0x71006c9880) | The loop runs to `i <= PARTY_COMMAND_NUM`, so for a unit that is no partner it compares one entry past the end of the table. As on the GameCube. |
| `src/wld/fld/col/manager.cpp`, `Manager::findHitShape` (0x71003dce2c) | For a shape with a long name, the returned view points into a string that is freed before the function returns. |
| `src/wld/btl/unit/boss/moamoa.cpp`, `MoamoaOn` (0x7100703de0) | The speed of the Smorg's animation groups depends on `elem->type`, but `elem` already points one past the last of the 750 moamoa. |
| `src/ui/hud/win_root.cpp`, `winRootMain` (0x710049eb20) | The table of tab messages has no entry for the settings tab, so the text for that tab is read from the data that follows it. |
| `src/wld/btl/unit/boss/batten_leader.cpp`, `StartSatelliteMove` (inlined in `BattenSatelliteToOutside`, 0x71006f43d0) | The flight of satellite n is kept in the leader's unit work 14 + n, but a unit has 16 of them. The third and fourth satellites use the memory after the array. |
| `src/wld/btl/seq_command.cpp`, `CommandWork::updateSelectWeaponTable` (0x71006c8988) | The cursor of a kind of action without one is a null pointer, and it is read all the same. |
| `src/msg/message.cpp`, `ExpandText` (0x710029f12c) | For the Korean particles the two forms are copied into new buffers. The end mark is written at the size in bytes instead of the length, which lies behind the buffer. |

## Wrong logic

| Where | Bug |
|---|---|
| `src/snd/custom_bgm.cpp`, `CustomBGM::UpdateTrain` (0x710084aa28) | The distance in z is `pos.z - pos.z`, always 0. The train's music fades by the distance in x only. |
| `src/wld/btl/ui/ui_audience_attack.cpp`, `UIAudienceAttack::draw` (0x710086c57c) | The button shown for a member about to throw something depends on the item in slot 0 of the audience's items, not on the item of the member who throws. |
| `src/wld/btl/work.cpp`, `AudienceWork::checkReactionPerPhase` (0x71006d119c) | When the Punies come in after a phase, the step that starts the message never goes on to the step that waits for it. The message starts again every frame and the event does not end. |
| `src/wld/btl/enemy_item.cpp`, `BattleEnemyUseItemCheck` (0x710046eac0) | An enemy with an item is meant to use it only when a check of the item says so (for an attack item a chance that grows with the turns, for a status item a target without the status). The answer is dropped: every branch goes on to using the item. On the GameCube the check decides. |
| `src/script/btl/audience.cpp`, `CheckThrowItemIsTrash` (0x71007734c0) | The answer is the opposite of the name: true when the item is not trash. It also looks at slot 0 only. |
| `src/script/chr_model.cpp`, `IsDecalVisible` (0x71005cbe80) | It returns the flag that `SetDecalVisible` stores, which is set when the decal is hidden. A visible decal gives false. |
| `src/wld/btl/sub.cpp`, `BattleCamera::moveTo` (0x7100454094), move speeds 1 and 7 | These two speeds move the camera in z with the step left from the previous update, before the new one is worked out. The zoom part then moves it in z again. The other speeds move it once. Speed 1 does the same on the GameCube. |
| `src/wld/btl/ui/ui_command_list.cpp`, `UICommandList::updateOperation` (0x71007d3fa0), `updateMultiItem` (0x71007d45ec) and the Tattle list (0x71007d48f0) | The test for "no icon" uses the entry at the button's position on screen, not the entry it shows. After scrolling, the wrong entry decides whether the coin icon is used. As on the GameCube. |
| `src/wld/fld/cases/check_dokan.cpp`, `Check_Dokan::_checkSide` (0x7100570740) | `math::WrapDeg(dir, dir)` wraps the angle around itself, which changes nothing, and its result is thrown away: the unwrapped angle is tested. A difference of more than 360 degrees passes the 45 degree test. |
| `src/script/tou_main.cpp`, `UpdateRanking` (0x7100a38650) | The lists hold positions in the ranking, but are compared with `GSW_TOU_WINLOSE_FIGHTER`, which holds a fighter's id. The fighter moved to the top or bottom after a match can be the wrong one. As on the GameCube. |
| `src/script/sub.cpp`, `IntplFrameInitFloat` (0x7100670eb0) and `IntplFrameGetFloat` (0x7100671220) | The first stores the curve type in one work variable of the script and the second reads it from another, so the curve asked for is not the one used. |
| `src/ui/hud/win_main.cpp`, `winCursorPosSet` (0x7100480cac); the same line in `src/ui/hud/win_party.cpp`, `src/ui/hud/win_item.cpp`, `src/ui/hud/win_log.cpp` and `src/ui/hud/win_mario.cpp` | The cursor's y is limited to the screen with the value of x (`min(x, 1080)`). It shows only when the target is outside the limits. |
| `src/msg/message.cpp`, `ExpandText` (0x710029f12c), and `src/msg/message_file.cpp`, `Manager::copyCaseText` (0x7100289e6c) | The search for the first letter, whose case is to change, skips a tag by the size of its parameters in bytes instead of characters. After a tag with parameters it goes on too far into the text. |
| `src/ui/hud/win_main.cpp`, `winMailListUpdate` (0x710048e1cc) | Whether a row of the mail list has loaded is read from the row of the log's list with the same number. |
| `src/wld/btl/unit/boss/moamoa.cpp`, `MoamoaOn` (0x7100703de0) | Each moamoa gets a random offset that should depend on its type and chain. Both are still 0 at that point, so every one gets the large offset. |
| `src/script/npc.cpp`, `SetProwlParam` (0x7100624c90) | The corners of the area an NPC walks about in are turned by the step of the NPC's walk, not by the angle that the script gives. |
| `src/script/cam.cpp`, `GetShiftXReserveCount` (0x71002ba0e0) and `GetShiftYReserveCount` (0x71002baf30) | Both return the greatest acceleration of the camera's shift, not the reserve count that the matching setters store. |
| `src/script/btl/unit.cpp`, `ReplaceParts` (0x710072a900) | The loop over the table of parts never moves on to the next one. It does not end when the part asked for is not the first of the table. |
| `src/script/jin_00.cpp`, `updateTeresa` (0x7100a5b0f0) | A Boo that is within a distance of 2 of its target reads a turning value that was not set. |
| `src/wld/cam/road_data.cpp`, `RoadData::forEachPlayModel` (0x71003d6f10) | The name test is inverted: `RoadPlayModelOff` and `RoadPlayModelOn` act on the first play model whose name is not the one given. Unknown: whether any script calls them. |
| `src/wld/col/hammer_hit.cpp`, `GetSweepStep` (inlined in `HammerHitCheck::sweep`, 0x7100564a94) | Each point is measured against itself, so the distance is always 0 and every part of the swing is tested in a single step. |
| `src/snd/vib_voice.cpp`, `VibVoice::ResumeMute` (0x710005856c) | Ending the mute calls the mute function of the vibration again, not the one that ends it. A vibration that was muted once sends nothing until it is over. |
| `src/snd/evt/script_func.cpp`, `ScriptFuncAdd::Execute` (0x7100092fd0) and `ScriptFuncSub::Execute` (0x7100093028) | The two steps of the sound scripts that should add to and subtract from a variable store the plain value instead, like the "set" step. Unknown: whether any script uses them. |
| `src/snd/evt/script_func.cpp`, `ScriptFuncIf::Execute` (0x7100093190) | A block of a sound script leaves a mark when it runs, so that it does not run again. The comparisons ">" and "<" leave none, so their block runs again as long as the comparison is true. ">=" leaves one even when its block does not run. Unknown: whether any script uses them. |
| `src/snd/fx/fx_compressor.cpp`, `EffectCompressor::SetMakeupGainEnabled` (0x71000a9138) | The new setting is not kept, and the audio library gets the old one again, so the setting never does anything. |
| `src/snd/vibration_group.cpp`, `VibrationGroup::Unload` (0x7100056278) | Finds the group by its name but releases the files of the last one. It is right only while the groups are unloaded in the opposite order they were loaded in. |
| `src/snd/evt/trigger_manager.cpp`, `TriggerManager::GetNearestDistanceInBox` (0x7100095440) | The test whether a target is inside the box compares the wrong way round, so no target ever is, and the result is the distance for "none". Unknown: whether any trigger with a box is used in the game. |
| `src/snd/game.cpp`, `CacheUnloadFieldFull` (0x71000406bc) | Empties the cache of the streams that are always kept instead of the one of the field. |
| `include/math/bezier.h`, `LoopRate` (inlined in the three `math::bezier::EvaluateLoop`, the first at 0x7100279900, and in the script functions `CurveLoop`, `Vec2CurveLoop` and `Vec3CurveLoop`) | Past the end of a loop the answer is the length of the loop instead of 1. A loop shorter than 1 then stays at a point inside the curve instead of its end. |
| `src/wld/btl/battle_damage.cpp`, `BattleCheckDamage` (0x7100467320) | A weapon that can break the ice of a frozen target rolls 0 to 99 and asks whether the roll is below 0, so it never happens. As on the GameCube. |
| `src/wld/btl/ac/shot.cpp`, `ShotMain` (0x7100475d00) | The power of a throw is set to its start only when the command begins. Each later throw starts from what was charged for the one before. As on the GameCube. |
| `src/wld/btl/work.cpp`, `AudienceWork::mainMember` (0x71006e5350) | Before a member's item appears, the function waits for the model of the item in slot 0, not for that of the item itself. |
| `src/wld/btl/seq_phase.cpp`, `CommandWork::seqFirstAct` (0x71006bc040) | In the first strike of the last battle, Mario is moved off the stage and then, if there is a partner, Mario again. The partner was surely meant and stays. |
| `src/wld/fld/mobj/manager.cpp`, `dbg::mobj::SetSwitch` (0x710056a3e0) | For a map object whose flag is a local one (`LSWF_`), the value is stored as a number of that name (`setLsw`), not as the flag. `GetFlag` reads the flag, which stays as it was. |
| `src/wld/fld/item/item.cpp`, `Item::setDirAwayFromPlayer` (0x710045a700) | The angle is not taken from 180 degrees as in `setEscapeJump`, so the direction is mirrored in z: an item in front of or behind Mario is turned towards him, not away. |
| `src/wld/fld/col/manager.cpp`, `Manager::findHitShape` (0x71003dce2c) | The area asked for is made larger by `expand` for every kind of shape but the spheres of the map object. `isContainBoundingBox` does it for them too. |

## Harmless or never reached

| Where | Bug |
|---|---|
| `src/msg/message.cpp`, `ExpandText` (0x710029f12c) | The tag that lets letters grow is written again after a page break with a size of two bytes, but its number has four, and the next character overwrites half of it. Only the test for 1 reads the number, so the letters still grow. |
| `src/msg/message.cpp`, `Message::statePrint` (0x7100296604; SetUpIcons, inlined) | The place an icon tag gives counts x twice. Nothing reads it: the icon stands on a locator of the window. |
| `src/wld/btl/ui/ui_suki.cpp`, `UISuki::setup` (0x7100830718) | The loop that readies the seven button locators of a plate asks for the same one each time ("Lct_Key_1" for the first plate, "Lct_Key_2" for the second). The others are made later, when the buttons are put on them. |
| `src/wld/btl/ac/timing_wide.cpp`, `TimingWideMain` (0x71004c08e0); the same test in `air_gauge.cpp`, `button_down.cpp`, `gauge_timing.cpp`, `gauge_timing2.cpp`, `keep_left.cpp`, `power_gauge.cpp`, `power_gauge_lv2.cpp`, `shot_target.cpp` and `timing_a.cpp` in the same folder | When the unit is confused, an action command plays itself. It succeeds when a random number from 0 to 99 is below 0 (`AUTO_SUCCESS_RATE` in most of these files), so it never does. As on the GameCube. |
| `src/script/btl/unit/mario.cpp`, `JumpPosition` (0x71007653e0) | The height of the bounce is `m_JumpY - m_JumpY`, always 0. |
| `src/script/btl/effect.cpp`, `FallPosition` (0x7100837f30) | A part of a frame moves the effect by the speed of a whole frame. `JumpPosition` next to it scales the step. The effect still ends at its target. |
| `src/script/mri_puni.cpp`, `SetPuniMaze` (inlined in `SetMaze`, 0x7100a92850) | The maze is copied onto itself instead of into the new block. The block is filled again before each search, so nothing goes wrong. |
| `src/wld/btl/sac/scissor.cpp`, `ScissorCross` (0x71004d6a00) | The search for a crossing that is already in the list looks through as many entries as the loop has points, not as many as were stored. The rest of the list is uninitialised stack. As on the GameCube. |
| `src/script/puni/puni_core.cpp`, `puniHagureFollows` (0x710083f5e0) | It clears the sub-mode of the Puni in front, not that of the Puni that follows. As on the GameCube. |
| `src/gfx/env_obj.cpp`, `EnvObj::exchangeParams` (0x710032d588) | A text value is passed as the format of a `printf`-style function. A `%` in it would be read as a format code. |
| `src/wld/cam/main_camera.cpp`, `MainCamera::copyState` (0x71003cb118) | The second horizontal shift is copied twice and the second vertical shift not at all. The camera does not use either of them for the view. |
| `src/gfx/models/default_obj.cpp`, `DefaultObj::isShapeVisible` (0x710026bd48), `getShapeMatrix` (0x710026bd90), `getShapeBoneName` (0x710026bdec) and `getShapeBoundingSphere` (0x710026be38) | The range test of the shape index has "and" where it needs "or" (the last one the other way round), so a wrong index is never caught. |
| `src/eft/emitter.cpp`, constructor of `EffectEmitter` (0x710092f558) | The work buffer of a child emitter is given to the parent, whose own buffer is lost. |
| `src/gfx/reflection_map_component.cpp`, `ReflectionMapComponent::addShape` (0x7100a7eafc) | A bone without the "ReflectionMap" data is not tested for, and the number of values is read through the null pointer. The caller passes only shapes whose bone has the data. |
| `src/snd/evt/event.cpp`, `CreateCondition` (inlined in `Event::SetData`, 0x710008cfdc) | An event of a kind that the function does not know gets no condition, and `SetData` then writes through the null pointer. |
| `src/wld/btl/camera.cpp`, `BattleCamera::modeMoveTo` (0x7100835560) | Only the low 16 bits of the move speed are used. |
| `src/wld/btl/effect/effect.cpp`, `Effect::getLocatorRotate` (0x71007ad7d8) | The function returns at once without a value. |
| `src/wld/fld/player/state_manager.cpp`, `PlayerStateManager::checkModeChange` (0x710053f0a0) | When the plane button is pressed, the ground up to eight units below Mario is looked for, but the result is not used, so nothing depends on it. |
| `src/wld/btl/work.cpp`, `AudienceWork::mainMember` (0x71006e5350) | When rubbish hits, the table of the weapons' names (and what lies behind it) is copied into the weapon as if it were one. The right weapon is copied over it at once, so nothing goes wrong. |
| `src/wld/fld/party/party_state_manager.cpp`, `Party::checkStep` (0x71005775c0) | The two rays that measure how steep a wall ahead is are the same ray, so the two distances never differ and such a wall never stops the partner's jump. |
| `src/wld/fld/party/party.cpp`, `FindBoxSurface` (inlined in `Party::updateMove`, 0x710042a178) | To find the nearest point of a box's edge, the position is projected on the corner's vector instead of the way along the edge. A partner beside an edge is pushed away from the wrong point. |
