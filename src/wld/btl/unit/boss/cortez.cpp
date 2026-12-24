// The battle unit data file boss/cortez (Cortez): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

data::ENTRYUNIT entry_claw = {"コルテスの爪", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER,
                              math::Vec3(1000.0f, 0.0f, 1000.0f)};

data::ENTRYUNIT entry_rapier = {"コルテスのレイピア", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER,
                                math::Vec3(1000.0f, 0.0f, 1000.0f)};

data::ENTRYUNIT entry_sword = {"コルテスのソード", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER,
                               math::Vec3(1000.0f, 0.0f, 1000.0f)};

data::ENTRYUNIT entry_saber = {"コルテスのサーベル", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER,
                               math::Vec3(1000.0f, 0.0f, 1000.0f)};

/** The unit's events by index. */
data::BATTLEDATA cortez_data_table[] = {
    {BATTLEDATAINDEX_DMG_DEFAULT_EVENT, "cortez_damage_sub_event"},
    {BATTLEDATAINDEX_DMG_PREDEAD_EVENT, "cortez_predead_event"},
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "cortez_dead_event"},
    {BATTLEDATAINDEX_ORIGINAL, "mode2_honeduka_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_COUNTER_AC_EVENT, "cortez_ac_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_AVOID_COUNTER_THORN_SIDE, "avoid_thorn_event"},
    {BATTLEDATAINDEX_DMG_AVOID_COUNTER_THORN_HEAD, "avoid_thorn_event"},
    {BATTLEDATAINDEX_RECOVERY_EVENT, "cortez_recovery_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_cortez("ENEMY_CORTEZ_BASIC_PARAM", UNITATTR_NoSpin, "ENEMY_CORTEZ_REGIST_STATUS", 19,
                              "bossCortez_parts", "bossCortez_init_event", cortez_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
