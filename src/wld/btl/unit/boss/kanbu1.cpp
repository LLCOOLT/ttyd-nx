// The battle unit data file boss/kanbu1: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

data::ENTRYUNIT entry_npc_christine = {"NPCクリスチーヌ", 2, 0x4000001, math::Vec3(1000.0f, 0.0f, 1000.0f)};

data::BATTLEDATA kanbu1_data_table[] = {
    {50, "btldefaultevt_Dummy"},
    {62, "btldefaultevt_Reaction"},
    {51, "predead_event"},
    {52, "dead_event"},
    {0, 0},
};

data::UNITFIXDATA unit_kanbu1("ENEMY_KANBU1_BASIC_PARAM", 0, "ENEMY_KANBU1_REGIST_STATUS", 1, "bossKanbu1_parts",
                              "bossKanbu1_init_event", kanbu1_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
