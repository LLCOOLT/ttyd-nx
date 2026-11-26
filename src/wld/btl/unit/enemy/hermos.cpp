// The battle unit data file enemy/hermos: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::ENTRYUNIT entry_hermos = {"エルモス", 1, 0x4000004, math::Vec3(-1000.0f, -1000.0f, -1000.0f)};

data::BATTLEDATA hermos_data_table[] = {
    {62, "btldefaultevt_Reaction"},
    {13, "damage_fire_explosion_event"},
    {42, "avoid_fire_event"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::UNITFIXDATA unit_hermos("ENEMY_HERMOS_BASIC_PARAM", 0x4, "ENEMY_HERMOS_REGIST_STATUS", 2, "hermos_parts",
                              "hermos_init_event", hermos_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
