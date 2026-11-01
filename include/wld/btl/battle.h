#pragma once

// The battle in progress: the work object the battle code keeps behind wld::btl::g_BattleWork
// (no RTTI), with the table of battle units, and the lookup every btl native starts with.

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

const s32 UNIT_MAX = 64;

// What the battle keeps for each side (BattleWork::m_Alliances, indexed by BTL_BELONG_*).
struct BattleAlliance {
    s32 m_FaceDirection;  // the direction the side's units face by default
    u8 pad_4[0xc - 0x4];
};

// What the field passed to the battle (BattleWork::m_FieldBattleInfo). Only the members the
// natives use are mapped.
struct FieldBattleInfo {
    u8 pad_0[0x20];
    s32 m_FirstAttack;  // nonzero: the battle starts with a first strike
    u8 pad_24[0x48c - 0x24];
    s32 m_StoredCoin;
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

    u8 pad_0[0x4 - 0x0];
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
    u8 pad_550[0x564 - 0x550];
    // BTLSEQ_PHASE_*
    s32 m_Phase;
    u8 pad_568[0x578 - 0x568];
    FieldBattleInfo* m_FieldBattleInfo;
    u8 pad_580[0x1d40 - 0x580];
    u32 m_RenzokuJumpCount;
    u32 m_MarioAtItemUseCount;
    u32 m_MarioSpItemUseCount;
    u32 m_PartyAtItemUseCount;
    u32 m_PartySpItemUseCount;
    u8 pad_1d54[0x1da0 - 0x1d54];
    s32 m_SuccessCountAC;
    s32 m_FailedCountAC;
    u8 pad_1da8[0x254c - 0x1da8];
    u32 m_LectureFlags;
    u8 pad_2550[0x2560 - 0x2550];
    f32 m_GameSpeed;
    u8 pad_2564[0x2568 - 0x2564];
    CommandWork* m_Command;
    AudienceWork* m_Audience;
    StageData* m_StageData;
    StageWork* m_StageWork;
    ACWork* m_AC;
    BattleCamera* m_Camera;
};

// The battle (0x7100ece680).
extern BattleWork* g_BattleWork;

// The index of the unit a script means by `id`: a unit index, or one of the unit::BTLID_* values
// resolved for the script running in `context` (0x7100451730).
s32 BattleTransID(as::Context* context, s64 id);

// Declares the attacks of every unit for the unit with index `index` (0x710046b570), and ends
// them (0x710046b860).
void BattleAttackDeclareAll(s32 index);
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
