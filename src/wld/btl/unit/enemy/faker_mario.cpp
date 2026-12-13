// The battle unit data file enemy/faker_mario: fixed data for the battle data module, and the
// fake Mario's table of his gullible partners' values.

#include "wld/btl/battle.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/enemy/enemy.h"
#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {

// Defined in work.cpp (inlined at the link, after the null tests here are formed).
unit::BTLUNIT* BattleGetUnitPtr(BattleWork* work, s32 id);

namespace unit {
namespace enemy {

data::ENTRYUNIT entry_gullible_christine = {"だまされクリスチーヌ", 1, 0x4000004, math::Vec3(1000.0f, 0.0f, 1000.0f)};

data::ENTRYUNIT entry_gullible_nokotarou = {"だまされノコタロウ", 1, 0x4000004, math::Vec3(1000.0f, 0.0f, 1000.0f)};

data::ENTRYUNIT entry_gullible_clauda = {"だまされクラウダ", 1, 0x4000004, math::Vec3(1000.0f, 0.0f, 1000.0f)};

data::ENTRYUNIT entry_gullible_yoshi = {"だまされチビヨッシー", 1, 0x4000004, math::Vec3(1000.0f, 0.0f, 1000.0f)};

data::BATTLEDATA faker_mario_data_table[] = {
    {51, "predead_event_fmario"},
    {52, "dead_event_fmario"},
    {62, "btldefaultevt_Reaction"},
    {0, 0},
};

data::UNITFIXDATA unit_faker_mario("ENEMY_FAKER_MARIO_BASIC_PARAM", 0, "ENEMY_FAKER_MARIO_REGIST_STATUS", 1,
                                   "fakerMario_parts", "fakerMario_init_event", faker_mario_data_table);

// The entry of the fake Mario's table for the gullible partner `party` (null for another kind).
__attribute__((always_inline)) /* FAKE */ static inline FakerParam* GetFakerParam(BTLUNIT* unit, BTLUNIT* party) {
    FakerParam* params = static_cast<FakerParam*>(unit->m_KindWork);
    if (party->m_Kind == "UNITKIND_ENEMY_GULLIBLE_CHRISTINE") {
        return &params[0];
    }
    if (party->m_Kind == "UNITKIND_ENEMY_GULLIBLE_NOKOTAROU") {
        return &params[1];
    }
    if (party->m_Kind == "UNITKIND_ENEMY_GULLIBLE_CLAUDA") {
        return &params[2];
    }
    if (party->m_Kind == "UNITKIND_ENEMY_GULLIBLE_YOSHI") {
        return &params[3];
    }
    return nullptr;
}

// The partner `partyId` takes back its size, statuses, disabled commands, HP and FP from the
// fake Mario `id`'s table (the native _load_param).
// 0x710070cb70
void FakerMarioLoadParam(u32 id, u32 partyId) {
    BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, id);
    BTLUNIT* party = BattleGetUnitPtr(g_BattleWork, partyId);
    FakerParam* param = GetFakerParam(unit, party);
    party->m_StatusMg = param->m_Size;
    party->m_BaseStatusMg = param->m_Size;
    party->m_StatusFlags = param->m_StatusFlags;
    party->m_SkillDisableTurn = param->m_SkillDisableTurn;
    party->m_ItemDisableTurn = param->m_ItemDisableTurn;
    party->m_Status = param->m_Status;
    party->m_MaxHp = param->m_MaxHp;
    party->m_Hp = param->m_Hp;
    party->m_MaxFp = param->m_MaxFp;
    party->m_Fp = param->m_Fp;
}

// The partner `partyId` gives its size, statuses, disabled commands, HP and FP to the fake Mario
// `id`'s table (the native _save_param).
// 0x710070cd30
void FakerMarioSaveParam(u32 id, u32 partyId) {
    BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, id);
    BTLUNIT* party = BattleGetUnitPtr(g_BattleWork, partyId);
    FakerParam* param = GetFakerParam(unit, party);
    param->m_Size = party->m_BaseStatusMg;
    param->m_StatusFlags = party->m_StatusFlags;
    param->m_SkillDisableTurn = party->m_SkillDisableTurn;
    param->m_ItemDisableTurn = party->m_ItemDisableTurn;
    param->m_Status = party->m_Status;
    param->m_MaxHp = party->m_MaxHp;
    param->m_Hp = party->m_Hp;
    param->m_MaxFp = party->m_MaxFp;
    param->m_Fp = party->m_Fp;
}

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
