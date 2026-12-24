// The battle unit data file mapobj/switch (a switch on the stage): fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace mapobj {

/** The unit's events by index. */
data::BATTLEDATA switch_data_table[] = {
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_switch("MAPOBJ_SWITCH_BASIC_PARAM",
                              UNITATTR_MapObj | UNITATTR_HPGaugeOff | UNITATTR_Noncombatant,
                              "MAPOBJ_SWITCH_REGIST_STATUS", 1, "switch_parts", "switch_init_event",
                              switch_data_table);

}  // namespace mapobj
}  // namespace unit
}  // namespace btl
}  // namespace wld
