// The battle unit data file enemy/gundan_zako_magician: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA gundan_zako_magician_data_table[] = {
    {62, "btldefaultevt_Reaction"},
    {0, 0},
};

data::UNITFIXDATA unit_gundan_zako_magician("ENEMY_GUNDAN_ZAKO_MAGICIAN_BASIC_PARAM", 0,
                                            "ENEMY_GUNDAN_ZAKO_MAGICIAN_REGIST_STATUS", 2, "gundanZakoMagician_parts",
                                            "gundanZakoMagician_init_event", gundan_zako_magician_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
