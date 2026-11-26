// The battle unit data file enemy/borodo_king: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace enemy {

data::BATTLEDATA borodo_king_data_table[] = {
    {61, "borodo_blow_dead_event"},
    {62, "btldefaultevt_Reaction"},
    {50, "btldefaultevt_Dummy"},
    {0, 0},
};

data::UNITFIXDATA unit_borodo_king("ENEMY_BORODO_KING_BASIC_PARAM", 0, "ENEMY_BORODO_KING_REGIST_STATUS", 1,
                                   "borodoKing_parts", "borodoKing_init_event", borodo_king_data_table);

}  // namespace enemy
}  // namespace unit
}  // namespace btl
}  // namespace wld
