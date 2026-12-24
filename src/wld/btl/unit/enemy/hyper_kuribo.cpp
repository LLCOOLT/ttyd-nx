// The battle unit data file enemy/hyper_kuribo (Hyper Goomba): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA hyper_kuriboo_data_table[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_hyper_kuriboo("ENEMY_HYPER_KURIBOO_BASIC_PARAM", UNITATTR_Leader,
                                     "ENEMY_HYPER_KURIBOO_REGIST_STATUS", 1, "parts_hyper_kuribo",
                                     "hyperKuribo_init_event", hyper_kuriboo_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
