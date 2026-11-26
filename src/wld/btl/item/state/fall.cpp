// The Fall state of a battle item (wld::btl::item::state::Fall).

#include "wld/btl/item/state.h"

namespace wld {
namespace btl {
namespace item {
namespace state {

Fall::Fall(const char* name, s32 id) : ItemState(name, id) {}

// Incomplete: the start of the fall is not written yet.
void Fall::enter(Item* item) {}

// Incomplete: the fall is not written yet.
void Fall::update(Item* item) {}

void Fall::postCollision(Item* item) {}

void Fall::exit(Item* item) {}

}  // namespace state
}  // namespace item
}  // namespace btl
}  // namespace wld
