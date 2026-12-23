// Type information of the area hits and a call of the relay table's destructor.

#include <typeinfo>

#include "collision/dynamic_tuple.h"
#include "collision/hit/relay_point.h"
#include "collision/hit/result_area_hit.h"

namespace collision {
namespace hit {

// FAKE: in main another unit, linked before CheckCTree's, emits these std::type_info, so the result
// tuples reach them through the GOT. This list gives them a definition outside CheckCTree's unit.
extern const std::type_info* const g_AreaHitTypes[] = {
    &typeid(util::DynamicTuple::DynamicTupleBase),
};

// FAKE: main's RelayTable destructor is reached through the GOT (another module refers to it), so
// this out-of-line call gives it a user outside the shape manager's unit.
void DestroyRelayTable(RelayTable* table) { table->~RelayTable(); }

}  // namespace hit
}  // namespace collision
