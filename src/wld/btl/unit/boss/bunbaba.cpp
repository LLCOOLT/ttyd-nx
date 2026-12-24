// The battle unit data file boss/bunbaba (Gloomtail): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

/** The unit's events by index. */
data::BATTLEDATA bunbaba_data_table[] = {
    {BATTLEDATAINDEX_DMG_DEFAULT_EVENT, "bunbaba_damage_sub_event"},
    {BATTLEDATAINDEX_DMG_PREDEAD_EVENT, "predead_event"},
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "dead_event"},
    {BATTLEDATAINDEX_ATTACK_DECLARE_EVENT, "bossBunbaba_attack_declare_event"},
    {BATTLEDATAINDEX_EVT_PRE_ENTRY, "battle_pre_entry_event"},
    {BATTLEDATAINDEX_RECOVERY_EVENT, "bunbaba_recovery_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_bunbaba("ENEMY_BUNBABA_BASIC_PARAM", UNITATTR_NoSpin, "ENEMY_BUNBABA_REGIST_STATUS", 2,
                               "bossBunbaba_parts", "bossBunbaba_init_event", bunbaba_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
