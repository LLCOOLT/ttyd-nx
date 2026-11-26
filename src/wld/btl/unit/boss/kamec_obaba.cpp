// The battle unit data file boss/kamec_obaba: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace boss {

data::BATTLEDATA kamec_obaba_data_table[] = {
    {62, "btldefaultevt_Reaction_kamec_obaba"},
    {51, "predead_event"},
    {52, "dead_event"},
    {9, "attack_declare_event"},
    {0, 0},
};

data::UNITFIXDATA unit_kamec_obaba("ENEMY_KAMEC_OBABA_BASIC_PARAM", 0x4, "ENEMY_KAMEC_OBABA_REGIST_STATUS", 3,
                                   "bossKamecObaba_parts", "bossKamecObaba_init_event", kamec_obaba_data_table);

}  // namespace boss
}  // namespace unit
}  // namespace btl
}  // namespace wld
