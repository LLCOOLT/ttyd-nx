// The Idle state of a battle item (wld::btl::item::state::Idle).

#include "wld/btl/item/state.h"

namespace wld {
namespace btl {
namespace item {
namespace state {

Idle::Idle(const char* name, s32 id) : ItemState(name, id) {}

void Idle::enter(Item* item) {}

void Idle::update(Item* item) {}

void Idle::postCollision(Item* item) {}

void Idle::exit(Item* item) {}

}  // namespace state
}  // namespace item
}  // namespace btl
}  // namespace wld
