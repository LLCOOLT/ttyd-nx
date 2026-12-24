// The battle unit data file enemy/flower_chorobon (Flower Fuzzy): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA flower_chorobon_data_table[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_DMG_COUNTER_THORN_SIDE_EVENT, "chorobon_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_THORN_FRONT_EVENT, "chorobon_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_FIRE_EVENT, "chorobon_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_ICE_EVENT, "chorobon_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_THUNDER_EVENT, "chorobon_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_MINE_EVENT, "chorobon_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_BOMB_EVENT, "chorobon_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_POISON_EVENT, "chorobon_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_BIRIBIRI_EVENT, "chorobon_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_COUNTER_EVENT, "chorobon_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_BOMB_COUNTER_EVENT, "chorobon_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_COUNTER_AC_EVENT, "chorobon_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_ATTACK_DECLARE_EVENT, "chorobon_attack_declare_event"},
    {BATTLEDATAINDEX_ATTACK_END_EVENT, "chorobon_attack_end_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_flower_chorobon("ENEMY_FLOWER_CHOROBON_BASIC_PARAM", UNITATTR_Leader,
                                       "ENEMY_FLOWER_CHOROBON_REGIST_STATUS", 1, "flowerChorobon_parts",
                                       "flowerChorobon_init_event", flower_chorobon_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
