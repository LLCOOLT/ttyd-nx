#pragma once

// The partners' battle events behind the btl::unit::party script functions. The names are invented after
// the script functions that call them (docs/NAME_PROVENANCE.md). A step returns non-zero when it is finished.

#include <cstring>
#include <string>

#include "as/string.h"
#include "pouch/pouch.h"
#include "types.h"
#include "wld/btl/battle.h"
#include "wld/btl/command.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/unit/btlunit.h"

namespace wld {
namespace btl {
namespace unit {
namespace party {

/** The level of the partner's moves: its pouch entry's (-1 before its first rank). */
inline s32 GetPartyWeaponLevel() {
    BTLUNIT* party = g_BattleWork->getParty();
    s32 id = g_BattleWork->getPartyId(party->m_Kind);
    return pouch::g_PouchData->party[id].lv;
}

/**
 * Adds the weapon called `name` to the command menu's list at entry `*num` (no item; the name's
 * message and the icon from the weapon) and counts it (the partners' MakeWeaponTable).
 */
inline void AddPartyWeapon(CommandWork* work, s32* num, const char* name) {
    work->m_Weapons[*num].m_ItemIndex = -1;
    strcpy(work->m_Weapons[*num].m_ItemId, "ITEM_NULL");
    work->m_Weapons[*num].m_Weapon = data::g_WeaponTable.Find(name);
    work->m_Weapons[*num].m_Enable = false;
    work->m_Weapons[*num].m_Icon = work->m_Weapons[*num].m_Weapon->m_Icon;
    strcpy(work->m_Weapons[*num].m_Name, work->m_Weapons[*num].m_Weapon->m_MsgName);
    (*num)++;
}

/** Adds entry `idx` of the partner's table `weapons` to the attacks of the command menu, switched off for now. */
inline void AddPartyWeapon(CommandWork* work, s32* num, const char** weapons, s32 idx) {
    work->m_Weapons[*num].m_ItemIndex = -1;
    strcpy(work->m_Weapons[*num].m_ItemId, "ITEM_NULL");
    work->m_Weapons[*num].m_Weapon = data::g_WeaponTable.Find(weapons[idx]);
    work->m_Weapons[*num].m_Enable = false;
    work->m_Weapons[*num].m_Icon = work->m_Weapons[*num].m_Weapon->m_Icon;
    strcpy(work->m_Weapons[*num].m_Name, work->m_Weapons[*num].m_Weapon->m_MsgName);
    (*num)++;
}

/**
 * The moves of a partner by level where the first is a name of its own and the others are in
 * `weapons` (at the indices of ranks 0, 1 and 2).
 */
// FAKE: always_inline: the original has its own copy of this in each partner's function.
__attribute__((always_inline)) inline void MakePartyWeaponTable(CommandWork* work, s32* num, const char* first,
                                                                const char** weapons, s32 lv0, s32 lv1, s32 lv2) {
    BTLUNIT* partyUnit = g_BattleWork->getParty();
    s32 partyId = g_BattleWork->getPartyId(partyUnit->m_Kind);
    s32 level = pouch::g_PouchData->party[partyId].lv;
    AddPartyWeapon(work, num, first);
    if (level >= 0) {
        AddPartyWeapon(work, num, weapons, lv0);
    }
    if (level >= 1) {
        AddPartyWeapon(work, num, weapons, lv1);
    }
    if (level >= 2) {
        AddPartyWeapon(work, num, weapons, lv2);
    }
}

/** The moves of a partner by level, all in `weapons`: the first always, one more for each rank. */
// FAKE: always_inline: the original has its own copy of this in each partner's function.
__attribute__((always_inline)) inline void MakePartyWeaponTable(CommandWork* work, s32* num, const char** weapons) {
    BTLUNIT* partyUnit = g_BattleWork->getParty();
    s32 partyId = g_BattleWork->getPartyId(partyUnit->m_Kind);
    s32 level = pouch::g_PouchData->party[partyId].lv;
    AddPartyWeapon(work, num, weapons, 0);
    if (level >= 0) {
        AddPartyWeapon(work, num, weapons, 1);
        if (level >= 1) {
            AddPartyWeapon(work, num, weapons, 2);
            if (level >= 2) {
                AddPartyWeapon(work, num, weapons, 3);
            }
        }
    }
}

/** The same where each rank is tested on its own (Flurrie, Yoshi). */
// FAKE: always_inline: the original has its own copy of this in each partner's function.
__attribute__((always_inline)) inline void MakePartyWeaponTableFlat(CommandWork* work, s32* num, const char** weapons) {
    BTLUNIT* partyUnit = g_BattleWork->getParty();
    s32 partyId = g_BattleWork->getPartyId(partyUnit->m_Kind);
    s32 level = pouch::g_PouchData->party[partyId].lv;
    AddPartyWeapon(work, num, weapons, 0);
    if (level >= 0) {
        AddPartyWeapon(work, num, weapons, 1);
    }
    if (level >= 1) {
        AddPartyWeapon(work, num, weapons, 2);
    }
    if (level >= 2) {
        AddPartyWeapon(work, num, weapons, 3);
    }
}

// The unit work slot of Goombella's that holds the step of her Tattle window
// (DICTIONARY_STEP_*).
const s32 CHRISTINE_WORK_DICTIONARY = 0;

/**
 * One step of the Tattle window that Goombella's _dictionary drives for the unit `id` and its target
 * `targetId` (the steps as mario::MarioDictionary's).
 */
void ChristineDictionary(u32 id, u32 targetId, u32 targetPartsId);
/** The message of the tattle of the unit with index `id`. */
as::string ChristineGetTattle(u32 id, s32 partsId);
/** Marks the kind of the unit `id` as tattled in the tattle log (the script function _monosiri_flag_on). */
void ChristineSetTattleFlag(u32 id);

/** The bodies of vivian_hide_start and vivian_hide_end. */
void VivianHideStart();
void VivianHideEnd();

/**
 * The body of _shot_move: one frame of the shot of the unit `id` at `angle` with `power`, its position and
 * speed back in `*x`, `*y`, `*z` and `*speed`; non-zero once it is over (the name invented after the script function).
 */
s32 ShotMove(bool isFirstCall, u32 id, s32 angle, s32 power, f32* x, f32* y, f32* z, f32* speed);

// The strength of Ms. Mowz's monochrome, 0 to 255 (mono_on raises it, mono_main applies it, ChuchurinaMonoOff
// lowers it).
// Kept (possibly original): hidden visibility, here and below: the original reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) f32 chuchurina_mono_alpha;

/**
 * The bodies of Ms. Mowz's mono_capture_event (the screen captured into the event filter and the part's model
 * drawn after the scene) and mono_off (the monochrome faded out, 2 once it is off). `id` is the unit of the
 * script.
 */
void ChuchurinaMonoCaptureEvent(u32 id);
s32 ChuchurinaMonoOff(u32 id);

/**
 * The bodies of btl_yoshi_yoroyoro_jump_calc_param (the unit's move to (x, y, z) over 180 frames: its speed
 * and frame count back in `*speed` and `*moveCount`) and btl_yoshi_yoroyoro_jump_move (one frame of the
 * wobbling move, 2 once it has arrived).
 */
s32 YoshiYoroyoroJumpCalcParam(u32 id, f32 x, f32 y, f32 z, f32* speed, f32* moveCount);
s32 YoshiYoroyoroJumpMove(bool isFirstCall, u32 id, f32 x, f32 y, f32 z, f32 speed, f32 moveCount);

}  // namespace party
}  // namespace unit
}  // namespace btl
}  // namespace wld
