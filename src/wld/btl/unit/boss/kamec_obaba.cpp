// The battle unit data file boss/kamec_obaba (Kammy Koopa): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

/** The unit's events by index. */
data::BATTLEDATA kamec_obaba_data_table[] = {
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction_kamec_obaba"},
    {BATTLEDATAINDEX_DMG_PREDEAD_EVENT, "predead_event"},
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "dead_event"},
    {BATTLEDATAINDEX_ATTACK_DECLARE_EVENT, "attack_declare_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_kamec_obaba("ENEMY_KAMEC_OBABA_BASIC_PARAM", UNITATTR_Fly, "ENEMY_KAMEC_OBABA_REGIST_STATUS",
                                   3, "bossKamecObaba_parts", "bossKamecObaba_init_event", kamec_obaba_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
