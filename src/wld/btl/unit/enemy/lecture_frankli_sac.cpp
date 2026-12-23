// The battle unit data file enemy/lecture_frankli_sac: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA lecture_frankli_sac_data_table[] = {
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_lecture_frankli_sac("ENEMY_LECTURE_FRANKLI_SAC_BASIC_PARAM", 0x2000000,
                                           "ENEMY_LECTURE_FRANKLI_SAC_REGIST_STATUS", 1, "lectureFrankliSac_parts",
                                           "lectureFrankliSac_init_event", lecture_frankli_sac_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
