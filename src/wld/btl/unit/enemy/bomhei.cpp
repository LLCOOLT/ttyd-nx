// The battle unit data file enemy/bomhei: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA bomhei_data_table[] = {
    {62, "btldefaultevt_Reaction"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::BATTLEDATA entry_party_christine[] = {
    {62, "btldefaultevt_Reaction_Bomhei"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::UNITFIXDATA unit_bomhei("ENEMY_BOMHEI_BASIC_PARAM", 0, "ENEMY_BOMHEI_REGIST_STATUS", 1, "bomhei_parts",
                              "bomhei_init_event", bomhei_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
