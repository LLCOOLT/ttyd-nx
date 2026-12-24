// The battle unit data file boss/majolyne_las (Beldam in chapter 8): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

/** The unit's events by index. */
data::BATTLEDATA majolyne4_data_table[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "dead_event"},
    {BATTLEDATAINDEX_DMG_PREDEAD_EVENT, "bossMajolyne_predead_event"},
    {BATTLEDATAINDEX_ATTACK_DECLARE_EVENT, "bossMajolyne_attack_declare_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_majolyne4("ENEMY_MAJOLYNE4_BASIC_PARAM", UNITATTR_NULL, "ENEMY_MAJOLYNE4_REGIST_STATUS", 2,
                                 "bossMajolyneLas_parts", "bossMajolyneLas_init_event", majolyne4_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
