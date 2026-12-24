// The battle unit data file enemy/gold_chorobon (Gold Fuzzy): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::ENTRYUNIT entry_chorogun = {"しゅうだんチョロボン", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER,
                                  math::Vec3(75.0f, 0.0f, 0.0f)};

/** The unit's events by index. */
data::BATTLEDATA gold_chorobon_data_table[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_DMG_COUNTER_THORN_HEAD_EVENT, "gold_chorobon_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_THORN_SIDE_EVENT, "gold_chorobon_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_THORN_FRONT_EVENT, "gold_chorobon_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_FIRE_EVENT, "gold_chorobon_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_ICE_EVENT, "gold_chorobon_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_THUNDER_EVENT, "gold_chorobon_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_MINE_EVENT, "gold_chorobon_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_BOMB_EVENT, "gold_chorobon_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_POISON_EVENT, "gold_chorobon_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_BIRIBIRI_EVENT, "gold_chorobon_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_COUNTER_EVENT, "gold_chorobon_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_BOMB_COUNTER_EVENT, "gold_chorobon_counter_damage_event"},
    {BATTLEDATAINDEX_DMG_COUNTER_COUNTER_AC_EVENT, "gold_chorobon_counter_damage_event"},
    {BATTLEDATAINDEX_ATTACK_DECLARE_EVENT, "gold_chorobon_attack_declare_event"},
    {BATTLEDATAINDEX_ATTACK_END_EVENT, "gold_chorobon_attack_end_event"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_gold_chorobon("ENEMY_GOLD_CHOROBON_BASIC_PARAM", UNITATTR_Leader,
                                     "ENEMY_GOLD_CHOROBON_REGIST_STATUS", 1, "goldChorobon_parts",
                                     "goldChorobon_init_event", gold_chorobon_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
