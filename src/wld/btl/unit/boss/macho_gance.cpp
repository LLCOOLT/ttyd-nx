// The battle unit data file boss/macho_gance (Macho Grubba): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

/** The unit's events by index. */
data::BATTLEDATA macho_gance_data_table[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_DMG_PREDEAD_EVENT, "predead_event"},
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "dead_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_COUNTER_AC_EVENT, "macho_gance_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_THORN_HEAD_EVENT, "macho_gance_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_THORN_FRONT_EVENT, "macho_gance_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_THORN_SIDE_EVENT, "macho_gance_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_FIRE_EVENT, "macho_gance_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_ICE_EVENT, "macho_gance_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_THUNDER_EVENT, "macho_gance_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_MINE_EVENT, "macho_gance_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_BOMB_EVENT, "macho_gance_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_POISON_EVENT, "macho_gance_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_BIRIBIRI_EVENT, "macho_gance_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_COUNTER_EVENT, "macho_gance_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_BOMB_COUNTER_EVENT, "macho_gance_counter_damage_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_macho_gance("ENEMY_MACHO_GANCE_BASIC_PARAM", UNITATTR_NULL, "ENEMY_MACHO_GANCE_REGIST_STATUS",
                                   1, "bossMachoGance_parts", "bossMachoGance_init_event", macho_gance_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
