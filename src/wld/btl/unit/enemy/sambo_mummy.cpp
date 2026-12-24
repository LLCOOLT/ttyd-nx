// The battle unit data file enemy/sambo_mummy (Poison Pokey): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::ENTRYUNIT sambo_mummy_entry_sambo = {"サンボ", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER,
                                           math::Vec3(-1000.0f, -1000.0f, -1000.0f)};

data::ENTRYUNIT entry_sambo_mummy = {"サンボマミー", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER,
                                     math::Vec3(-1000.0f, -1000.0f, -1000.0f)};

/** The unit's events by index. */
data::BATTLEDATA sambo_mummy_data_table[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction_Sambo"},
    {BATTLEDATAINDEX_DMG_AVOID_COUNTER_THORN_HEAD, "dmg_avoid_counter_thorn_side_event"},
    {BATTLEDATAINDEX_DMG_AVOID_COUNTER_THORN_SIDE, "dmg_avoid_counter_thorn_side_event"},
    {BATTLEDATAINDEX_DMG_KAITEN_HAMMER_INVOLVED, "damage_event_bodylost"},
    {BATTLEDATAINDEX_DMG_KAITEN_HAMMER, "damage_event_bodylost_blow"},
    {BATTLEDATAINDEX_DMG_SHELL_ATTACK, "damage_event_bodylost"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_DMG_SWALLOW_SAMBO_BODY, "damage_swallow_body"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_sambo_mummy("ENEMY_SAMBO_MUMMY_BASIC_PARAM", UNITATTR_NULL, "ENEMY_SAMBO_MUMMY_REGIST_STATUS",
                                   5, "samboMummy_parts", "samboMummy_init_event", sambo_mummy_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
