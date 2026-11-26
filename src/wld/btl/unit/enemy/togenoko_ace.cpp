// The battle unit data file enemy/togenoko_ace: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::ENTRYUNIT entry_togenoko_ace = {"トゲノコエース", 1, 0x4000004, math::Vec3(-1000.0f, -1000.0f, -1000.0f)};

data::BATTLEDATA togenokoAce_data_table[] = {
    {62, "btldefaultevt_Reaction"},
    {15, "dmg_turn_event"},
    {39, "dmg_avoid_counter_thorn_head_event"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::BATTLEDATA togenokoAce_data_table_turn[] = {
    {15, "dmg_turn_event"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::BATTLEDATA togenokoAce_data_table_guard[] = {
    {39, "dmg_avoid_counter_thorn_head_event"},
    {15, "dmg_turn_event"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::UNITFIXDATA unit_togenoko_ace("ENEMY_TOGENOKO_ACE_BASIC_PARAM", 0, "ENEMY_TOGENOKO_ACE_REGIST_STATUS", 1,
                                    "togenokoAce_parts", "togenokoAce_init_event", togenokoAce_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
