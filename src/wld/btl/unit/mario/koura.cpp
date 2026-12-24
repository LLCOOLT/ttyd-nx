// The battle unit data file mario/koura (the shell of Koops's Shell Shield): fixed data for the battle
// data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace mario {

/** The unit's events by index. */
data::BATTLEDATA koura_data_table[] = {
    {BATTLEDATAINDEX_EVT_KOURA_OPEN, "koura_open"},
    {BATTLEDATAINDEX_EVT_KOURA_CLOSE, "koura_close"},
    {BATTLEDATAINDEX_DMG_DEFAULT_EVENT, "damage_core"},
    {BATTLEDATAINDEX_EVT_KOURA_HP_CHECK, "pose_tbl_reset"},
    {BATTLEDATAINDEX_EVT_KOURA_DESTROY, "destroy_event"},
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "dead_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_koura("MARIO_KOURA_BASIC_PARAM", UNITATTR_Noncombatant, "MARIO_KOURA_REGIST_STATUS", 2,
                             "koura_parts", "koura_init_event", koura_data_table);

}  // namespace mario
}  // namespace unit
}  // namespace btl
}  // namespace wld
