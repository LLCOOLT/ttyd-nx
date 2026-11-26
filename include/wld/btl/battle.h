#pragma once

// The battle in progress: the work object the battle code keeps behind wld::btl::g_BattleWork
// (no RTTI), with the table of battle units, and the lookup every btl native starts with.

#include <string>

#include "as/context.h"
#include "types.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/ac.h"
#include "wld/btl/audience.h"
#include "wld/btl/camera.h"
#include "wld/btl/command.h"
#include "wld/btl/constants.h"
#include "wld/btl/stage.h"
#include "wld/btl/unit/constants.h"

namespace wld {
namespace btl {

// Handles to the battle's objects (RTTI names).
namespace effect {
class EffectHandle;
}  // namespace effect
namespace item {
class ItemHandle;
}  // namespace item
namespace mobj {
class MobjHandle;
}  // namespace mobj
namespace ui {
class Manager;
}  // namespace ui

const s32 UNIT_MAX = 64;

// The BattleWork::m_BattleFlags bit that IsACMasterMode tests (no script constant).
const u32 BATTLE_FLAG_AC_MASTER = 0x200000;
// The BattleWork::m_BattleFlags bit that EnableBattleNoInterrupt checks before it sets BATTLEFLAG_NO_INTERRUPT
// (no script constant).
const u32 BATTLE_FLAG_UNINTERRUPTIBLE = 0x2000000;
// The BattleWork::m_BattleFlags bit that GuardOn and GuardOff set and clear.
const u32 BATTLE_FLAG_GUARD = 4;

// What the battle keeps for each side (BattleWork::m_Alliances, indexed by BTL_BELONG_*).
struct BattleAlliance {
    s32 m_FaceDirection;  // the direction the side's units face by default
    u8 pad_4[0xc - 0x4];
};

// BattleSetData::m_Flags.
const u32 BATTLESET_FLAG_USE_ITEM_OFFSET_POSITION = 0x400;
const u32 BATTLESET_FLAG_OBJECT_FALL_TUB_UNDEFAULT = 0x800;
const u32 BATTLESET_FLAG_BOSS = 0x20000000;

// The weapons of the background set's attacks (BattleSetData::m_BgSetAttack), by the belonging
// of the objects (BTLBGSETBELONG_*; the sides together use the set's own).
struct BgSetAttackData {
    // The stage the set belongs to (the btl native GetBattleSetStageName).
    const char* m_StageName;
    u8 pad_8[0x40 - 0x8];
    const char* m_WeaponA1P;
    const char* m_WeaponA1E;
    const char* m_WeaponA1;
    const char* m_WeaponBP;
    const char* m_WeaponBE;
    const char* m_WeaponB;
};

// The group of battle sets a set belongs to (BattleSetData::m_Group).
struct BattleSetGroup {
    // The group's id (the btl native GetBattleSetGroupId).
    const char* m_Id;
    u8 pad_8[0x24 - 0x8];
    // Which rate scales the star points of the group's units for their levels above Mario's
    // (btl::unit::GetExp: 0 to 2 for 1.0, 3 for 1.1, 4 for 1.3, more for 1.5).
    s32 m_ExpRate;
};

// The setup of the battle being fought (FieldBattleInfo::m_SetData).
struct BattleSetData {
    u8 pad_0[0x40];
    const BgSetAttackData* m_BgSetAttack;
    // BATTLESET_FLAG_*
    u32 m_Flags;
    u8 pad_4c[0x88 - 0x4c];
    const BattleSetGroup* m_Group;
    // The items each party member holds and had stolen ("ITEM_NULL" for none), by party number.
    std::string m_PossessionItem[8];
    u8 pad_150[0x250 - 0x150];
    std::string m_StolenItem[8];
};

// What the field passed to the battle (BattleWork::m_FieldBattleInfo). Only the members the
// natives use are mapped.
struct FieldBattleInfo {
    u8 pad_0[0x20];
    s32 m_FirstAttack;  // nonzero: the battle starts with a first strike
    u8 pad_24[0x28 - 0x24];
    BattleSetData* m_SetData;
    u8 pad_30[0x48c - 0x30];
    s32 m_StoredCoin;
    // Nonzero for a Glitz Pit match: the status window natives show and hide the arena's UI
    // with the status window.
    s32 m_ArenaMatch;
};

// A unit entered to run a data event after the reactions (BattleWork::m_AfterReactions).
struct AfterReaction {
    s32 m_UnitId;     // the unit's index, -1 for a free entry
    s32 m_DataIndex;  // the event's index in the unit's data table
};

class BattleWork {
public:
    // The unit with index `id`, or null.
    unit::BTLUNIT* getUnit(s32 id) {
        if (id >= 0 && id < UNIT_MAX) {
            return m_Units[id];
        }
        return nullptr;
    }

    // Switches the partner to the one chosen in the command menu; the new partner's unit, or null
    // (0x710044ba5c).
    unit::BTLUNIT* changeParty();

    // The index of the first unit of side `belong` and kind `kind`, or -1.
    s32 findUnit(s32 belong, s32 kind) {
        for (s32 i = 0; i < UNIT_MAX; i++) {
            unit::BTLUNIT* unit = m_Units[i];
            if (unit != nullptr && unit->m_Belong == belong && unit->m_KindId == kind) {
                return i;
            }
        }
        return -1;
    }

    // The pouch's party id of a partner's UNITKIND_* name, its lecture stand-in's included
    // (0x710044bd9c).
    s32 getPartyId(std::string kind);

    // Mario: the player's unit of KIND_ID_MARIO.
    unit::BTLUNIT* getMario() {
        for (s32 i = 0; i < UNIT_MAX; i++) {
            unit::BTLUNIT* unit = m_Units[i];
            if (unit != nullptr && unit->m_KindId == unit::KIND_ID_MARIO && unit->m_Belong == unit::BTL_BELONG_PLAYER) {
                return unit;
            }
        }
        return nullptr;
    }

    // The partner: the player's unit of KIND_ID_PARTY that is not a stand-in.
    unit::BTLUNIT* getParty() {
        for (s32 i = 0; i < UNIT_MAX; i++) {
            unit::BTLUNIT* unit = m_Units[i];
            if (unit != nullptr && !(unit->m_UnitFlags & unit::UNITFLAG_NoPartyCharactor) &&
                unit->m_KindId == unit::KIND_ID_PARTY && unit->m_Belong == unit::BTL_BELONG_PLAYER) {
                return unit;
            }
        }
        return nullptr;
    }

    u8 pad_0[0x2 - 0x0];
    // The field's music keeps playing in the battle (btl::SetContinueFieldBGM).
    bool m_ContinueFieldBGM;
    u8 pad_3[0x4 - 0x3];
    s32 m_Turn;
    u8 pad_8[0x14 - 0x8];
    BattleAlliance m_Alliances[3];
    unit::BTLUNIT* m_Units[UNIT_MAX];
    u8 pad_238[0x538 - 0x238];
    // The unit attacking now.
    s32 m_AttackUnitId;
    // The unit BTLID_LECTURE means.
    s32 m_LectureUnitId;
    // BATTLEFLAG_*
    u32 m_BattleFlags;
    u8 pad_544[0x54c - 0x544];
    s32 m_StoredExp;
    // The star points the display shows (ui::UIStarPoint counts it toward m_StoredExp) and the
    // time it has counted since.
    s32 m_ShownExp;    // 0x550
    f32 m_ExpCountTime;  // 0x554
    u8 pad_558[0x564 - 0x558];
    // BTLSEQ_PHASE_*
    s32 m_Phase;
    u8 pad_568[0x578 - 0x568];
    FieldBattleInfo* m_FieldBattleInfo;
    u8 pad_580[0x18e4 - 0x580];
    // What keeps the status window up (updateStatusWindow): the epilogue, a lecture, the system,
    // the script (btl::ui::StatusWindowOn/Off); and whether it shows the AP recovery.
    bool m_StatusWindowEpilogue;
    bool m_StatusWindowLecture;
    bool m_StatusWindowSystem;
    bool m_StatusWindowOn;
    bool m_StatusWindowAPRecovery;
    u8 pad_18e9[0x1d1c - 0x18e9];
    // Bit 0: the units keep their stay pose only after acting in confusion (the btl native
    // _check_pose_stay).
    u32 m_PoseStayFlags;
    u8 pad_1d20[0x1d40 - 0x1d20];
    u32 m_RenzokuJumpCount;
    u32 m_MarioAtItemUseCount;
    u32 m_MarioSpItemUseCount;
    u32 m_PartyAtItemUseCount;
    u32 m_PartySpItemUseCount;
    u8 pad_1d54[0x1da0 - 0x1d54];
    s32 m_SuccessCountAC;
    s32 m_FailedCountAC;
    u8 pad_1da8[0x1db0 - 0x1da8];
    // The units whose data event runs after the reactions of an attack (btl::unit
    // AfterReactionEntry); a unit is entered once, free entries have m_UnitId -1.
    AfterReaction m_AfterReactions[UNIT_MAX];
    u8 pad_1fb0[0x24a4 - 0x1fb0];
    // The turns Mario's jump, hammer and item commands stay disabled (DisableMarioCommand).
    s32 m_MarioJumpDisableTurn;
    s32 m_MarioHammerDisableTurn;
    s32 m_MarioItemDisableTurn;
    // What Mario's status display shows for STATUS_NO_JUMP and STATUS_NO_HAMMER.
    s32 m_MarioJumpDisableDisp;
    s32 m_MarioHammerDisableDisp;
    u8 pad_24b8[0x2548 - 0x24b8];
    // Nonzero when the action command of Frankly's lecture succeeded (CheckSacFrankliACResult).
    s32 m_SacFrankliACResult;
    u32 m_LectureFlags;
    u8 pad_2550[0x2554 - 0x2550];
    // The action-command master mode (BTLLECTURE_AC_MASTER_MODE_*) and the action chosen in it.
    s32 m_ACMasterSelectAction;
    s32 m_ACMasterMode;
    u8 pad_255c[0x2560 - 0x255c];
    f32 m_GameSpeed;
    u8 pad_2564[0x2568 - 0x2564];
    CommandWork* m_Command;
    AudienceWork* m_Audience;
    StageData* m_StageData;
    StageWork* m_StageWork;
    ACWork* m_AC;
    BattleCamera* m_Camera;
    u8 pad_2598[0x25c0 - 0x2598];
    ui::Manager* m_UIManager;

    // Shows or hides the status window by the m_StatusWindow* flags, and lowers the music while
    // something talks (0x710044cd10).
    void updateStatusWindow();
};

// The battle (0x7100ece680).
extern BattleWork* g_BattleWork;

// The index of the unit a script means by `id`: a unit index, or one of the unit::BTLID_* values
// resolved for the script running in `context` (0x7100451730).
s32 BattleTransID(as::Context* context, s64 id);

// Moves `pos` by `distance` on the XZ plane in direction `angle` (degrees, 0 along -Z, 90 along
// +X; 0x7100450c50).
void MovePos(f32 distance, f32 angle, math::Vec3& pos);

// Declares the attacks of every unit for the unit with index `index` (0x710046b570), and ends
// them (0x710046b860).
void BattleAttackDeclareAll(s32 index);
// Declares an attack on the part `parts` of the unit with index `*unit` (0x710046b3a0).
void BattleAttackDeclare(s32* unit, s32* parts);
void BattleAttackEndAll(s32 index);

// The unit the script running in `context` means by `id`, or null.
inline unit::BTLUNIT* GetUnit(as::Context* context, s32 id) {
    s32 index = BattleTransID(context, id);
    return g_BattleWork->getUnit(index);
}

// The unit a native's script means by `id`, or null.
inline unit::BTLUNIT* GetUnit(s32 id) {
    s32 index = BattleTransID(as::Context::current(), id);
    return g_BattleWork->getUnit(index);
}

}  // namespace btl
}  // namespace wld
