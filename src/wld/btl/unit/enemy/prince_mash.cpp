// The battle unit data file enemy/prince_mash: fixed data for the battle data module (the unit
// kinds プリンス・マッシュ and its double, and the double's entry).

#include "math/vector.h"
#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {

/** The events of unit_prince_mush by index. */
data::BATTLEDATA prince_mash_data_table[] = {
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_ATTACK_DECLARE_EVENT, "attack_declare_event"},
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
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
    {BATTLEDATAINDEX_DMG_AVOID_DODGE, "avoid_dodge_event"},
    {BATTLEDATAINDEX_DMG_EVENT_WHEN_POSE_CHANGE, "damage_pose_event"},
    {BATTLEDATAINDEX_DMG_PREDEAD_EVENT, "predead_event"},
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "dead_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

/** The events of unit_prince_mush_bunshin by index. */
data::BATTLEDATA prince_mash_bunsin_data_table[] = {
    {BATTLEDATAINDEX_ATTACK_DECLARE_EVENT, "attack_declare_event"},
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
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
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_NULL, 0},
};

// The unit kind's entry (data/main_units.cpp registers it).
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
__attribute__((visibility("hidden"))) data::ENTRYUNIT entry_prince_mash = {
    "プリンス・マッシュの分身", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER, math::Vec3(-1000.0f, -1000.0f, -1000.0f)};

data::UNITFIXDATA unit_prince_mush("ENEMY_PRINCE_MASH_BASIC_PARAM", 0, "ENEMY_PRINCE_MASH_REGIST_STATUS", 1,
                                   "btl_prince_mash_parts", "prince_mash_init_event", prince_mash_data_table);

data::UNITFIXDATA unit_prince_mush_bunshin("ENEMY_PRINCE_MASH_BUNSIN_BASIC_PARAM", 0x400000,
                                           "ENEMY_PRINCE_MASH_REGIST_STATUS", 1, "btl_prince_mash_bunsin_parts",
                                           "prince_mash_bunsin_init_event", prince_mash_bunsin_data_table);

}  // namespace unit
}  // namespace btl
}  // namespace wld
