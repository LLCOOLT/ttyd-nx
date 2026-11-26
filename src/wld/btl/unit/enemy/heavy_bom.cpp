// The battle unit data file enemy/heavy_bom: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA heavy_bom_data_table[] = {
    {52, "dead_event"},
    {55, "explosion_event"},
    {62, "btldefaultevt_Reaction_HeavyBom"},
    {0, 0},
};

data::UNITFIXDATA unit_heavy_bom("ENEMY_HEAVY_BOM_BASIC_PARAM", 0, "ENEMY_HEAVY_BOM_REGIST_STATUS", 2, "heavyBom_parts",
                                 "heavyBom_init_event", heavy_bom_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
