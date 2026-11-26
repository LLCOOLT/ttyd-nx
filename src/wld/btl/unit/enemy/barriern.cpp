// The battle unit data file enemy/barriern: fixed data for the battle data module, and the paths
// its satellites fly along.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::ENTRYUNIT entry_barriern_satellite_normal = {"プチバリアン", 1, 0x4000004, math::Vec3(1000.0f, 0.0f, 1000.0f)};

// Five points each, relative to the barriern: x, y, and 1 for the point the satellite rests at
// (-1 for the others).
math::Vec3 barriern_path1[] = {
    math::Vec3(25.0f, 0.0f, 1.0f),  math::Vec3(20.0f, -30.0f, -1.0f), math::Vec3(12.5f, -40.0f, -1.0f),
    math::Vec3(5.0f, -30.0f, -1.0f), math::Vec3(0.0f, 0.0f, -1.0f),
};

math::Vec3 barriern_path2[] = {
    math::Vec3(25.0f, 0.0f, 1.0f),  math::Vec3(20.0f, -30.0f, -1.0f), math::Vec3(12.5f, -40.0f, -1.0f),
    math::Vec3(5.0f, -30.0f, -1.0f), math::Vec3(0.0f, 0.0f, -1.0f),
};

math::Vec3 barriern_path3[] = {
    math::Vec3(-25.0f, 0.0f, 1.0f),  math::Vec3(-20.0f, 30.0f, -1.0f), math::Vec3(-12.5f, 30.0f, -1.0f),
    math::Vec3(-5.0f, 30.0f, -1.0f), math::Vec3(0.0f, 0.0f, -1.0f),
};

math::Vec3 barriern_path4[] = {
    math::Vec3(0.0f, 25.0f, 1.0f),  math::Vec3(0.0f, 45.0f, -1.0f), math::Vec3(0.0f, 50.0f, -1.0f),
    math::Vec3(0.0f, 25.0f, -1.0f), math::Vec3(0.0f, 0.0f, -1.0f),
};

math::Vec3 barriern_path5[] = {
    math::Vec3(25.0f, -25.0f, 1.0f),  math::Vec3(40.0f, -40.0f, -1.0f), math::Vec3(30.0f, -35.0f, -1.0f),
    math::Vec3(20.0f, -25.0f, -1.0f), math::Vec3(0.0f, 0.0f, -1.0f),
};

math::Vec3 barriern_path6[] = {
    math::Vec3(-25.0f, -25.0f, 1.0f),  math::Vec3(-40.0f, -40.0f, -1.0f), math::Vec3(-30.0f, -35.0f, -1.0f),
    math::Vec3(-20.0f, -25.0f, -1.0f), math::Vec3(-0.0f, 0.0f, -1.0f),
};

math::Vec3 barriern_path7[] = {
    math::Vec3(25.0f, 25.0f, 1.0f),  math::Vec3(30.0f, 35.0f, -1.0f), math::Vec3(40.0f, 45.0f, -1.0f),
    math::Vec3(20.0f, 25.0f, -1.0f), math::Vec3(0.0f, 0.0f, -1.0f),
};

math::Vec3 barriern_path8[] = {
    math::Vec3(-25.0f, 25.0f, 1.0f),  math::Vec3(-30.0f, 35.0f, -1.0f), math::Vec3(-40.0f, 45.0f, -1.0f),
    math::Vec3(-20.0f, 25.0f, -1.0f), math::Vec3(0.0f, 0.0f, -1.0f),
};

math::Vec3 barriern_path9[] = {
    math::Vec3(25.0f, -25.0f, 1.0f),  math::Vec3(30.0f, -35.0f, -1.0f), math::Vec3(40.0f, -45.0f, -1.0f),
    math::Vec3(20.0f, -25.0f, -1.0f), math::Vec3(0.0f, 0.0f, -1.0f),
};

math::Vec3 barriern_path10[] = {
    math::Vec3(-25.0f, -25.0f, 1.0f),  math::Vec3(-30.0f, -35.0f, -1.0f), math::Vec3(-40.0f, -45.0f, -1.0f),
    math::Vec3(-20.0f, -25.0f, -1.0f), math::Vec3(-0.0f, 0.0f, -1.0f),
};

math::Vec3 barriern_path11[] = {
    math::Vec3(0.0f, 0.0f, -1.0f),   math::Vec3(-35.0f, -35.0f, -1.0f), math::Vec3(-40.0f, 0.0f, -1.0f),
    math::Vec3(30.0f, 40.0f, -1.0f), math::Vec3(25.0f, 0.0f, 1.0f),
};

math::Vec3 barriern_path12[] = {
    math::Vec3(0.0f, 0.0f, -1.0f),   math::Vec3(5.0f, 30.0f, -1.0f), math::Vec3(12.5f, 40.0f, -1.0f),
    math::Vec3(20.0f, 30.0f, -1.0f), math::Vec3(25.0f, 0.0f, 1.0f),
};

math::Vec3 barriern_path13[] = {
    math::Vec3(0.0f, 0.0f, -1.0f),     math::Vec3(-5.0f, -30.0f, -1.0f), math::Vec3(-12.5f, -40.0f, -1.0f),
    math::Vec3(-20.0f, -30.0f, -1.0f), math::Vec3(-25.0f, 0.0f, 1.0f),
};

math::Vec3 barriern_path14[] = {
    math::Vec3(0.0f, 0.0f, -1.0f),  math::Vec3(0.0f, 25.0f, -1.0f), math::Vec3(0.0f, 50.0f, -1.0f),
    math::Vec3(0.0f, 45.0f, -1.0f), math::Vec3(0.0f, 25.0f, 1.0f),
};

math::Vec3 barriern_path15[] = {
    math::Vec3(0.0f, 0.0f, -1.0f),     math::Vec3(25.0f, -20.0f, -1.0f), math::Vec3(45.0f, -30.0f, -1.0f),
    math::Vec3(30.0f, -25.0f, -1.0f), math::Vec3(25.0f, -25.0f, 1.0f),
};

math::Vec3 barriern_path16[] = {
    math::Vec3(0.0f, 0.0f, -1.0f),      math::Vec3(-25.0f, -20.0f, -1.0f), math::Vec3(-45.0f, -30.0f, -1.0f),
    math::Vec3(-30.0f, -25.0f, -1.0f), math::Vec3(-25.0f, -25.0f, 1.0f),
};

math::Vec3 barriern_path17[] = {
    math::Vec3(0.0f, 0.0f, -1.0f),    math::Vec3(25.0f, 20.0f, -1.0f), math::Vec3(45.0f, 30.0f, -1.0f),
    math::Vec3(30.0f, 25.0f, -1.0f), math::Vec3(25.0f, 25.0f, 1.0f),
};

math::Vec3 barriern_path18[] = {
    math::Vec3(0.0f, 0.0f, -1.0f),     math::Vec3(-25.0f, 20.0f, -1.0f), math::Vec3(-45.0f, 30.0f, -1.0f),
    math::Vec3(-30.0f, 25.0f, -1.0f), math::Vec3(-25.0f, 25.0f, 1.0f),
};

math::Vec3 barriern_path19[] = {
    math::Vec3(0.0f, 0.0f, -1.0f),     math::Vec3(25.0f, -20.0f, -1.0f), math::Vec3(45.0f, -30.0f, -1.0f),
    math::Vec3(30.0f, -25.0f, -1.0f), math::Vec3(25.0f, -25.0f, 1.0f),
};

math::Vec3 barriern_path20[] = {
    math::Vec3(0.0f, 0.0f, -1.0f),      math::Vec3(-25.0f, -20.0f, -1.0f), math::Vec3(-45.0f, -30.0f, -1.0f),
    math::Vec3(-30.0f, -25.0f, -1.0f), math::Vec3(-25.0f, -25.0f, 1.0f),
};

data::BATTLEDATA barriern_data_table[] = {
    {62, "btldefaultevt_Reaction_Barriern"},
    {53, "barriern_dead_event"},
    {50, "barriern_dmg_first_attack_pos"},
    {0, 0},
};

data::UNITFIXDATA unit_barriern("ENEMY_BARRIERN_BASIC_PARAM", 0x4, "ENEMY_BARRIERN_REGIST_STATUS", 9, "btl_barriern_parts",
                                "btl_barriern_init_event", barriern_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
