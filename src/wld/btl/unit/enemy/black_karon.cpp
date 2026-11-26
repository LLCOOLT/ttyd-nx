// The battle unit data file enemy/black_karon: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::ENTRYUNIT black_karon_entry_honenoko = {"ホネノコ", 1, 0x4000004, math::Vec3(-1000.0f, -1000.0f, -1000.0f)};

data::ENTRYUNIT black_karon_entry_karon = {"カロン", 1, 0x4000004, math::Vec3(-1000.0f, -1000.0f, -1000.0f)};

data::BATTLEDATA black_karon_data_table[] = {
    {62, "btldefaultevt_Reaction_karon"},
    {52, "dead_event"},
    {17, "fake_dead_event"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::UNITFIXDATA unit_black_karon("ENEMY_BLACK_KARON_BASIC_PARAM", 0x10000, "ENEMY_BLACK_KARON_REGIST_STATUS", 6,
                                   "blackKaron_parts", "blackKaron_init_event", black_karon_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
