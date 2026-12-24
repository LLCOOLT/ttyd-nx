// A field item's WaitOrder state (wld::fld::item::state::WaitOrder).

#include "wld/fld/item/state.h"

namespace wld {
namespace fld {
namespace item {
namespace state {

WaitOrder::WaitOrder(const char* name, s32 id) : ItemState(name, id) {}

void WaitOrder::enter(Item* item) {}

void WaitOrder::update(Item* item) {}

void WaitOrder::postCollision(Item* item) {}

void WaitOrder::exit(Item* item) {}

}  // namespace state
}  // namespace item
}  // namespace fld
}  // namespace wld
