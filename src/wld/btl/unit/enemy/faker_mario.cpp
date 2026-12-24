// The battle unit data file enemy/faker_mario (Doopliss as Mario, the second fight of chapter 4): fixed data for the
// battle data module, and the values of Mario's partners that he keeps while they fight on his side.

#include "wld/btl/battle.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/enemy/enemy.h"
#include "wld/btl/unit/unit_fix_data.h"
#include "wld/btl/work.h"

namespace wld {
namespace btl {

namespace unit {
namespace enemy {

data::ENTRYUNIT entry_gullible_christine = {"だまされクリスチーヌ", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER,
                                            math::Vec3(1000.0f, 0.0f, 1000.0f)};

data::ENTRYUNIT entry_gullible_nokotarou = {"だまされノコタロウ", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER,
                                            math::Vec3(1000.0f, 0.0f, 1000.0f)};

data::ENTRYUNIT entry_gullible_clauda = {"だまされクラウダ", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER,
                                         math::Vec3(1000.0f, 0.0f, 1000.0f)};

data::ENTRYUNIT entry_gullible_yoshi = {"だまされチビヨッシー", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER,
                                        math::Vec3(1000.0f, 0.0f, 1000.0f)};

/** The unit's events by index. */
data::BATTLEDATA faker_mario_data_table[] = {
    {BATTLEDATAINDEX_DMG_PREDEAD_EVENT, "predead_event_fmario"},
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "dead_event_fmario"},
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_faker_mario("ENEMY_FAKER_MARIO_BASIC_PARAM", UNITATTR_NULL, "ENEMY_FAKER_MARIO_REGIST_STATUS",
                                   1, "fakerMario_parts", "fakerMario_init_event", faker_mario_data_table);

/** The entry of the fake Mario's table for the gullible partner `party` (null for another kind). */
// FAKE: always_inline: the original has its own copy in both functions.
__attribute__((always_inline)) static inline FakerParam* GetFakerParam(BTLUNIT* unit, BTLUNIT* party) {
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

/**
 * The partner `partyId` takes back its size, statuses, disabled commands, HP and FP from the fake Mario `id`'s
 * table (the script function _load_param).
 */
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

/**
 * The partner `partyId` gives its size, statuses, disabled commands, HP and FP to the fake Mario `id`'s table
 * (the script function _save_param).
 */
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
