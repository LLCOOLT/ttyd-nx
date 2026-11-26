// The battle unit data file mario/koura: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace mario {

data::BATTLEDATA koura_data_table[] = {
    {63, "koura_open"},
    {64, "koura_close"},
    {11, "damage_core"},
    {65, "pose_tbl_reset"},
    {66, "destroy_event"},
    {52, "dead_event"},
    {0, 0},
};

data::UNITFIXDATA unit_koura("MARIO_KOURA_BASIC_PARAM", 0x10000000, "MARIO_KOURA_REGIST_STATUS", 2, "koura_parts",
                             "koura_init_event", koura_data_table);

}  // namespace mario
}  // namespace unit
}  // namespace btl
}  // namespace wld
