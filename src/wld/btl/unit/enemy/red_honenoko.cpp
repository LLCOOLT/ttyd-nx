// The battle unit data file enemy/red_honenoko: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::ENTRYUNIT red_honenoko_entry_honenoko = {"ホネノコ", 1, 0x4000004, math::Vec3(-1000.0f, -1000.0f, -1000.0f)};

data::BATTLEDATA red_honenoko_data_table[] = {
    {62, "btldefaultevt_Reaction_karon"},
    {52, "dead_event"},
    {17, "fake_dead_event"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::UNITFIXDATA unit_red_honenoko("ENEMY_RED_HONENOKO_BASIC_PARAM", 0x10000, "ENEMY_RED_HONENOKO_REGIST_STATUS", 4,
                                    "redHonenoko_parts", "redHonenoko_init_event", red_honenoko_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
