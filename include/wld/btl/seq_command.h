#pragma once

// What the levels of the battle's sequence and the command menu's tables share
// (src/wld/btl/seq_command.cpp; GameCube TTYD's battle_seq.c and battle_seq_command.c).

#include <string>

#include "as/handle.h"
#include "types.h"
#include "wld/btl/battle.h"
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

/**
 * The value of entry `index` of the unit's data table, with its type (the integer 0 when the
 * table has no such entry).
 */
UnitWork FindUnitData(BTLUNIT* unit, s32 index);

}  // namespace unit

class BattleWork;

/** Whether the action command master mode offers a class of `mask` (BattleWork::m_ACMasterSelectAction). */
// FAKE: the original has no function of its own for it. It is in another file (src/wld/btl/work.cpp), so that
// the compiler inlines it late.
bool IsACMasterSelectAction(BattleWork* wp, u32 mask);

/**
 * A partner the command menu shows: its kind, the message of its command, its icon and the help
 * message of the partner change.
 */
struct PartyCommandData {
    std::string m_Kind;
    const char* m_Command;
    const char* m_Icon;
    const char* m_Help;
};
const s32 PARTY_COMMAND_NUM = 8;

// The weapons of the operation menu's Charge and Super Charge (Mario's, the partner's: "_P") and of the
// Double and Triple Dip (names invented).
extern const char* g_WeaponNormalCharge;
extern const char* g_WeaponNormalChargeP;
extern const char* g_WeaponSuperCharge;
extern const char* g_WeaponSuperChargeP;
extern const char* g_Weapon2kaiItem;
extern const char* g_Weapon3kaiItem;

// BTLUNIT::m_MultiItemState: what the unit's act does to its moves (GameCube TTYD's moveState). Only an act
// that ends in NORMAL, or with the last item of a Double or Triple Dip, uses up a move.
const s32 UNIT_MOVE_STATE_NORMAL = 0;
const s32 UNIT_MOVE_STATE_POSITION_CHANGE = 1;  // Mario and the partner change places
const s32 UNIT_MOVE_STATE_QUICK_CHANGE = 3;     // a partner change with the Quick Change badge
const s32 UNIT_MOVE_STATE_AUDIENCE_ACT = 4;     // an attack on the audience, or a present from it
const s32 UNIT_MOVE_STATE_MONOSIRI = 5;         // reads the list of tattles
const s32 UNIT_MOVE_STATE_TRIPLE_DIP_1 = 6;     // the items of a Triple Dip, then of a Double Dip
const s32 UNIT_MOVE_STATE_TRIPLE_DIP_2 = 7;
const s32 UNIT_MOVE_STATE_TRIPLE_DIP_3 = 8;
const s32 UNIT_MOVE_STATE_DOUBLE_DIP_1 = 9;
const s32 UNIT_MOVE_STATE_DOUBLE_DIP_2 = 10;
const s32 UNIT_MOVE_STATE_DONE = 11;  // no move left in this phase
// How many states the two badges have, from UNIT_MOVE_STATE_TRIPLE_DIP_1 on.
const s32 UNIT_MOVE_STATE_DIP_NUM = 5;

// BTLUNIT::m_AttackEventMode: how CommandWork::seqAct runs the act that was chosen.
// The status window stays up during the act.
const u32 ATTACK_EVENT_MODE_KEEP_STATUS = 0x1;
// Confusion and electricity do not get in the way.
const u32 ATTACK_EVENT_MODE_CERTAIN = 0x2;
// The unit of kind UNITKIND_MARIO_ETC that goes with this one follows it during the act too (BTLUNIT::disp).
const u32 ATTACK_EVENT_MODE_ETC_FOLLOW = 0x4;
// The end of hiding with Vivian; it runs as with ATTACK_EVENT_MODE_CERTAIN.
const u32 ATTACK_EVENT_MODE_HIDE = 0x10;

// The BTLUNIT::m_Token bits that last over the moves (the GameCube release's persistent token
// and its rally wink).
const u32 UNITTOKEN_KEEP_MASK = 0x80002000;

// BattleWork::m_BattleFlags bit that keeps the countdown from ending the battle (CommandWork::seqAct).
const u32 BATTLEFLAG_NO_TIME_UP = 0x1000000;
// BATTLEFLAG_* bit: the act ends as one of Mario's does, waiting for every event, whoever acts. The end of
// the act clears it.
const u32 BATTLEFLAG_LECTURE_SAC_END = 0x2000;

// The fade in msec of the noise loop when a phase starts.
extern s32 g_AudienceNoizeFadeTime;

/**
 * The cursor of the menu of class or kind `kind` (ACTCLASS_*, ACTKIND_SPECIAL, ACTKIND_SELECT_ACT_CLASS) for
 * `unit`, or null.
 */
inline CommandCursor* GetMenuCursor(CommandWork* command, s32 kind, unit::BTLUNIT* unit) {
    switch (kind) {
    case ACTKIND_SELECT_ACT_CLASS:
        if (unit->m_KindId == UNITKIND_MARIO) {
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
        if (unit->m_KindId == UNITKIND_MARIO) {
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
/** Shows both HPs of the status window the same size again. */
void StatusHpDefault();
}  // namespace hud
}  // namespace ui
