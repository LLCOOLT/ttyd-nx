// The battle unit data file enemy/barriern_custom (X-Yux): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::ENTRYUNIT entry_barriern_satellite_custom = {"プチバリアンカスタム", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER,
                                                   math::Vec3(1000.0f, 0.0f, 1000.0f)};

/** The unit's events by index. */
data::BATTLEDATA barriern_custom_data_table[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction_Barriern"},
    {BATTLEDATAINDEX_DMG_SUBEVENT_DEAD_EVENT_BEFORE, "barriern_dead_event"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "barriern_dmg_first_attack_pos"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_barriern_custom("ENEMY_BARRIERN_CUSTOM_BASIC_PARAM", UNITATTR_Fly,
                                       "ENEMY_BARRIERN_CUSTOM_REGIST_STATUS", 9, "barriernCustom_parts",
                                       "barriernCustom_init_event", barriern_custom_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
