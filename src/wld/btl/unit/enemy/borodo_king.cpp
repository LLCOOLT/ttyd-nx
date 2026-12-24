// The battle unit data file enemy/borodo_king (Big Bandit): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA borodo_king_data_table[] = {
    {BATTLEDATAINDEX_DMG_BLOW_DEAD_EVENT, "borodo_blow_dead_event"},
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_borodo_king("ENEMY_BORODO_KING_BASIC_PARAM", UNITATTR_NULL, "ENEMY_BORODO_KING_REGIST_STATUS",
                                   1, "borodoKing_parts", "borodoKing_init_event", borodo_king_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
