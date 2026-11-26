// The Bound state of a battle item (wld::btl::item::state::Bound).

#include "wld/btl/item/state.h"

namespace wld {
namespace btl {
namespace item {
namespace state {

Bound::Bound(const char* name, s32 id) : ItemState(name, id) {}

// Incomplete: the start of the bounce is not written yet.
void Bound::enter(Item* item) {}

// Incomplete: the bounce is not written yet.
void Bound::update(Item* item) {}

void Bound::postCollision(Item* item) {}

void Bound::exit(Item* item) {}

}  // namespace state
}  // namespace item
}  // namespace btl
}  // namespace wld
