// The battle unit data file enemy/ac_master (the action command master, "達人キノピオ"): fixed data
// for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {

data::BATTLEDATA ac_master_data_table[] = {
    {6, "ac_master_attack_event_for_vivian"},
    {0, 0},
};

// 0x710083a7b0: the file's static initialiser fills the two.
data::UNITFIXDATA unit_tatsujin_kinopio("ENEMY_AC_MASTER_BASIC_PARAM", 0x52000000, "ENEMY_AC_MASTER_REGIST_STATUS", 2,
                                        "ac_master_parts", "ac_master_init_event", ac_master_data_table);

}  // namespace unit
}  // namespace btl
}  // namespace wld
