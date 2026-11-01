// The collision checks of characters against the map's octree (collision::hit::CheckCTree). Not
// decompiled yet.

#include "collision/hit/check_c_tree.h"

#include "collision/dynamic_tuple.h"
#include "collision/hit/result_area_hit.h"
#include "collision/shape/shape.h"
#include "collision/special_functions.h"

// FAKE: CheckCTree's area hits (0x7100217e40, not decompiled yet) store points with this
// SpecialFunctionsTemplate; until they are, an explicit instantiation emits its members.
template class util::type_traits::SpecialFunctionsTemplate<collision::shape::Point>;

// FAKE: CheckCTree is created with std::make_shared by code not decompiled yet; until it is, an
// explicit instantiation emits the control block's members.
template class std::__1::__shared_ptr_emplace<collision::hit::CheckCTree, std::allocator<collision::hit::CheckCTree> >;

// FAKE: CheckCTree's area hits (not decompiled yet) are stored in these tuples; until they are, an
// explicit instantiation emits the members.
template class util::DynamicTuple::DynamicTupleCore<collision::hit::ResultAreaHit>;
