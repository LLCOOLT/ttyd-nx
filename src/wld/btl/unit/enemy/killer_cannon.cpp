// The battle unit data file enemy/killer_cannon (Bill Blaster): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::ENTRYUNIT entry_killer = {"キラー", BTL_BELONG_MONSTER, seq::UNITMOVEPHASE_MONSTER,
                                math::Vec3(-1000.0f, -1000.0f, -1000.0f)};

/** The unit's events by index. */
data::BATTLEDATA killer_cannon_data_table[] = {
    {BATTLEDATAINDEX_EVT_PRE_ENTRY, "killerCannon_pre_entry_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_killer_cannon("ENEMY_KILLER_CANNON_BASIC_PARAM", UNITATTR_NULL,
                                     "ENEMY_KILLER_CANNON_REGIST_STATUS", 3, "killerCannon_parts",
                                     "killerCannon_init_event", killer_cannon_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
