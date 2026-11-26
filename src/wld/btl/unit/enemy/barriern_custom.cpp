// The battle unit data file enemy/barriern_custom: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::ENTRYUNIT entry_barriern_satellite_custom = {"プチバリアンカスタム", 1, 0x4000004, math::Vec3(1000.0f, 0.0f, 1000.0f)};

data::BATTLEDATA barriern_custom_data_table[] = {
    {62, "btldefaultevt_Reaction_Barriern"},
    {53, "barriern_dead_event"},
    {50, "barriern_dmg_first_attack_pos"},
    {0, 0},
};

data::UNITFIXDATA unit_barriern_custom("ENEMY_BARRIERN_CUSTOM_BASIC_PARAM", 0x4, "ENEMY_BARRIERN_CUSTOM_REGIST_STATUS",
                                       9, "barriernCustom_parts", "barriernCustom_init_event",
                                       barriern_custom_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
