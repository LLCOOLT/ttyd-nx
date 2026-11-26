// The battle unit data file enemy/lecture_frankli_kuribo: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA lecture_frankli_kuriboo_data_table[] = {
    {67, "lectureFrankliKuribo_battle_end"},
    {0, 0},
};

data::UNITFIXDATA unit_lecture_frankli_kuriboo("ENEMY_LECTURE_FRANKLI_KURIBOO_BASIC_PARAM", 0x12000000,
                                               "ENEMY_LECTURE_FRANKLI_KURIBOO_REGIST_STATUS", 1,
                                               "lectureFrankliKuribo_parts", "lectureFrankliKuribo_init_event",
                                               lecture_frankli_kuriboo_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
