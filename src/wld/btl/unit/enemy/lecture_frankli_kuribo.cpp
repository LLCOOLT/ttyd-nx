// The battle unit data file enemy/lecture_frankli_kuribo (Professor Frankly as a Goomba in his lesson):
// fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA lecture_frankli_kuriboo_data_table[] = {
    {BATTLEDATAINDEX_EVT_BATTLE_END, "lectureFrankliKuribo_battle_end"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_lecture_frankli_kuriboo("ENEMY_LECTURE_FRANKLI_KURIBOO_BASIC_PARAM",
                                               UNITATTR_HPGaugeOff | UNITATTR_Noncombatant,
                                               "ENEMY_LECTURE_FRANKLI_KURIBOO_REGIST_STATUS", 1,
                                               "lectureFrankliKuribo_parts", "lectureFrankliKuribo_init_event",
                                               lecture_frankli_kuriboo_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
