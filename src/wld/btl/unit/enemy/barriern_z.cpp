// The battle unit data file enemy/barriern_z: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::ENTRYUNIT entry_barriern_satellite_z = {"プチバリアンZ", 1, 0x4000004, math::Vec3(1000.0f, 0.0f, 1000.0f)};

data::BATTLEDATA barriern_z_data_table[] = {
    {62, "btldefaultevt_Reaction_Barriern"},
    {53, "barriern_dead_event"},
    {50, "barriern_dmg_first_attack_pos"},
    {0, 0},
};

data::UNITFIXDATA unit_barriern_z("ENEMY_BARRIERN_Z_BASIC_PARAM", 0x4, "ENEMY_BARRIERN_Z_REGIST_STATUS", 9,
                                  "barriernZ_parts", "barriernZ_init_event", barriern_z_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
