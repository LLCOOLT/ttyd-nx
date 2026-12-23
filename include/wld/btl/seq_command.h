#pragma once

// What the levels of the battle's sequence and the command menu's tables share
// (src/wld/btl/seq_command.cpp; GameCube TTYD's battle_seq.c and battle_seq_command.c).

#include <string>

#include "as/handle.h"
#include "types.h"
#include "wld/btl/command.h"
#include "wld/btl/seq/constants.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"

namespace wld {
namespace btl {
namespace data {
struct WEAPON;
}  // namespace data
namespace unit {

// The value of entry `index` of the unit's data table, with its type (the integer 0 when the
// table has no such entry).
UnitWork FindUnitData(BTLUNIT* unit, s32 index);

}  // namespace unit

class BattleWork;

// Whether the action command master mode offers a class of `mask` (BattleWork::m_ACMasterSelectAction).
// FAKE (docs/FAKES.md): main has no function of its own for it; it is defined in another unit
// (src/wld/btl/work.cpp) so that CommandWork::makeACMasterActClassTable's first two tests are inlined
// only after the link.
bool IsACMasterSelectAction(BattleWork* wp, u32 mask);

// A partner the command menu shows: its kind, the message of its command, its icon and the help
// message of the partner change.
struct PartyCommandData {
    std::string m_Kind;
    const char* m_Command;
    const char* m_Icon;
    const char* m_Help;
};
const s32 PARTY_COMMAND_NUM = 8;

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

// The cursor of the menu of class or kind `kind` (ACTCLASS_*, ACTKIND_SPECIAL, ACTKIND_SELECT_ACT_CLASS) for
// `unit`, or null. The case order is the order main hoists the cursors' addresses in (CommandWork::commandInput).
inline CommandCursor* GetMenuCursor(CommandWork* command, s32 kind, unit::BTLUNIT* unit) {
    switch (kind) {
    case ACTKIND_SELECT_ACT_CLASS:
        if (unit->m_KindId == unit::KIND_ID_MARIO) {
            return &command->m_MarioActClass;
        }
        return &command->m_PartyActClass;
    case seq::ACTCLASS_JUMP:
        return &command->m_JumpCursor;
    case seq::ACTCLASS_HAMMER:
        return &command->m_HammerCursor;
    case seq::ACTCLASS_ITEM:
        return &command->m_ItemCursor;
    case seq::ACTCLASS_MULTI_ITEM:
        return &command->m_MultiItemCursor;
    case seq::ACTCLASS_SUPER_ACTION:
        return &command->m_SuperActionCursor;
    case seq::ACTCLASS_OPERATION:
        if (unit->m_KindId == unit::KIND_ID_MARIO) {
            return &command->m_MarioOperation;
        }
        return &command->m_PartyOperation;
    case seq::ACTCLASS_PARTY_TECH:
        return &command->m_PartyTechCursor;
    case seq::ACTCLASS_CHANGE_PARTY:
        return &command->m_ChangePartyCursor;
    case ACTKIND_SPECIAL:
        return &command->m_SpecialCursor;
    }
    return nullptr;
}

}  // namespace btl
}  // namespace wld

namespace ui {
namespace hud {
// Shows both HPs of the status window the same size again (0x7100968d40).
void StatusHpDefault();
}  // namespace hud
}  // namespace ui
