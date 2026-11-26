// The battle unit data file mapobj/tree: fixed data for the battle data module.

#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace mapobj {

data::BATTLEDATA tree_data_table[] = {
    {0, 0},
};

data::UNITFIXDATA unit_tree("MAPOBJ_TREE_BASIC_PARAM", 0x12000001, "MAPOBJ_TREE_REGIST_STATUS", 1, "tree_parts",
                            "tree_init_event", tree_data_table);

}  // namespace mapobj
}  // namespace unit
}  // namespace btl
}  // namespace wld
