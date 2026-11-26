// The battle unit data file enemy/kurikuri: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA kurikuri_data_table[] = {
    {62, "btldefaultevt_Reaction"},
    {52, "kurikuri_dead_event"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::UNITFIXDATA unit_kurikuri("ENEMY_KURIKURI_BASIC_PARAM", 0x40000, "ENEMY_KURIBOO_REGIST_STATUS", 1,
                                "kurikuri_parts", "kurikuri_init_event", kurikuri_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
