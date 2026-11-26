// The battle unit data file boss/moamoa: fixed data for the battle data module, and the random
// numbers of the boss's natives.

#include <random>

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

data::ENTRYUNIT entry_boss_moamoa_tentacle_a = {"モアモアの触手Ａ", 1, 0x4000004, math::Vec3(0.0f, -1000.0f, 0.0f)};

data::ENTRYUNIT entry_boss_moamoa_tentacle_b = {"モアモアの触手Ｂ", 1, 0x4000004, math::Vec3(0.0f, -1000.0f, 0.0f)};

data::ENTRYUNIT entry_boss_moamoa_tentacle_c = {"モアモアの触手Ｃ", 1, 0x4000004, math::Vec3(0.0f, -1000.0f, 0.0f)};

data::ENTRYUNIT entry_boss_moamoa_mouth = {"モアモアの口", 1, 0x4000004, math::Vec3(0.0f, -1000.0f, 0.0f)};

std::random_device moamoa_random_device;
std::mt19937 moamoa_random_engine(moamoa_random_device());

data::BATTLEDATA moamoa_data_table[] = {
    {51, "predead_event"},
    {52, "dead_event"},
    {0, 0},
};

data::UNITFIXDATA unit_moamoa("ENEMY_MOAMOA_BASIC_PARAM", 0x200000, "ENEMY_MOAMOA_REGIST_STATUS", 1, "bossMoamoa_parts",
                              "bossMoamoa_init_event", moamoa_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
