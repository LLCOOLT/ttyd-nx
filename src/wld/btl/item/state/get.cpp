// The Get state of a battle item (wld::btl::item::state::Get).

#include "wld/btl/item/state.h"

namespace wld {
namespace btl {
namespace item {
namespace state {

Get::Get(const char* name, s32 id) : ItemState(name, id) {}

// Incomplete: the start of the pick-up is not written yet.
void Get::enter(Item* item) {}

// Incomplete: the pick-up is not written yet.
void Get::update(Item* item) {}

void Get::postCollision(Item* item) {}

void Get::exit(Item* item) {}

}  // namespace state
}  // namespace item
}  // namespace btl
}  // namespace wld
