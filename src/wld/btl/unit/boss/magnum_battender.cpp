// The battle unit data file boss/magnum_battender (Magnus von Grapple and his fists): fixed data for the
// battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

data::ENTRYUNIT entry_rocket_punch = {"マグナムバッテンダーのロケットパンチ", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER,
                                      math::Vec3(-1000.0f, -1000.0f, -1000.0f)};

/** The events of unit_rocket_punch by index. */
data::BATTLEDATA rocket_punch_data_table[] = {
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "arm_dead_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

/** The events of unit_magnum_battender by index. */
data::BATTLEDATA magnum_battender_data_table[] = {
    {BATTLEDATAINDEX_DMG_PREDEAD_EVENT, "predead_event"},
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "dead_event"},
    {BATTLEDATAINDEX_DMG_KAITEN_HAMMER, "kaiten_hammer_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_FIRE_EVENT, "counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_ICE_EVENT, "counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_THUNDER_EVENT, "counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_MINE_EVENT, "counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_BOMB_EVENT, "counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_POISON_EVENT, "counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_BIRIBIRI_EVENT, "counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_COUNTER_EVENT, "counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_BOMB_COUNTER_EVENT, "counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_COUNTER_AC_EVENT, "counter_damage_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_magnum_battender("ENEMY_MAGNUM_BATTENDER_BASIC_PARAM", UNITATTR_NULL,
                                        "ENEMY_MAGNUM_BATTENDER_REGIST_STATUS", 2, "bossMagnumBattender_parts",
                                        "bossMagnumBattender_init_event", magnum_battender_data_table);

data::UNITFIXDATA unit_rocket_punch("ENEMY_ROCKET_PUNCH_BASIC_PARAM", UNITATTR_Fly,
                                    "ENEMY_ROCKET_PUNCH_REGIST_STATUS", 1, "bossMagnumBattender_parts_r",
                                    "bossMagnumBattender_init_event_r", rocket_punch_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
