#pragma once

// What the levels of the battle's sequence and the command menu's tables share
// (src/wld/btl/seq_command.cpp; GameCube TTYD's battle_seq.c and battle_seq_command.c).

#include <string>

#include "as/handle.h"
#include "types.h"
#include "wld/btl/unit/btlunit.h"

namespace wld {
namespace btl {
namespace data {
struct WEAPON;
}  // namespace data
namespace unit {

// The value of entry `index` of the unit's data table, with its type (the integer 0 when the
// table has no such entry).
inline UnitWork FindUnitData(BTLUNIT* unit, s32 index) {
    const data::BATTLEDATA* entry = unit->m_DataTable;
    if (entry != nullptr) {
        for (; entry->m_Index != 0; entry++) {
            if (entry->m_Index == index) {
                return entry->m_Data;
            }
        }
    }
    UnitWork work;
    work.m_Type = UNITWORK_INT;
    work.m_Value.i = 0;
    return work;
}

// Runs the unit's phase event, or its unison phase event (0x710071f9a0; not named in main;
// GameCube TTYD's BattleRunPhaseEvent).
as::ContextHandle RunPhaseEvent(BTLUNIT* unit, bool unison);
// The FP the unit's use of `weapon` takes (0x710071bfb0; not named in main).
s32 GetWeaponFp(BTLUNIT* unit, data::WEAPON* weapon);
}  // namespace unit

// A partner the command menu shows: its kind, the message of its command, its icon and the help
// message of the partner change.
struct PartyCommandData {
    std::string m_Kind;
    const char* m_Command;
    const char* m_Icon;
    const char* m_Help;
};
const s32 PARTY_COMMAND_NUM = 8;

// The Yoshi's icons by its colour, 1 to 6 (0x7100edd340).
extern const char* const g_YoshiColorIcons[6];

// The weapons of the operation menu's Charge and Super Charge (Mario's, the partner's: "_P") and
// of the Double and Triple Dip (0x7100ecc258-0x7100ecc280; names invented).
extern const char* g_WeaponNormalCharge;
extern const char* g_WeaponNormalChargeP;
extern const char* g_WeaponSuperCharge;
extern const char* g_WeaponSuperChargeP;
extern const char* g_Weapon2kaiItem;
extern const char* g_Weapon3kaiItem;

// BTLUNIT::m_MultiItemState as the phase's moves use it (GameCube TTYD's moveState): free, a
// position change, done for the phase.
const s32 UNIT_MOVE_STATE_NORMAL = 0;
const s32 UNIT_MOVE_STATE_POSITION_CHANGE = 1;
const s32 UNIT_MOVE_STATE_DONE = 0xb;

// The BTLUNIT::m_Token bits that last over the moves (the GameCube release's persistent token
// and its rally wink).
const u32 UNITTOKEN_KEEP_MASK = 0x80002000;

// BattleWork::m_BattleFlags2: the status display is up and waits, and the act is over.
const u32 BATTLEFLAG2_STATUS_DISP = 1;
const u32 BATTLEFLAG2_STATUS_WAIT = 2;
const u32 BATTLEFLAG2_ACT_END = 8;

// BattleWork::m_BattleFlags bit that keeps the countdown from ending the battle (CommandWork::seqAct).
const u32 BATTLEFLAG_NO_TIME_UP = 0x1000000;
// BATTLEFLAG_* bit the end of the act clears (meaning not traced).
const u32 BATTLEFLAG_LECTURE_SAC_END = 0x2000;

// PouchData::majinaiUsed of Merlee's defence charm.
const u8 MAJINAI_DEFENCE_UP = 2;

// WEAPON::m_TargetFlags: which side the weapon aims at (a confused unit's are swapped).
const u32 WEAPON_TARGET_FLAG_SIDE_MASK = 0x300;
const u32 WEAPON_TARGET_FLAG_SIDE_OWN = 0x100;
const u32 WEAPON_TARGET_FLAG_SIDE_OTHER = 0x200;
// WEAPON::m_AttackFlags: the weapon can aim at both sides; the cursor starts on the last target
// of the unit's own side instead of the first of the other.
const u32 WEAPON_ATTACK_FLAG_SELECT_SIDE_MASK = 0x30000000;
const u32 WEAPON_ATTACK_FLAG_SELECT_OWN_LAST = 0x10000000;

// The fade in msec of the noise loop when a phase starts (0x7100eca828).
extern s32 g_AudienceNoizeFadeTime;

// Whether the action command master mode `mode` counts the moves of the party.
inline bool IsACMasterMoveCounted(u32 mode) {
    return mode < 0x21 && ((1ULL << mode) & 0x100010001ULL) != 0;
}

}  // namespace btl
}  // namespace wld

namespace ui {
namespace hud {
// Shows both HPs of the status window the same size again (0x7100968d40).
void StatusHpDefault();
}  // namespace hud
}  // namespace ui
