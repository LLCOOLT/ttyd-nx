// The battle unit data file enemy/super_killer_cannon: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::ENTRYUNIT entry_killer_super = {"スーパーキラー", 1, 0x4000004, math::Vec3(-1000.0f, -1000.0f, -1000.0f)};

data::BATTLEDATA super_killer_cannon_data_table[] = {
    {73, "killerCannon_pre_entry_event"},
    {0, 0},
};

data::UNITFIXDATA unit_super_killer_cannon("ENEMY_SUPER_KILLER_CANNON_BASIC_PARAM", 0,
                                           "ENEMY_SUPER_KILLER_CANNON_REGIST_STATUS", 3, "superKillerCannon_parts",
                                           "superKillerCannon_init_event", super_killer_cannon_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
