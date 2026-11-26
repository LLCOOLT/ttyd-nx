// The battle unit data file enemy/faker_mario: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::ENTRYUNIT entry_gullible_christine = {"だまされクリスチーヌ", 1, 0x4000004, math::Vec3(1000.0f, 0.0f, 1000.0f)};

data::ENTRYUNIT entry_gullible_nokotarou = {"だまされノコタロウ", 1, 0x4000004, math::Vec3(1000.0f, 0.0f, 1000.0f)};

data::ENTRYUNIT entry_gullible_clauda = {"だまされクラウダ", 1, 0x4000004, math::Vec3(1000.0f, 0.0f, 1000.0f)};

data::ENTRYUNIT entry_gullible_yoshi = {"だまされチビヨッシー", 1, 0x4000004, math::Vec3(1000.0f, 0.0f, 1000.0f)};

data::BATTLEDATA faker_mario_data_table[] = {
    {51, "predead_event_fmario"},
    {52, "dead_event_fmario"},
    {62, "btldefaultevt_Reaction"},
    {0, 0},
};

data::UNITFIXDATA unit_faker_mario("ENEMY_FAKER_MARIO_BASIC_PARAM", 0, "ENEMY_FAKER_MARIO_REGIST_STATUS", 1,
                                   "fakerMario_parts", "fakerMario_init_event", faker_mario_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
