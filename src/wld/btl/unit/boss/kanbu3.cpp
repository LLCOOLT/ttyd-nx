// The battle unit data file boss/kanbu3 (Lord Crump in chapter 5): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

data::ENTRYUNIT entry_kenkyu = {"軍団ザコ魔法使い", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER,
                                math::Vec3(-1000.0f, -1000.0f, -1000.0f)};

data::ENTRYUNIT entry_group1 = {"集団軍団ザコ１", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER,
                                math::Vec3(-1000.0f, -1000.0f, -1000.0f)};

data::ENTRYUNIT entry_group2 = {"集団軍団ザコ２", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER,
                                math::Vec3(-1000.0f, -1000.0f, -1000.0f)};

data::ENTRYUNIT entry_group3 = {"集団軍団ザコ３", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER,
                                math::Vec3(-1000.0f, -1000.0f, -1000.0f)};

/** The events of unit_kanbu3 by index. */
data::BATTLEDATA kanbu3_data_table[] = {
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "dead_event"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_NULL, 0},
};

/** The unit's second table of events by index; the scripts choose it by its name. */
data::BATTLEDATA bossKanbu3_data_table2[] = {
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_DMG_COUNTER_FIRE_EVENT, "bossKanbu3_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_ICE_EVENT, "bossKanbu3_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_THUNDER_EVENT, "bossKanbu3_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_MINE_EVENT, "bossKanbu3_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_BOMB_EVENT, "bossKanbu3_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_POISON_EVENT, "bossKanbu3_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_BIRIBIRI_EVENT, "bossKanbu3_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_COUNTER_EVENT, "bossKanbu3_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_BOMB_COUNTER_EVENT, "bossKanbu3_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_COUNTER_AC_EVENT, "bossKanbu3_counter_damage_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_kanbu3("ENEMY_KANBU3_BASIC_PARAM", UNITATTR_NULL, "ENEMY_KANBU3_REGIST_STATUS", 1,
                              "bossKanbu3_parts", "bossKanbu3_init_event", kanbu3_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
