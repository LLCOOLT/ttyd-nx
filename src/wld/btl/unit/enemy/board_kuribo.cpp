// The battle unit data file enemy/board_kuribo (板クリボー, "board Goomba"): fixed data for the battle data
// module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA board_kuribo_data_table[] = {
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_board_kuribo("ENEMY_BOARD_KURIBO_BASIC_PARAM",
                                    UNITATTR_DontBlow | UNITATTR_HPGaugeOff | UNITATTR_HPInfinity,
                                    "ENEMY_BOARD_KURIBO_REGIST_STATUS", 1, "board_kuribo_parts",
                                    "board_kuribo_init_event", board_kuribo_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
