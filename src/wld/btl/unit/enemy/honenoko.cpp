// The battle unit data file enemy/honenoko: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::ENTRYUNIT entry_honenoko = {"ホネノコ", 1, 0x4000004, math::Vec3(-1000.0f, -1000.0f, -1000.0f)};

data::BATTLEDATA honenoko_data_table[] = {
    {62, "btldefaultevt_Reaction_karon"},
    {52, "dead_event"},
    {17, "fake_dead_event"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::UNITFIXDATA unit_honenoko("ENEMY_HONENOKO_BASIC_PARAM", 0, "ENEMY_HONENOKO_REGIST_STATUS", 4, "honenoko_parts",
                                "honenoko_init_event", honenoko_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
