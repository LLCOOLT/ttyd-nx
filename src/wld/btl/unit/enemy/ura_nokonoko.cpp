// The battle unit data file enemy/ura_nokonoko: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA ura_noko_data_table[] = {
    {62, "btldefaultevt_Reaction"},
    {15, "dmg_turn_event"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::UNITFIXDATA unit_ura_noko("ENEMY_URA_NOKO_BASIC_PARAM", 0x40000, "ENEMY_URA_NOKO_REGIST_STATUS", 1,
                                "uraNokonoko_parts", "uraNokonoko_init_event", ura_noko_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
