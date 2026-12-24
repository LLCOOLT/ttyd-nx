// The battle unit data file enemy/bomhei (Bob-omb): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The events of unit_bomhei by index. */
data::BATTLEDATA bomhei_data_table[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_NULL, 0},
};

}  // namespace enemy

/** The table of the bob-ombs whose fuse is lit, registered by data::AddMainUnitData. */
// Kept (possibly original): hidden visibility, here and below: the original reaches it directly, as from its own file.
__attribute__((visibility("hidden"))) data::BATTLEDATA bomhei_data_table_spark[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction_Bomhei"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_NULL, 0},
};

namespace enemy {

data::UNITFIXDATA unit_bomhei("ENEMY_BOMHEI_BASIC_PARAM", UNITATTR_NULL, "ENEMY_BOMHEI_REGIST_STATUS", 1,
                              "bomhei_parts", "bomhei_init_event", bomhei_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
