// The battle unit data file enemy/borodo (Bandit): fixed data for the battle data module, and the body of the script
// function _drop_item of the thieves.

#include "as/string.h"
#include "wld/btl/battle.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/enemy/enemy.h"
#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

/** The unit's events by index. */
data::BATTLEDATA borodo_data_table[] = {
    {BATTLEDATAINDEX_DMG_BLOW_DEAD_EVENT, "borodo_blow_dead_event"},
    {BATTLEDATAINDEX_EVT_REACTION, "btldefaultevt_Reaction"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_borodo("ENEMY_BORODO_BASIC_PARAM", UNITATTR_NULL, "ENEMY_BORODO_REGIST_STATUS", 1,
                              "borodo_parts", "borodo_init_event", borodo_data_table);

/**
 * The item the unit stole into `reg` ("ITEM_NULL" for none); a stolen item is then no longer shown when the
 * unit dies, since it drops.
 */
void BorodoDropItem(s32 unitId, as::string& reg) {
    BTLUNIT* unit = GetUnit(unitId);
    if (unit == nullptr) {
        return;
    }
    if (unit->m_StolenItem == "ITEM_NULL") {
        reg = "ITEM_NULL";
        return;
    }
    reg = unit->m_StolenItem.c_str();
    unit->m_UnitFlags |= UNITFLAG_Dead_ItemNoDisp;
}

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
