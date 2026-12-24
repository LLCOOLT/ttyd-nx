// Two definitions that only decide in which file the compiler puts shared code. Nothing in the game uses them.

#include <typeinfo>

#include "collision/dynamic_tuple.h"
#include "collision/hit/relay_point.h"
#include "collision/hit/result_area_hit.h"

namespace collision {
namespace hit {

/** The type information of the result tuples' base class. */
// FAKE: a list that nothing reads: it puts this std::type_info in this file instead of check_c_tree.cpp.
extern const std::type_info* const g_AreaHitTypes[] = {
    &typeid(util::DynamicTuple::DynamicTupleBase),
};

/** Destroys `table`. */
// FAKE: nothing calls it: it is a second user of the destructor, outside shape_obj_manager.cpp.
void DestroyRelayTable(RelayTable* table) {
    table->~RelayTable();
}

}  // namespace hit
}  // namespace collision
