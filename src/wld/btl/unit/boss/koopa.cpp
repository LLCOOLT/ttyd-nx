// The battle unit data file boss/koopa: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

data::ENTRYUNIT entry_kamec_obaba = {"カメックオババ", 1, 0x4000004, math::Vec3(1000.0f, 0.0f, 1000.0f)};

data::BATTLEDATA koopa_data_table[] = {
    {62, "btldefaultevt_Reaction"},
    {51, "predead_event"},
    {52, "dead_event"},
    {9, "attack_declare_event"},
    {0, 0},
};

data::UNITFIXDATA unit_koopa("ENEMY_KOOPA_BASIC_PARAM", 0, "ENEMY_KOOPA_REGIST_STATUS", 1, "bossKoopa_parts",
                             "bossKoopa_init_event", koopa_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
